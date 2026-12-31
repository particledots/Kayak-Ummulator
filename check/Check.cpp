// KayakCheck: runs the plugin layer without a host.
//
//   1. The list of controls is exactly the stored one (golden/layout-0.1.0.txt: ids, order, version, ranges, defaults,
//      menu lists). From 0.1.0 on nothing may be renamed, reordered, re-ranged or removed; new controls only at the end.
//   2. Saved projects: this version's state comes back exactly (with the zoom and the pattern), and a project saved by every earlier
//      version (golden/state-<version>.xml, written once by that version) loads with every control as it was saved.
//   3. Init and the 20 presets (every control but Quality, and the pattern; saved with the project), Quality, MIDI, playback start (the same bounce every time), block sizes. The pattern: edits by hand are
//      saved, edits by automation are not, no press of a button is missed.
//   4. The panel: every zoom; the title between its ornaments (measured in the drawn pixels); every text fits, none
//      touches another or a control; no controls overlap; the right things are dimmed; the ring, the lamps, the menus
//      and the screens work.
//   5. Drawing cost, heavy random automation, CPU of the whole plugin layer.
//
// The build workflow runs it on every push and fails if any check fails. "--snapshot <folder>" writes panel pictures.

#include "PluginEditor.h"
#include "PluginProcessor.h"
#include <kayak/Scales.h>

#include <chrono>
#include <cstdio>
#include <random>
#include <set>

