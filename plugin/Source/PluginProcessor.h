// The plugin wrapper. It talks to Logic, reads the control values and the MIDI and passes them to the engine.
// It contains no sound-making code.

#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <kayak/Engine.h>
#include <kayak/Presets.h>
#include "Parameters.h"

class KayakAudioProcessor : public juce::AudioProcessor, private juce::AudioProcessorParameter::Listener
{
public:
    KayakAudioProcessor();
    ~KayakAudioProcessor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override  { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 20.0; }   // the longest Release

    // Programs = the Preset menu: 0 is "Init" (every control at its default), then the presets of the engine's Presets.h.
    // Each sets every control except Quality, and the pattern.
    int getNumPrograms() override { return kayak::presets::kNumPresets; }
    int getCurrentProgram() override { return program.load(); }           // the one chosen last (saved with the project)
    void setCurrentProgram (int) override;
    const juce::String getProgramName (int) override;
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState& getValueTreeState() { return apvts; }
    kayak::Params readParams() const;                                 // what the engine is given
    kayak::Engine& getEngine() { return engine; }
    kayak::Pattern savedPattern() const;                              // the pattern as the project saves it
    void setScopeActive (bool on) { engine.setScopeActive (on); }     // the panel is open: record the scopes

    // The panel's zoom (saved with the project). Index into kZooms.
    static constexpr int kNumZooms = 5;
    static constexpr float kZooms[kNumZooms] = { 0.75f, 1.0f, 1.25f, 1.5f, 2.0f };
    static constexpr int kDefaultZoom = 1;
    int getZoom() const { return zoom.load(); }
    void setZoom (int z) { zoom = juce::jlimit (0, kNumZooms - 1, z); }

private:
    void handleMidi (const juce::MidiMessage&);
    void setPattern (const kayak::Pattern&);                          // any thread; the engine takes it up at its next block
    void takePattern();                                               // audio thread
    static juce::String patternToText (const kayak::Pattern&);
    static kayak::Pattern patternFromText (const juce::String&);

    // New Step, New All, Undo and Length: were they moved by hand (on the panel) or by automation? And no press is missed,
    // however short.
    void parameterValueChanged (int index, float value) override;
    void parameterGestureChanged (int index, bool starting) override;
    struct Hand
    {
        juce::AudioProcessorParameter* param = nullptr;
        std::atomic<bool> held { false }, touched { false }, pressed { false };
        bool byHand() { const bool was = touched.exchange (false); return held.load() || was; }
    };
    enum { HandNewStep, HandNewAll, HandUndo, HandLength, kNumHands };
    Hand hands[kNumHands];

    mutable juce::SpinLock patternLock;                               // guards the next three
    kayak::Pattern savedCopy, incoming;
    bool hasIncoming = false;

    juce::AudioProcessorValueTreeState apvts;
    kayak::Engine engine;
    std::atomic<int> zoom { kDefaultZoom }, program { 0 };
    bool wasPlaying = false;
    std::array<std::atomic<float>*, KyParams::kNumControls> values {};      // in the order of KAYAK_CONTROLS

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (KayakAudioProcessor)
};
