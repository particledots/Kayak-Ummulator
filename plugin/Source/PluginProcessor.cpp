#include "PluginProcessor.h"
#include "PluginEditor.h"

KayakAudioProcessor::KayakAudioProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "Parameters", KyParams::createLayout())
{
    size_t i = 0;
#define KAYAK_FIND(id, member) values[i++] = apvts.getRawParameterValue (KyParams::id);
    KAYAK_CONTROLS (KAYAK_FIND, KAYAK_FIND, KAYAK_FIND)
#undef KAYAK_FIND
    jassert (i == values.size());
    const char* const ids[kNumHands] = { KyParams::dsNewStep, KyParams::dsNewAll, KyParams::dsUndo, KyParams::dsLength };
    for (int h = 0; h < kNumHands; ++h)
    {
        hands[h].param = apvts.getParameter (ids[h]);
        hands[h].param->addListener (this);
    }
}

KayakAudioProcessor::~KayakAudioProcessor()
{
    for (auto& h : hands) h.param->removeListener (this);
}

void KayakAudioProcessor::parameterValueChanged (int index, float value)
{
    for (int h = HandNewStep; h <= HandUndo; ++h)
        if (hands[h].param->getParameterIndex() == index && value > 0.5f) hands[h].pressed = true;
}

void KayakAudioProcessor::parameterGestureChanged (int index, bool starting)
{
    for (auto& h : hands)
        if (h.param->getParameterIndex() == index)
        {
            h.touched = true;
            h.held = starting;
        }
}

// ------------------------------------------------------------------------------------------------ the pattern

void KayakAudioProcessor::setPattern (const kayak::Pattern& p)
{
    const juce::SpinLock::ScopedLockType lock (patternLock);
    incoming = p;
    incoming.makeValid();
    hasIncoming = true;
}

void KayakAudioProcessor::takePattern()
{
    const juce::SpinLock::ScopedTryLockType lock (patternLock);
    if (! lock.isLocked() || ! hasIncoming) return;                    // (busy: the next block will do)
    engine.loadPattern (incoming);
    savedCopy = incoming;
    hasIncoming = false;
}

kayak::Pattern KayakAudioProcessor::savedPattern() const
{
    const juce::SpinLock::ScopedLockType lock (patternLock);
    return hasIncoming ? incoming : savedCopy;
}

juce::String KayakAudioProcessor::patternToText (const kayak::Pattern& p)
{
    juce::String s;
    s << "1 " << p.seed << " " << p.start << " " << p.length;          // (1 = the form of this text)
    for (auto v : p.step) s << " " << (int) v;
    return s;
}

kayak::Pattern KayakAudioProcessor::patternFromText (const juce::String& text)
{
    kayak::Pattern p;                                                  // a project of 0.1.0 has none: the first pattern
    const auto words = juce::StringArray::fromTokens (text, " ", "");
    if (words.size() != 4 + kayak::Pattern::kSteps || words[0] != "1") return p;
    p.seed = words[1].getIntValue();
    p.start = words[2].getIntValue();
    p.length = words[3].getIntValue();
    for (int i = 0; i < kayak::Pattern::kSteps; ++i) p.step[i] = (uint16_t) juce::jlimit (0, 65535, words[4 + i].getIntValue());
    p.makeValid();
    return p;
}

kayak::Params KayakAudioProcessor::readParams() const
{
    kayak::Params p;
    size_t i = 0;
    auto next = [&] { return values[i++]->load (std::memory_order_relaxed); };
#define KAYAK_F(id, member) p.member = next();
#define KAYAK_C(id, member) p.member = juce::roundToInt (next());
#define KAYAK_B(id, member) p.member = next() > 0.5f;
    KAYAK_CONTROLS (KAYAK_F, KAYAK_C, KAYAK_B)
#undef KAYAK_F
#undef KAYAK_C
#undef KAYAK_B
    return p;
}

void KayakAudioProcessor::setCurrentProgram (int index)
{
    index = juce::jlimit (0, getNumPrograms() - 1, index);
    const auto preset = kayak::presets::get (index);
    auto set = [this] (const char* id, float value)
    {
        if (juce::String (id) == KyParams::quality) return;               // the player's own setting
        if (auto* p = apvts.getParameter (id)) p->setValueNotifyingHost (p->convertTo0to1 (value));
    };
#define KAYAK_SET(id, member) set (KyParams::id, (float) preset.p.member);
    KAYAK_CONTROLS (KAYAK_SET, KAYAK_SET, KAYAK_SET)
#undef KAYAK_SET
    setPattern (preset.pattern);
    program = index;
}