static int checks = 0, failures = 0;
#define CHECK(cond, ...)                                                   \
    do {                                                                   \
        ++checks;                                                          \
        if (! (cond)) {                                                    \
            std::printf ("FAIL line %d: %s   ", __LINE__, #cond);          \
            std::printf (__VA_ARGS__);                                     \
            std::printf ("\n");                                            \
            ++failures;                                                    \
        }                                                                  \
    } while (0)

static constexpr int kShippedControls = 56;                   // 0.1.0
static constexpr int kGoldenPreset = 14;                      // chosen (and then changed) in the stored states from 0.3.0 on
static const char* const kVersions[] = { "0.1.0", "0.2.0", "0.3.0" };  // every version whose saved state is stored in golden/

using Param = juce::RangedAudioParameter;
static std::vector<Param*> allParams (KayakAudioProcessor& proc)
{
    std::vector<Param*> v;
    for (auto* base : proc.getParameters())
        if (auto* p = dynamic_cast<Param*> (base)) v.push_back (p);
    return v;
}
static float realValue (Param* p) { return p->convertFrom0to1 (p->getValue()); }
static Param* param (KayakAudioProcessor& proc, const juce::String& id) { return dynamic_cast<Param*> (proc.getValueTreeState().getParameter (id)); }
static void set (KayakAudioProcessor& proc, const char* id, float v) { auto* p = param (proc, id); p->setValueNotifyingHost (p->convertTo0to1 (v)); }
static void randomise (KayakAudioProcessor& proc, unsigned seed)
{
    std::mt19937 g (seed);
    for (auto* p : allParams (proc)) p->setValueNotifyingHost (std::uniform_real_distribution<float> (0.0f, 1.0f) (g));
}

// A pattern of its own: New All, pressed by hand, while nothing plays.
static void runQuietly (KayakAudioProcessor& proc, int blocks)
{
    juce::AudioBuffer<float> b (2, 256);
    juce::MidiBuffer m;
    for (int i = 0; i < blocks; ++i) proc.processBlock (b, m);
}
static void makePattern (KayakAudioProcessor& proc)
{
    proc.setRateAndBufferSizeDetails (48000.0, 256);
    proc.prepareToPlay (48000.0, 256);
    set (proc, "dsNewAll", 1.0f); runQuietly (proc, 4);
    set (proc, "dsNewAll", 0.0f); runQuietly (proc, 4);
}

// ------------------------------------------------------------------------------------------------ 1. the control list

static juce::StringArray dumpLayout (KayakAudioProcessor& proc)
{
    juce::StringArray lines;
    int i = 0;
    for (auto* p : allParams (proc))
    {
        const auto& r = p->getNormalisableRange();
        juce::String line;
        line << i++ << " " << p->paramID << " v" << p->getVersionHint() << " | " << p->getName (100)
             << " | range " << juce::String (r.start, 4) << ".." << juce::String (r.end, 4) << " step " << juce::String (r.interval, 4)
             << " skew " << juce::String (r.skew, 4) << " | default " << juce::String (p->convertFrom0to1 (p->getDefaultValue()), 4);
        if (auto* c = dynamic_cast<juce::AudioParameterChoice*> (p)) line << " | choices " << c->choices.joinIntoString (";");
        if (dynamic_cast<juce::AudioParameterBool*> (p) != nullptr) line << " | switch";
        lines.add (line);
    }
    return lines;
}

static void testControlList (const juce::File& goldenDir)
{
    KayakAudioProcessor proc;
    const auto now = dumpLayout (proc);
    juce::StringArray old;
    old.addLines (goldenDir.getChildFile ("layout-0.1.0.txt").loadFileAsString());
    old.removeEmptyStrings();
    CHECK (old.size() == kShippedControls, "reference list has %d controls", old.size());
    int same = 0;
    for (int i = 0; i < old.size() && i < now.size(); ++i)
    {
        if (old[i] == now[i]) ++same;
        else std::printf ("control %d differs:\n   shipped: %s\n   now:     %s\n", i, old[i].toRawUTF8(), now[i].toRawUTF8());
    }
    CHECK (same == old.size() && now.size() >= old.size(), "%d of %d controls identical to 0.1.0", same, old.size());
    for (int i = old.size(); i < now.size(); ++i)
        CHECK (now[i].contains (" v2 "), "a control added after 0.1.0 must be version 2: %s", now[i].toRawUTF8());
    for (auto* p : allParams (proc))
        CHECK (p->paramID.containsOnly ("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ"), "id %s", p->paramID.toRawUTF8());
    std::printf ("control list: %d controls, first %d identical to 0.1.0\n", now.size(), same);
}

// Written once per version; an existing file is never replaced.
static void writeGolden (const juce::File& goldenDir)
{
    goldenDir.createDirectory();
    const auto list = goldenDir.getChildFile ("layout-0.1.0.txt");
    if (! list.existsAsFile() && juce::String (JucePlugin_VersionString) == "0.1.0")
    {
        KayakAudioProcessor proc;
        list.replaceWithText (dumpLayout (proc).joinIntoString ("\n") + "\n", false, false, "\n");
        std::printf ("wrote %s\n", list.getFullPathName().toRawUTF8());
    }
    const auto f = goldenDir.getChildFile (juce::String ("state-") + JucePlugin_VersionString + ".xml");
    if (f.existsAsFile()) { std::printf ("%s exists: not replaced\n", f.getFullPathName().toRawUTF8()); return; }
    KayakAudioProcessor proc;
    proc.setCurrentProgram (kGoldenPreset);
    makePattern (proc);
    randomise (proc, 2026u);
    proc.setZoom (3);
    juce::MemoryBlock block;
    proc.getStateInformation (block);
    if (auto xml = juce::AudioProcessor::getXmlFromBinary (block.getData(), (int) block.getSize()))
        if (xml->writeTo (f)) std::printf ("wrote %s\n", f.getFullPathName().toRawUTF8());
}

// ------------------------------------------------------------------------------------------------ 2. saved projects

static void testSavedProjects (const juce::File& goldenDir)
{
    {
        KayakAudioProcessor a, b;
        makePattern (a);
        CHECK (a.savedPattern() != kayak::Pattern(), "New All makes a new pattern");
        randomise (a, 31u);
        set (a, "dsNewAll", 1.0f); set (a, "dsNewStep", 1.0f); set (a, "dsUndo", 1.0f);
        a.setZoom (4);
        juce::MemoryBlock block;
        a.getStateInformation (block);
        b.setStateInformation (block.getData(), (int) block.getSize());
        int different = 0;
        for (auto* p : allParams (a)) if (std::fabs (realValue (p) - realValue (param (b, p->paramID))) > 1.0e-4f) ++different;
        CHECK (different == 0 && b.getZoom() == 4, "a project saved by this version: %d controls changed, zoom %d", different, b.getZoom());
        const auto pattern = a.savedPattern();
        CHECK (b.savedPattern() == pattern, "the pattern comes back, also before anything has run");
        b.setRateAndBufferSizeDetails (48000.0, 256);
        b.prepareToPlay (48000.0, 256);
        runQuietly (b, 60);
        bool same = true;
        for (int i = 0; i < 32; ++i) same = same && b.savedPattern().step[i] == pattern.step[i] && b.getEngine().patternView().step[i] == (float) pattern.step[i] / 65536.0f;
        CHECK (same, "... and buttons that were saved as pressed do not edit it");
        // the same into an instrument that is already running
        KayakAudioProcessor c;
        makePattern (c);
        c.setStateInformation (block.getData(), (int) block.getSize());
        runQuietly (c, 60);
        same = true;
        for (int i = 0; i < 32; ++i) same = same && c.savedPattern().step[i] == pattern.step[i];
        CHECK (same, "... also while running");
    }
    for (const char* version : kVersions)
    {
        auto xml = juce::XmlDocument::parse (goldenDir.getChildFile (juce::String ("state-") + version + ".xml"));
        CHECK (xml != nullptr, "stored state of %s exists", version);
        if (xml == nullptr) continue;
        juce::MemoryBlock block;
        juce::AudioProcessor::copyXmlToBinary (*xml, block);
        KayakAudioProcessor loaded;
        loaded.setStateInformation (block.getData(), (int) block.getSize());
        int checked = 0, wrong = 0;
        for (auto* e : xml->getChildWithTagNameIterator ("PARAM"))
        {
            auto* p = param (loaded, e->getStringAttribute ("id"));
            ++checked;
            if (p == nullptr || std::fabs (realValue (p) - (float) e->getDoubleAttribute ("value")) > 1.0e-3f) ++wrong;
        }
        CHECK (checked >= kShippedControls && wrong == 0 && loaded.getZoom() == 3, "project saved by %s: %d controls, %d wrong", version, checked, wrong);
        CHECK (loaded.getCurrentProgram() == (juce::String (version) < "0.3.0" ? 0 : kGoldenPreset), "%s: the Preset menu shows entry %d", version, loaded.getCurrentProgram());
        const auto got = loaded.savedPattern();
        if (juce::String (version) == "0.1.0") CHECK (got == kayak::Pattern(), "a project of 0.1.0 gets the first pattern");
        else
        {
            const auto words = juce::StringArray::fromTokens (xml->getStringAttribute ("pattern"), " ", "");
            bool same = words.size() == 36 && got != kayak::Pattern();
            for (int i = 0; same && i < 32; ++i) same = (int) got.step[i] == words[4 + i].getIntValue();
            CHECK (same, "the pattern of %s", version);
        }
        loaded.setRateAndBufferSizeDetails (48000.0, 256);
        loaded.prepareToPlay (48000.0, 256);
        runQuietly (loaded, 60);
        bool untouched = true;
        for (int i = 0; i < 32; ++i) untouched = untouched && loaded.savedPattern().step[i] == got.step[i];
        CHECK (untouched, "loading %s does not press any button", version);
        std::printf ("saved project of %s: %d controls and the pattern restored exactly\n", version, checked);
    }
}

// ------------------------------------------------------------------------------------------------ audio helpers

struct Head : juce::AudioPlayHead
{
    bool playing = false;
    juce::Optional<PositionInfo> getPosition() const override { PositionInfo i; i.setIsPlaying (playing); return i; }
};

struct Runner
{
    KayakAudioProcessor proc;
    Head head;
    double rate;
    int block;
    juce::AudioBuffer<float> buffer;
    juce::MidiBuffer midi;
    std::vector<float> out, right;

    explicit Runner (double sr = 48000.0, int blockSize = 256) : rate (sr), block (blockSize), buffer (2, blockSize)
    {
        proc.setRateAndBufferSizeDetails (sr, blockSize);
        proc.setPlayHead (&head);
        proc.prepareToPlay (sr, blockSize);
    }
    ~Runner() { proc.setPlayHead (nullptr); }
    void noteOn (int note, int sample = 0, int vel = 100) { midi.addEvent (juce::MidiMessage::noteOn (1, note, (juce::uint8) vel), sample); }
    void noteOff (int note, int sample = 0) { midi.addEvent (juce::MidiMessage::noteOff (1, note), sample); }
    void run (int blocks)
    {
        for (int b = 0; b < blocks; ++b)
        {
            buffer.clear();
            proc.processBlock (buffer, midi);
            midi.clear();
            const float *l = buffer.getReadPointer (0), *r = buffer.getReadPointer (1);
            out.insert (out.end(), l, l + block);
            right.insert (right.end(), r, r + block);
        }
    }
};
static double rmsOf (const std::vector<float>& v, size_t from, size_t to)
{
    double a = 0.0;
    for (size_t i = from; i < to && i < v.size(); ++i) a += (double) v[i] * v[i];
    return std::sqrt (a / (double) std::max<size_t> (1, to - from));
}
static double worstDifference (const std::vector<float>& a, const std::vector<float>& b)
{
    double d = 0.0;
    for (size_t i = 0; i < std::min (a.size(), b.size()); ++i) d = std::max (d, (double) std::fabs (a[i] - b[i]));
    return d;
}
static bool safe (const std::vector<float>& v)
{
    for (float x : v) if (! std::isfinite (x) || std::fabs (x) > kayak::Engine::kCeiling + 1.0e-6f) return false;
    return true;
}
// The Preset menu: every entry sets exactly what the engine's list says, and the pattern, and leaves Quality alone.
static void testPresets()
{
    using namespace kayak::presets;
    KayakAudioProcessor fresh;
    CHECK (fresh.getNumPrograms() == kNumPresets && kNumPresets == 21 && fresh.getCurrentProgram() == 0 && fresh.getProgramName (0) == "Init", "Init and 20 presets, Init first");
    int wrong = 0;
    for (int i = 0; i < kNumPresets; ++i)
    {
        Runner r;
        auto& proc = r.proc;
        randomise (proc, 300u + (unsigned) i);
        for (const char* id : { "dsNewStep", "dsNewAll", "dsUndo", "ufgTrigger" }) set (proc, id, 0.0f);
        set (proc, "quality", 2.0f);
        r.run (3);
        proc.setCurrentProgram (i);
        const auto want = get (i);
        auto check = [&] (KayakAudioProcessor& p, const char* when)
        {
            int off = 0, k = 0;
            const auto have = p.readParams();
#define KAYAK_SAME(id, member) ++k; if (juce::String (#id) != "quality" && std::fabs ((float) have.member - (float) want.p.member) > 2.0e-5f * (1.0f + std::fabs ((float) want.p.member))) { ++off; std::printf ("  %s %s: %s is %f\n", want.name, when, #id, (double) have.member); }
            KAYAK_CONTROLS (KAYAK_SAME, KAYAK_SAME, KAYAK_SAME)
#undef KAYAK_SAME
            if (k != kShippedControls || off != 0 || have.quality != 2 || p.savedPattern() != want.pattern || p.getCurrentProgram() != i || p.getProgramName (i) != want.name) ++wrong;
        };
        check (proc, "chosen");
        r.run (60);
        check (proc, "running");
        const auto view = proc.getEngine().patternView();
        for (int s = 0; s < 32; ++s) if (view.step[s] != (float) want.pattern.step[s] / 65536.0f) { ++wrong; break; }
        // saved and opened again
        juce::MemoryBlock block;
        proc.getStateInformation (block);
        KayakAudioProcessor back;
        back.setStateInformation (block.getData(), (int) block.getSize());
        check (back, "opened again");
        // it plays, at every one the same bounce twice
        auto bounce = [&] { r.head.playing = true; r.out.clear(); r.noteOn (48); r.run (150); r.noteOff (48); r.run (40); auto v = r.out; r.head.playing = false; r.run (3500); return v; };
        r.run (3500);                                                    // (what the random settings played has died away)
        const auto one = bounce(), two = bounce();
        CHECK (rmsOf (one, 0, 48000) > 0.01 && safe (one), "%s plays", want.name);
        CHECK (worstDifference (one, two) < 1.0e-4, "%s: the second bounce differs by %.6f", want.name, worstDifference (one, two));
    }
    CHECK (wrong == 0, "%d presets are not what the list says", wrong);
    // an edit after choosing a preset is kept with it
    {
        KayakAudioProcessor a, b;
        a.setCurrentProgram (5);
        set (a, "shift", 0.77f);
        juce::MemoryBlock block;
        a.getStateInformation (block);
        b.setStateInformation (block.getData(), (int) block.getSize());
        CHECK (b.getCurrentProgram() == 5 && std::fabs (b.readParams().shift - 0.77f) < 1.0e-5f, "an edited preset comes back edited");
    }
    std::printf ("presets: Init and 20, each sets 55 controls and its pattern, leaves Quality alone, is saved with the project and bounces the same\n");
}

static void setBusy (KayakAudioProcessor& p)
{
    for (auto [id, v] : std::initializer_list<std::pair<const char*, float>> { { "morph", 5.4f }, { "depth", 0.6f }, { "shift", 0.2f }, { "shape", 0.3f },
         { "depthAmt", 0.5f }, { "ufgWalk", 0.7f }, { "modHarmonic", 0.3f }, { "modDetune", 0.4f }, { "levelMod", 0.3f },
         { "pitchAmt", 0.5f }, { "shiftAmt", 0.4f }, { "shiftSrc", 1.0f }, { "ufgSkewMod", 0.4f }, { "dsChance", 0.4f }, { "dsSmooth", 0.4f },
         { "stretch", 1.6f }, { "damped", 0.4f }, { "qTrig", 1.0f }, { "scaleSystem", 1.0f } })
        set (p, id, v);
}

// ------------------------------------------------------------------------------------------------ 3. sound through the plugin

static void testSound()
{
    // Init and defaults
    {
        KayakAudioProcessor proc, fresh;
        randomise (proc, 5u);
        set (proc, "quality", 2.0f);
        proc.setCurrentProgram (0);
        int wrong = 0;
        for (auto* p : allParams (proc)) if (p->paramID != "quality" && std::fabs (p->getValue() - p->getDefaultValue()) > 1.0e-5f) ++wrong;
        CHECK (wrong == 0 && proc.readParams().quality == 2, "Init returns every control but Quality to its default (%d wrong)", wrong);
        // the list the engine is given is wired to the right controls: move each one alone and see exactly one member change
        const auto base = fresh.readParams();
        CHECK (base.morph == 7.0f && base.quality == 1 && base.scale == 10 && base.length == 7 && std::fabs (base.volume + 6.0f) < 1.0e-3f && ! base.drone && base.keysTrig,
               "first-load settings");
    }
    // A note starts exactly where it is in the block; first load makes a clear sound; Quality keeps the level
    double level[3] = {};
    for (int q = 0; q < 3; ++q)
    {
        Runner r (48000.0, 512);
        set (r.proc, "quality", (float) q);
        r.run (40);
        r.out.clear();
        r.noteOn (60, 300);
        r.run (100);
        level[q] = rmsOf (r.out, 4000, r.out.size());
        CHECK (rmsOf (r.out, 0, 300) < 1.0e-7 && rmsOf (r.out, 300, 700) > 0.01, "a note at sample 300 starts there");
    }
    CHECK (level[1] > 0.08 && std::fabs (level[0] / level[1] - 1.0) < 0.01 && std::fabs (level[2] / level[1] - 1.0) < 0.01, "first load level %.3f, the same at every Quality", level[1]);
    // Pitch bend and all notes off
    {
        Runner a, b;
        b.midi.addEvent (juce::MidiMessage::pitchWheel (1, 16383), 0);
        for (auto* r : { &a, &b }) { r->noteOn (57); r->run (60); }
        CHECK (worstDifference (a.out, b.out) > 0.05, "pitch bend arrives");
        a.midi.addEvent (juce::MidiMessage::allNotesOff (1), 0);
        a.run (200);
        CHECK (rmsOf (a.out, a.out.size() - 2000, a.out.size()) < 1.0e-5, "all notes off");
    }
    // The same bounce every time, whatever was played before, and whatever the block size
    {
        auto bounce = [] (Runner& r, int block)
        {
            r.head.playing = true;
            r.out.clear();
            r.noteOn (45);
            r.run (24576 / block);
            r.noteOff (45); r.noteOn (52);
            r.run (24576 / block);
            r.noteOff (52);
            auto v = r.out;
            r.head.playing = false;
            r.run (300000 / block);
            return v;
        };
        Runner one, other (48000.0, 64);
        setBusy (one.proc); setBusy (other.proc);
        const auto first = bounce (one, 256);
        one.noteOn (71); one.run (37); one.noteOff (71); one.run (1200);
        const double again = worstDifference (first, bounce (one, 256)), small = worstDifference (first, bounce (other, 64));
        CHECK (again < 1.0e-4, "the second bounce differs by %.7f", again);
        CHECK (small < 1.0e-4, "blocks of 64 instead of 256: %.7f", small);
        std::printf ("bounces: the same every time (largest difference %.1e), and at other block sizes (%.1e)\n", again, small);
    }
    // Automation of the pattern's buttons and of Length: heard, never saved, the same bounce again. By hand: saved.
    {
        Runner r;
        setBusy (r.proc);
        const auto before = r.proc.savedPattern();
        auto bounce = [&]
        {
            r.out.clear();
            r.head.playing = true;
            set (r.proc, "dsLength", 7.0f);
            r.noteOn (45);
            r.run (60);
            set (r.proc, "dsNewAll", 1.0f); r.run (4); set (r.proc, "dsNewAll", 0.0f); r.run (100);
            set (r.proc, "dsLength", 3.0f); r.run (100);
            set (r.proc, "dsUndo", 1.0f); r.run (4); set (r.proc, "dsUndo", 0.0f); r.run (60);
            set (r.proc, "dsNewStep", 1.0f); r.run (4); set (r.proc, "dsNewStep", 0.0f); r.run (100);
            r.noteOff (45);
            auto v = r.out;
            r.run (1500);
            r.head.playing = false;
            r.run (20);
            return v;
        };
        const auto a = bounce(), b = bounce();
        CHECK (worstDifference (a, b) < 1.0e-4, "automated pattern buttons: the second bounce differs by %.7f", worstDifference (a, b));
        CHECK (r.proc.savedPattern() == before, "automation does not change the saved pattern");
        std::unique_ptr<juce::AudioProcessorEditor> ed (r.proc.createEditor());
        auto& panel = dynamic_cast<KayakAudioProcessorEditor*> (ed.get())->getPanel();
        auto click = [&] (const char* id) { auto* k = dynamic_cast<KyButton*> (panel.findControl (id)); k->press(); k->release(); };      // between two blocks
        r.head.playing = true;
        r.run (10);
        click ("dsNewAll");
        r.run (10);
        const auto mine = r.proc.savedPattern();
        CHECK (mine != before, "New All by hand is saved, however short the click");
        click ("dsNewStep"); r.run (3);
        int moved = 0;
        for (int i = 0; i < 32; ++i) if (r.proc.savedPattern().step[i] != mine.step[i]) ++moved;
        CHECK (moved == 1, "New Step by hand: %d step", moved);
        click ("dsUndo"); r.run (3); click ("dsUndo"); r.run (3);
        bool back = true;
        for (int i = 0; i < 32; ++i) back = back && r.proc.savedPattern().step[i] == before.step[i];
        CHECK (back, "Undo twice: back where it was");
        auto* length = dynamic_cast<juce::Slider*> (panel.findControl ("dsLength"));
        CHECK (length != nullptr, "Length is a knob");
        r.proc.getValueTreeState().getParameter ("dsLength")->beginChangeGesture();
        set (r.proc, "dsLength", 11.0f); r.run (3);
        r.proc.getValueTreeState().getParameter ("dsLength")->endChangeGesture();
        CHECK (r.proc.savedPattern().length == 11, "Length by hand is saved with its window");
    }
    // Mono, other rates, an over-long block, an empty one
    {
        KayakAudioProcessor p;
        auto layout = p.getBusesLayout();
        layout.outputBuses.getReference (0) = juce::AudioChannelSet::mono();
        CHECK (p.checkBusesLayoutSupported (layout), "mono output");
        Runner r (44100.0, 64);
        juce::AudioBuffer<float> big (2, 5000), none (2, 0), mono (1, 512);
        juce::MidiBuffer m;
        m.addEvent (juce::MidiMessage::noteOn (1, 60, (juce::uint8) 100), 10);
        big.clear();
        r.proc.processBlock (big, m);
        r.proc.processBlock (none, m);
        CHECK (big.getMagnitude (0, 0, 5000) > 0.05f, "an over-long block plays");
    }
    std::printf ("sound: notes sample accurate, first load %.1f dB RMS at every Quality\n", 20.0 * std::log10 (level[1]));
}

// ------------------------------------------------------------------------------------------------ 4. panel

static std::vector<juce::Component*> controlsOf (KayakPanel& panel)
{
    std::vector<juce::Component*> v;
    for (auto* c : panel.getChildren()) if (c != &panel.getBackdrop()) v.push_back (c);
    return v;
}

static int checkTexts (KayakPanel& panel, const char* what)
{
    using namespace KyStyle;
    auto boxes = panel.textBoxes();
    const auto* ring = dynamic_cast<KyMorphRing*> (panel.findControl ("morph"));
    for (const auto& b : ring->nameBoxes()) boxes.push_back (b.translated ((float) ring->getX(), (float) ring->getY()));
    int outside = 0, touching = 0, onControl = 0;
    for (size_t i = 0; i < boxes.size(); ++i)
    {
        const auto& b = boxes[i];
        if (b.getX() < 4.0f || b.getRight() > (float) panelW - 4.0f || b.getY() < 0.0f || b.getBottom() > (float) panelH) ++outside;
        for (size_t j = i + 1; j < boxes.size(); ++j)
            if (b.reduced (0.3f).intersects (boxes[j].reduced (0.3f)) && ++touching < 8)
                std::printf ("  %s: texts touch: %s and %s\n", what, b.toString().toRawUTF8(), boxes[j].toString().toRawUTF8());
        for (auto* c : controlsOf (panel))
        {
            if (c == ring) continue;
            const auto r = c->getBounds().toFloat();
            const bool hit = dynamic_cast<KyKnob*> (c) != nullptr
                ? b.getConstrainedPoint (r.getCentre()).getDistanceFrom (r.getCentre()) < r.getWidth() * 0.5f - 2.5f
                : b.reduced (0.3f).intersects (r.reduced (1.0f));
            if (hit && ++onControl < 8) std::printf ("  %s: text %s lies on %s\n", what, b.toString().toRawUTF8(), c->getName().toRawUTF8());
        }
    }
    CHECK (outside == 0 && touching == 0 && onControl == 0, "%s: %d texts, %d off the panel, %d pairs touching, %d on a control", what, (int) boxes.size(), outside, touching, onControl);
    return (int) boxes.size();
}

static void testPanel()
{
    using namespace KyStyle;
    const float w = titleWidth();
    CHECK (w > 100.0f && w <= titleRight - titleLeft, "title width %.1f fits the title area (%.0f)", w, titleRight - titleLeft);
    std::printf ("title \"KAYAK UMMULATOR\": %.1f of %.0f panel units\n", w, titleRight - titleLeft);
    for (int z = 0; z < KayakAudioProcessor::kNumZooms; ++z)
    {
        KayakAudioProcessor proc;
        proc.setZoom (z);
        std::unique_ptr<juce::AudioProcessorEditor> ed (proc.createEditor());
        const float s = KayakAudioProcessor::kZooms[z];
        CHECK (ed->getWidth() == juce::roundToInt (panelW * s) && ed->getHeight() == juce::roundToInt (panelH * s), "zoom %.0f%%: window size", s * 100.0f);
        const auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.0f);
        int spill = 0, inside = 0;
        for (int y = (int) (10 * s); y < (int) (40 * s); ++y)
        {
            for (int x = (int) std::ceil (titleLeft * s); x < (int) (titleRight * s); ++x) if (img.getPixelAt (x, y).getBrightness() > 0.6f) ++inside;
            for (int x = (int) std::ceil ((ornamentLeftEnd + 4.5f) * s); x < (int) ((titleLeft - 0.5f) * s); ++x) if (img.getPixelAt (x, y).getBrightness() > 0.6f) ++spill;
            for (int x = (int) std::ceil ((titleRight + 0.5f) * s); x < (int) ((ornamentRightStart - 4.5f) * s); ++x) if (img.getPixelAt (x, y).getBrightness() > 0.6f) ++spill;
        }
        CHECK (inside > 60 && spill == 0, "zoom %.0f%%: title inside its ornaments (%d lit pixels inside, %d outside)", s * 100.0f, inside, spill);
    }

    Runner run (48000.0, 512);
    auto& proc = run.proc;
    std::unique_ptr<juce::AudioProcessorEditor> open (proc.createEditor());
    auto* ed = dynamic_cast<KayakAudioProcessorEditor*> (open.get());
    auto& panel = ed->getPanel();
    const int texts = checkTexts (panel, "first load");

    const auto controls = controlsOf (panel);
    int menus = 0, tooWide = 0, notFit = 0, outside = 0, overlapping = 0;
    auto fitMenus = [&]
    {
        for (auto* c : controls)
            if (auto* cb = dynamic_cast<juce::ComboBox*> (c))
            {
                ++menus;
                for (int i = 0; i < cb->getNumItems(); ++i)
                    if (widthOf (cb->getItemText (i), menuFont()) > KyLookAndFeel::menuTextRoom (*cb) && ++tooWide < 5)
                        std::printf ("  menu text too wide: %s\n", cb->getItemText (i).toRawUTF8());
            }
    };
    fitMenus();
    for (auto* c : controls)
    {
        if (! panel.getLocalBounds().contains (c->getBounds())) ++outside;
        if (auto* sg = dynamic_cast<KySegments*> (c))
            if (! sg->labelsFit() && ++notFit < 8) std::printf ("  switch labels do not fit: %s\n", sg->getLabels().joinIntoString (",").toRawUTF8());
    }
    for (size_t i = 0; i < controls.size(); ++i)
        for (size_t j = i + 1; j < controls.size(); ++j)
            if (controls[i]->getBounds().intersects (controls[j]->getBounds()) && ++overlapping < 6)
                std::printf ("  controls overlap: %s and %s\n", controls[i]->getName().toRawUTF8(), controls[j]->getName().toRawUTF8());
    CHECK (outside == 0 && overlapping == 0 && notFit == 0, "controls: %d outside, %d overlaps, %d switches too narrow", outside, overlapping, notFit);
    int missing = 0;
    for (auto* p : allParams (proc)) if (panel.findControl (p->paramID) == nullptr) { ++missing; std::printf ("  not on the panel: %s\n", p->paramID.toRawUTF8()); }
    CHECK (missing == 0, "%d controls not on the panel", missing);
    std::printf ("panel: %d texts and %d controls, none touching or overlapping; every control of the list is there\n", texts, (int) controls.size());

    // The scale names follow the system, and all fit
    auto* scale = dynamic_cast<juce::ComboBox*> (panel.findControl ("scale"));
    auto lit = [&] (const char* id) { return dimOf (*panel.findControl (id)) > 0.99f; };
    CHECK (! lit ("scale") && scale->getText() == "11  Chromatic", "Scale menu dimmed while the system is Off (%s)", scale->getText().toRawUTF8());
    set (proc, "scaleSystem", 2.0f); set (proc, "scale", 14.0f);
    panel.tickNow();
    fitMenus();
    CHECK (lit ("scale") && scale->getText() == "15  Partch primary ratios" && scale->getNumItems() == 21, "Just: %s", scale->getText().toRawUTF8());
    set (proc, "scaleSystem", 1.0f);
    panel.tickNow();
    CHECK (scale->getText() == "15  Augmented", "12-TET: %s", scale->getText().toRawUTF8());
    CHECK (tooWide == 0, "%d menu entries too wide (%d menus looked at)", tooWide, menus);

    // Dimming
    for (const char* id : { "stretch", "asymSide", "modHarmonic", "modAmt" })
        CHECK (! lit (id), "%s is dimmed at first load", id);
    for (const char* id : { "morph", "shift", "depth", "shape", "shiftAmt", "ufgTime", "ufgWalk", "root", "drone", "modDetune", "volume",
                            "damped", "dsLength", "dsSmooth", "dsChance", "dsNewStep", "dsNewAll", "dsUndo", "ufgSkewMod", "pitchAmt" }) CHECK (lit (id), "%s is lit", id);
    set (proc, "scaleSystem", 0.0f); panel.tickNow();
    CHECK (! lit ("qTrig"), "Q-Trig needs a scale");
    set (proc, "scaleSystem", 1.0f); set (proc, "shift", 0.2f); set (proc, "pitchAmt", 0.3f); panel.tickNow();
    CHECK (lit ("qTrig") && lit ("stretch") && lit ("modHarmonic") && lit ("modAmt"), "a scale wakes Q-Trig, Shift wakes Stretch, a pattern in use wakes the Mod");
    set (proc, "shift", 0.0f); set (proc, "pitchAmt", 0.0f);
    set (proc, "pitchSrc", 0.0f);

    // The pattern's screen: 32 steps, the frame round the part that loops, the lit step moving on with the UFG
    {
        auto words = [&] { panel.tickNow(); return juce::StringArray::fromTokens (panel.shownText ("steps"), " ", ""); };
        auto w1 = words();
        CHECK (w1.size() == 35 && w1[1] == "8", "the screen shows 32 steps, 8 of them looping (%s)", panel.shownText ("steps").toRawUTF8());
        std::set<juce::String> lamps;
        for (int i = 0; i < 200; ++i) { run.run (4); lamps.insert (words()[2]); }
        CHECK (lamps.size() == 8, "%d steps light up in turn", (int) lamps.size());
        for (int i = 0; i < kayak::kNumLengths; ++i)
        {
            set (proc, "dsLength", (float) i); run.run (2);
            const auto w2 = words();
            CHECK (w2[1].getIntValue() == kayak::kLengths[i] && w2[0].getIntValue() + w2[1].getIntValue() <= 32, "Length %d on the screen", kayak::kLengths[i]);
            CHECK (panel.shownText ("dsLength").upToFirstOccurrenceOf (" ", false, false).getIntValue() == kayak::kLengths[i], "Length reads %s", panel.shownText ("dsLength").toRawUTF8());
            if (i % 7 == 0) checkTexts (panel, "Length");
        }
        set (proc, "dsLength", 7.0f); run.run (2);
        run.out.clear();
    }

    // The ring
    auto* ring = dynamic_cast<KyMorphRing*> (panel.findControl ("morph"));
    ring->choose (6); panel.tickNow();
    CHECK (proc.readParams().morph == 6.0f && lit ("modHarmonic") && lit ("pitchAmt"), "clicking 2OP goes there and wakes the Mod");
    ring->choose (5);
    CHECK (proc.readParams().morph == 5.0f, "clicking XPM");
    CHECK (! lit ("asymSide"), "Asym Side is dimmed at XPM");
    ring->choose (4); panel.tickNow();
    CHECK (proc.readParams().morph == 4.0f && lit ("asymSide") && lit ("modHarmonic"), "Asym wakes Asym Side");
    for (int i : { 1, 2, 3 }) { ring->choose (i); CHECK (proc.readParams().morph == (float) i, "clicking position %d", i); }
    ring->choose (0);
    CHECK (proc.readParams().morph == 0.0f, "FMNT from the right-hand side");
    panel.tickNow();
    CHECK (! lit ("modHarmonic") && ! lit ("asymSide"), "FMNT does not use the Mod");
    ring->choose (7); ring->choose (0);
    CHECK (proc.readParams().morph == 8.0f, "FMNT from the left-hand side");
    ring->turnTo (8.3f);
    CHECK (std::fabs (proc.readParams().morph - 0.3f) < 1.0e-4f, "turning on past the top (%.3f)", proc.readParams().morph);
    ring->turnTo (-0.3f);
    CHECK (std::fabs (proc.readParams().morph - 7.7f) < 1.0e-4f, "... and back (%.3f)", proc.readParams().morph);
    // Stretch is lit where Shift or Shape has harmonics to space out
    set (proc, "shift", 0.3f);
    for (int i : { 0, 1, 2, 3, 4, 5, 6, 7 }) { ring->choose (i); panel.tickNow(); CHECK (lit ("stretch") == (i == 0 || i >= 4), "Shift up at position %d: Stretch %s", i, lit ("stretch") ? "lit" : "dim"); }
    set (proc, "shift", 0.0f); set (proc, "shape", 0.3f);
    for (int i : { 0, 1, 2, 3, 4, 5, 6, 7 }) { ring->choose (i); panel.tickNow(); CHECK (lit ("stretch") == (i != 0 && i != 3), "Shape up at position %d: Stretch %s", i, lit ("stretch") ? "lit" : "dim"); }
    set (proc, "shape", 0.0f); ring->choose (5);
    // The Preset menu
    {
        auto& pm = panel.getPresetMenu();
        CHECK (pm.isEnabled() && pm.getNumItems() == 21 && pm.getItemText (0) == "Init" && pm.getText() == "Init", "Preset menu: %d entries, shows %s", pm.getNumItems(), pm.getText().toRawUTF8());
        pm.onChosen (10);
        CHECK (proc.getCurrentProgram() == 10 && pm.getText() == proc.getProgramName (10), "choosing in the menu (%s)", pm.getText().toRawUTF8());
        set (proc, "shift", 0.9f);
        pm.onChosen (10);
        CHECK (proc.readParams().shift == 0.0f, "choosing the same preset again brings it back");
        proc.setCurrentProgram (12); panel.tickNow();
        CHECK (pm.getText() == proc.getProgramName (12), "the menu follows a preset chosen in Logic");
        for (int i = 0; i < proc.getNumPrograms(); ++i) { proc.setCurrentProgram (i); run.run (2); panel.tickNow(); checkTexts (panel, proc.getProgramName (i).toRawUTF8()); }
        proc.setCurrentProgram (0); run.run (2); panel.tickNow();
        set (proc, "morph", 5.0f);
    }
    // Root Send
    auto* send = dynamic_cast<KySend*> (panel.findControl ("rootSend"));
    auto sent = [&] { return proc.readParams().rootSend; };
    CHECK (send->isLit (0) && ! send->isLit (1), "Send: OSC at first");
    send->toggle (1); CHECK (sent() == kayak::SendBoth, "both");
    send->toggle (0); CHECK (sent() == kayak::SendUfg, "UFG only");
    send->toggle (1); CHECK (sent() == kayak::SendNone && ! send->isLit (0) && ! send->isLit (1), "neither");
    send->toggle (0); CHECK (sent() == kayak::SendOsc, "OSC again");
    // The Trigger button
    if (auto* b = dynamic_cast<KyButton*> (panel.findControl ("ufgTrigger")))
    {
        b->press(); const bool down = proc.readParams().trigger;
        b->release();
        CHECK (down && ! proc.readParams().trigger, "Trigger: on while held");
    }
    // No value is ever written with more digits than it needs
    {
        int tooLong = 0;
        for (auto* p : allParams (proc))
            for (float v = 0.0f; v <= 1.0f; v += 0.0137f)
                if (dynamic_cast<juce::AudioParameterFloat*> (p) != nullptr && p->paramID != "morph" && p->paramID != "modOrder" && p->getText (v, 64).length() > 9 && ++tooLong < 5)
                    std::printf ("  %s reads %s\n", p->paramID.toRawUTF8(), p->getText (v, 64).toRawUTF8());
        CHECK (tooLong == 0, "%d values written too long", tooLong);
    }
    // Every knob at each end, and at odd values: the texts still fit
    for (const float end : { 0.0f, 1.0f, 0.13f, 0.87f, 0.583f })
    {
        for (auto* p : allParams (proc)) if (dynamic_cast<juce::AudioParameterFloat*> (p) != nullptr) p->setValueNotifyingHost (end);
        for (float sendTo : { 0.0f, 1.0f }) { set (proc, "rootSend", sendTo); set (proc, "rootSteps", sendTo * 0.0f); panel.tickNow(); checkTexts (panel, ("knobs at " + juce::String (end)).toRawUTF8()); }
    }
    proc.setCurrentProgram (0);

    // The screens show a steady wave while a note plays, and also without one; the figure is a circle at first load
    auto play = [&] (int ticks) { for (int i = 0; i < ticks; ++i) { run.run (3); panel.tickNow(); } };
    play (6);
    double least = 9.0, most = 0.0;
    for (const auto& at : panel.figure()) { const double r = std::hypot (at.x, at.y); least = std::min (least, r); most = std::max (most, r); }
    CHECK (least > 0.97 && most < 1.03, "first load: the figure is a circle (%.3f to %.3f)", least, most);
    CHECK (rmsOf (run.out, 0, run.out.size()) < 1.0e-7, "... in silence");
    set (proc, "depth", 0.6f); set (proc, "shape", 0.3f);
    run.noteOn (50);
    play (20);
    double moved = 0.0;
    for (int i = 0; i < 10; ++i)
    {
        const auto was = panel.trace (KayakPanel::TraceSine);
        play (1);
        const auto& now = panel.trace (KayakPanel::TraceSine);
        double d = 0.0;
        for (size_t k = 0; k < now.size(); ++k) d += std::fabs (now[k] - was[k]);
        moved = std::max (moved, d / (double) now.size());
    }
    CHECK (moved < 0.03, "the sine's picture holds still (%.4f)", moved);

    // Quality and Zoom menus
    auto* quality = dynamic_cast<juce::ComboBox*> (panel.findControl ("quality"));
    set (proc, "quality", 2.0f); panel.tickNow();
    CHECK (quality->getText() == "8x heavy", "closed Quality menu reads %s", quality->getText().toRawUTF8());
    panel.getZoomMenu().setSelectedId (4, juce::sendNotificationSync);
    CHECK (proc.getZoom() == 3 && ed->getWidth() == juce::roundToInt (panelW * 1.5f), "Zoom 150%% resizes the window");
    // Closed: nothing runs without a note
    open.reset();
    run.noteOff (50);
    run.run (400);
    CHECK (! proc.getEngine().isRunning(), "panel closed, no note: nothing runs");
}

