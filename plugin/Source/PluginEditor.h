// The Kayak Ummulator panel in the "gold sections" look. Laid out at 900 x 806 units like the approved draft
// (docs/panel-draft.png, 2026-12-30) and scaled to the window by the Zoom menu (75% to 200%, saved with the project).
//
// Drawing is split in two so the panel stays light to draw (as in TZULATOR):
//   - the fixed artwork (frames, titles, flow lines) is a child component drawn once into a stored picture;
//   - 30 times a second only the live parts are redrawn: the scopes, the lamps, and any text that has changed.
//     Nothing is drawn while the window is closed.
//
// A control that does nothing at the moment, or that arrives in a later milestone, is dimmed.

#pragma once

#include "PluginProcessor.h"
#include "Controls.h"
#include <array>

class KayakPanel : public juce::Component, private juce::Timer
{
public:
    explicit KayakPanel (KayakAudioProcessor&);
    ~KayakPanel() override;

    void paintOverChildren (juce::Graphics&) override;
    void attachPopups (juce::Component* parent);
    void tickNow() { timerCallback(); }     // for the check program: what the timer does 30 times a second

    std::function<void (int)> onZoomChosen;
    juce::ComboBox& getZoomMenu() { return zoomMenu; }
    juce::ComboBox& getPresetMenu() { return presetMenu; }

    // For the check program.
    juce::Component& getBackdrop() { return backdrop; }
    juce::Array<juce::Rectangle<int>> liveAreas() const;                                  // what can be redrawn
    const juce::Array<juce::Rectangle<int>>& lastTickAreas() const { return tickAreas; }  // what the last tick redrew
    std::vector<juce::Rectangle<float>> textBoxes();                                      // every text drawn now
    juce::Component* findControl (const juce::String& id) const;
    juce::String shownText (const juce::String& id) const;
    enum Trace { TraceSine, TraceCosine, TraceMod, kNumTraces };
    const std::vector<float>& trace (int which) const { return traces[(size_t) which]; }
    const std::vector<juce::Point<float>>& figure() const { return xy; }

private:
    struct Backdrop : public juce::Component
    {
        void paint (juce::Graphics& g) override { KayakPanel::paintArt (g); }
    };
    struct Live                                             // one live part, redrawn when its state text changes
    {
        juce::String id;
        juce::Rectangle<float> area;
        std::function<juce::String()> state;
        std::function<void (juce::Graphics&, const juce::String&)> draw;
        juce::String shown;
    };
    using J = juce::Justification;

    static void paintArt (juce::Graphics&);
    void timerCallback() override;
    void keep (const juce::String& name, std::unique_ptr<juce::Component>, juce::Rectangle<float>);
    juce::RangedAudioParameter& param (const char* id);
    // A knob with its name and value under it (or, with 'aside', to its right).
    void knob (const char* id, float cx, float cy, bool big, const char* name, std::function<juce::String()> text,
               float valueWidth = 48.0f, bool aside = false);
    void segs (const char* id, juce::StringArray labels, juce::Rectangle<float>, KySegments::Kind, float rowH = 15.0f);
    void button (const char* id, float cx, float cy, const char* name);
    KyMenu& menu (const char* id, const juce::String& name, juce::Rectangle<float>);
    void caption (const char* id, const char* words, float x, float y, J, float size, float spacing, juce::Colour);
    void value (const char* id, float x, float y, float width, J, std::function<juce::String()>);
    void updateDimming();
    void updateMenus();
    void updateScopes();
    bool isDimmed (const juce::String& id) const;

    KayakAudioProcessor& proc;
    KyLookAndFeel lnf;
    Backdrop backdrop;
    std::vector<std::unique_ptr<juce::Component>> owned;
    std::vector<std::pair<juce::String, juce::Component*>> byId;
    std::vector<Live> lives;
    juce::Array<juce::Rectangle<int>> tickAreas;
    juce::ComboBox presetMenu, zoomMenu;
    KyMenu* qualityMenu = nullptr;
    KyMenu* scaleMenu = nullptr;
    KyMorphRing* ring = nullptr;
    int namedSystem = -1;                                    // which system's scale names the Scale menu shows
    std::array<std::vector<float>, kNumTraces> traces;
    std::vector<juce::Point<float>> xy;                      // sine against cosine
    float outLevel = 0.0f;
};

class KayakAudioProcessorEditor : public juce::AudioProcessorEditor
{
public:
    explicit KayakAudioProcessorEditor (KayakAudioProcessor&);
    void paint (juce::Graphics&) override;
    void resized() override;
    KayakPanel& getPanel() { return panel; }

private:
    void applyZoom (int zoomIndex);
    KayakAudioProcessor& proc;
    KayakPanel panel;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (KayakAudioProcessorEditor)
};