const juce::String KayakAudioProcessor::getProgramName (int index)
{
    return kayak::presets::get (juce::jlimit (0, getNumPrograms() - 1, index)).name;
}

void KayakAudioProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    engine.setParams (readParams());
    engine.prepare (sampleRate, samplesPerBlock);
    takePattern();
    setLatencySamples (juce::roundToInt (engine.latencySamples()));
    wasPlaying = false;
}

bool KayakAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    return out == juce::AudioChannelSet::mono() || out == juce::AudioChannelSet::stereo();
}

void KayakAudioProcessor::handleMidi (const juce::MidiMessage& m)
{
    if (m.isNoteOn())            engine.noteOn (m.getNoteNumber(), m.getFloatVelocity());
    else if (m.isNoteOff())      engine.noteOff (m.getNoteNumber());
    else if (m.isPitchWheel())   engine.pitchBend ((float) (m.getPitchWheelValue() - 8192) / 8192.0f * 2.0f);
    else if (m.isAllNotesOff() || m.isAllSoundOff()) engine.allNotesOff();
}

void KayakAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    auto params = readParams();
    params.newStep = hands[HandNewStep].pressed.exchange (false) || params.newStep;
    params.newAll = hands[HandNewAll].pressed.exchange (false) || params.newAll;
    params.undo = hands[HandUndo].pressed.exchange (false) || params.undo;
    engine.setParams (params);
    takePattern();

    // Playback starts: the oscillators, the UFG, Walk and the pattern begin from the same point, so every bounce is the same.
    bool playing = false;
    if (auto* head = getPlayHead())
        if (const auto position = head->getPosition())
            playing = position->getIsPlaying();
    if (playing && ! wasPlaying) engine.startPlayback();
    wasPlaying = playing;

    // Edits of the pattern made by hand (or while Logic stands still) are saved with the project. Edits by automation are
    // heard, and gone at the next start.
    {
        const bool step = hands[HandNewStep].byHand(), all = hands[HandNewAll].byHand(), undo = hands[HandUndo].byHand();
        engine.keepPattern (step || all || undo || ! playing, hands[HandLength].byHand());
    }
    const auto publish = [this]
    {
        if (engine.keptPattern() == savedCopy) return;                 // (only this thread writes savedCopy)
        const juce::SpinLock::ScopedTryLockType lock (patternLock);
        if (lock.isLocked()) savedCopy = engine.keptPattern();
    };

    auto out = getBusBuffer (buffer, false, 0);
    const int numCh = out.getNumChannels(), n = buffer.getNumSamples();
    if (numCh == 0 || n == 0)
    {
        for (const auto meta : midi) handleMidi (meta.getMessage());
        midi.clear();
        return;
    }
    float* chans[2] = { out.getWritePointer (0), out.getWritePointer (numCh > 1 ? 1 : 0) };

    // Render up to each MIDI event, then apply it, so notes start exactly where they are in the bar.
    auto render = [&] (int from, int to)
    {
        float* seg[2] = { chans[0] + from, chans[1] + from };
        engine.process (seg, numCh > 1 ? 2 : 1, to - from);
    };
    int pos = 0;
    for (const auto meta : midi)
    {
        const int at = juce::jlimit (0, n, meta.samplePosition);
        if (at > pos) { render (pos, at); pos = at; }
        handleMidi (meta.getMessage());
    }
    if (pos < n) render (pos, n);
    publish();
    for (int c = 2; c < numCh; ++c) out.clear (c, 0, n);
    midi.clear();
}

juce::AudioProcessorEditor* KayakAudioProcessor::createEditor()
{
    return new KayakAudioProcessorEditor (*this);
}

void KayakAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    state.setProperty ("zoom", zoom.load(), nullptr);
    state.setProperty ("pattern", patternToText (savedPattern()), nullptr);
    state.setProperty ("preset", program.load(), nullptr);             // the Preset menu entry chosen last
    if (auto xml = state.createXml())
    {
        xml->setAttribute ("pluginVersion", JucePlugin_VersionString);
        copyXmlToBinary (*xml, destData);
    }
}

void KayakAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
        {
            const auto tree = juce::ValueTree::fromXml (*xml);
            apvts.replaceState (tree);
            for (auto& h : hands) h.pressed = false;                   // (a button saved as pressed is not a press)
            setPattern (patternFromText (tree.getProperty ("pattern").toString()));
            if (tree.hasProperty ("zoom")) setZoom ((int) tree["zoom"]);
            program = juce::jlimit (0, getNumPrograms() - 1, (int) tree.getProperty ("preset", 0));     // (only the name shown)
        }
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new KayakAudioProcessor();
}