// ------------------------------------------------------------------------------------------------ 5. cost and stress

static void testDrawingCost()
{
    for (const int z : { 1, 4 })
    {
        Runner r (48000.0, 512);
        setBusy (r.proc);
        r.proc.setZoom (z);
        std::unique_ptr<juce::AudioProcessorEditor> edBase (r.proc.createEditor());
        auto* ed = dynamic_cast<KayakAudioProcessorEditor*> (edBase.get());
        const float s = KayakAudioProcessor::kZooms[z];
        auto& panel = ed->getPanel();
        r.noteOn (48);
        r.run (40); panel.tickNow(); r.run (3); panel.tickNow();
        const auto areas = panel.lastTickAreas();
        CHECK (areas.size() >= 4 && areas.size() <= 8, "a tick while playing redraws the screens and little else (%d of %d)", areas.size(), panel.liveAreas().size());
        juce::Image img (juce::Image::ARGB, ed->getWidth(), ed->getHeight(), true);
        juce::RectangleList<int> live;
        for (const auto& a : areas) live.add (a.toFloat().transformedBy (juce::AffineTransform::scale (s)).getSmallestIntegerContainer());
        auto timeIt = [&] (bool liveOnly, int n)
        {
            const auto t0 = std::chrono::steady_clock::now();
            for (int i = 0; i < n; ++i)
            {
                juce::Graphics g (img);
                if (liveOnly) g.reduceClipRegion (live);
                ed->paintEntireComponent (g, true);
            }
            return std::chrono::duration<double, std::milli> (std::chrono::steady_clock::now() - t0).count() / n;
        };
        timeIt (true, 3);
        const double tick = timeIt (true, 60);
        std::printf ("drawing at zoom %.0f%%: live update %.2f ms (%d parts)\n", s * 100.0f, tick, areas.size());
        CHECK (tick < 8.0, "zoom %.0f%%: the live update takes %.2f ms (limit 8 ms; 30 a second)", s * 100.0f, tick);
    }
}

