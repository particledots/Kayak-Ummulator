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

void KayakAudioProcessor::setCurrentProgram (int)
{
    for (auto* base : getParameters())
        if (auto* p = dynamic_cast<juce::RangedAudioParameter*> (base))
            if (p->paramID != KyParams::quality)
                p->setValueNotifyingHost (p->getDefaultValue());
}

void KayakAudioProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    engine.setParams (readParams());
    engine.prepare (sampleRate, samplesPerBlock);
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
    engine.setParams (readParams());

    // Playback starts: the oscillators, the UFG and Walk begin from the same point, so every bounce is the same.
    bool playing = false;
    if (auto* head = getPlayHead())
        if (const auto position = head->getPosition())
            playing = position->getIsPlaying();
    if (playing && ! wasPlaying) engine.startPlayback();
    wasPlaying = playing;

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
    state.setProperty ("preset", 0, nullptr);                          // the Preset menu entry (presets: milestone 3)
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
            if (tree.hasProperty ("zoom")) setZoom ((int) tree["zoom"]);
        }
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new KayakAudioProcessor();
}