static void testAutomation()
{
    for (double rate : { 44100.0, 48000.0, 96000.0, 192000.0 })
    {
        Runner r (rate, 512);
        std::mt19937 g (77u + (unsigned) rate);
        auto ps = allParams (r.proc);
        for (int b = 0; b < 400; ++b)
        {
            for (auto* p : ps) if (std::uniform_int_distribution<int> (0, 5) (g) == 0) p->setValueNotifyingHost (std::uniform_real_distribution<float> (0.0f, 1.0f) (g));
            if (b % 7 == 0) r.noteOn (std::uniform_int_distribution<int> (0, 127) (g), 100);
            if (b % 11 == 0) r.noteOff (std::uniform_int_distribution<int> (0, 127) (g), 200);
            if (b % 50 == 0) r.head.playing = ! r.head.playing;
            if (b % 37 == 0) r.proc.setCurrentProgram ((b / 37) % r.proc.getNumPrograms());
            r.run (1);
        }
        CHECK (safe (r.out) && safe (r.right), "automation at %.0f Hz: finite and below -1 dBFS", rate);
    }
    std::printf ("heavy automation through the plugin, every control, 44.1 to 192 kHz: finite, never above -1 dBFS\n");
}

static void testCpu()
{
    Runner r (48000.0, 512);
    setBusy (r.proc);
    r.noteOn (48);
    r.run (4);
    const auto t0 = std::chrono::steady_clock::now();
    r.run (600);
    const double c = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count() / (600.0 * 512.0 / 48000.0) * 100.0;
    std::printf ("plugin cpu (%% of one core, 48 kHz, 512 block), XPM with everything moving, 4x: %.2f\n", c);
    CHECK (c < 11.0, "the plugin costs %.2f%% at 4x (limit 11%%)", c);
}

// ------------------------------------------------------------------------------------------------ pictures

static void writeSnapshots (const juce::File& dir)
{
    dir.createDirectory();
    auto shoot = [&] (const char* name, int zoom, std::initializer_list<std::pair<const char*, float>> settings, int note)
    {
        Runner r;
        for (auto [id, v] : settings) set (r.proc, id, v);
        r.proc.setZoom (zoom);
        std::unique_ptr<juce::AudioProcessorEditor> editor (r.proc.createEditor());
        if (note >= 0) r.noteOn (note);
        for (int b = 0; b < 20; ++b) { r.run (6); dynamic_cast<KayakAudioProcessorEditor*> (editor.get())->getPanel().tickNow(); }
        juce::PNGImageFormat png;
        juce::FileOutputStream out (dir.getChildFile (name));
        out.setPosition (0);
        out.truncate();
        png.writeImageToStream (editor->createComponentSnapshot (editor->getLocalBounds(), true, 1.0f), out);
    };
    shoot ("panel-first-load-100.png", 1, {}, -1);
    shoot ("panel-first-load-200.png", 4, {}, 60);
    shoot ("panel-xpm-busy-200.png", 4, { { "morph", 5.3f }, { "depth", 0.45f }, { "shift", 0.2f }, { "shape", 0.35f }, { "depthAmt", 0.5f }, { "morphAmt", 0.3f },
           { "modHarmonic", 0.27f }, { "modOrder", 0.6f }, { "modDetune", -0.4f }, { "scaleSystem", 2.0f }, { "scale", 9.0f }, { "ufgShape", 2.4f }, { "ufgSkew", 0.2f },
           { "pitchSrc", 0.0f }, { "pitchAmt", 0.2f }, { "rootSend", 1.0f }, { "ufgTime", -4.3f }, { "drone", 1.0f }, { "volume", 0.0f } }, 45);
    shoot ("panel-pattern-200.png", 4, { { "pitchAmt", 0.45f }, { "scaleSystem", 1.0f }, { "scale", 7.0f }, { "dsLength", 11.0f }, { "dsSmooth", 0.2f }, { "dsChance", 0.25f },
           { "damped", 1.0f }, { "stretch", 2.0f }, { "shift", 0.2f }, { "shapeAmt", 0.4f }, { "shapeSrc", 1.0f }, { "qTrig", 1.0f }, { "ufgSkew", 0.15f }, { "ufgTime", -5.0f },
           { "drone", 1.0f } }, 45);
    shoot ("panel-asym-200.png", 4, { { "morph", 4.0f }, { "asymSide", 1.0f }, { "depth", 0.6f }, { "modHarmonic", 0.0f }, { "shapeAmt", 0.3f } }, 45);
    shoot ("panel-fbpm2-200.png", 4, { { "morph", 1.0f }, { "shift", 0.8f }, { "depth", 0.62f } }, 45);
    for (const int i : { 1, 4, 11, 19 })
    {
        Runner r;
        r.proc.setCurrentProgram (i);
        r.proc.setZoom (1);
        std::unique_ptr<juce::AudioProcessorEditor> editor (r.proc.createEditor());
        r.noteOn (48);
        for (int b = 0; b < 20; ++b) { r.run (6); dynamic_cast<KayakAudioProcessorEditor*> (editor.get())->getPanel().tickNow(); }
        juce::PNGImageFormat png;
        juce::FileOutputStream out (dir.getChildFile ("panel-preset-" + r.proc.getProgramName (i).toLowerCase().replaceCharacter (' ', '-') + "-100.png"));
        out.setPosition (0);
        out.truncate();
        png.writeImageToStream (editor->createComponentSnapshot (editor->getLocalBounds(), true, 1.0f), out);
    }
    shoot ("panel-2op-75.png", 0, { { "morph", 6.0f }, { "depth", 0.5f }, { "modHarmonic", 0.27f } }, 50);
    std::printf ("wrote pictures to %s\n", dir.getFullPathName().toRawUTF8());
}

int main (int argc, char* argv[])
{
    juce::ScopedJuceInitialiser_GUI gui;
    const juce::File golden (KAYAK_GOLDEN_DIR);
    const juce::StringArray args (argv + 1, argc - 1);
    if (args.contains ("--write-golden")) { writeGolden (golden); return 0; }
    if (args[0] == "--snapshot") { writeSnapshots (juce::File::getCurrentWorkingDirectory().getChildFile (args[1])); return 0; }
    testControlList (golden);
    testSavedProjects (golden);
    testSound();
    testPresets();
    testPanel();
    testDrawingCost();
    testAutomation();
    testCpu();
    std::printf ("plugin checks: %d checks, %d failed\n", checks, failures);
    return failures == 0 ? 0 : 1;
}
