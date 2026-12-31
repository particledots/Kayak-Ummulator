// The panel's own controls: knobs, switches (pill rows, lamp lists, option lamps), buttons, menus, and the look.
// Copied from TZULATOR. New here: the Morph ring and the two Root Send lamps.

#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "Style.h"

class KyLookAndFeel : public juce::LookAndFeel_V4
{
public:
    KyLookAndFeel();
    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos, float start, float end, juce::Slider&) override;
    void drawComboBox (juce::Graphics&, int w, int h, bool down, int bx, int by, int bw, int bh, juce::ComboBox&) override;
    void positionComboBoxText (juce::ComboBox&, juce::Label&) override;
    juce::Font getComboBoxFont (juce::ComboBox&) override { return KyStyle::menuFont(); }
    juce::Font getPopupMenuFont() override { return KyStyle::font (13.0f); }
    juce::Font getSliderPopupFont (juce::Slider&) override { return KyStyle::font (13.0f); }
    juce::Font getLabelFont (juce::Label&) override { return KyStyle::menuFont(); }

    // The room a closed menu has for its text (panel units): the text is centred left of the arrow and must not reach it.
    static float menuTextRoom (const juce::ComboBox& box) { return (float) box.getWidth() - 20.0f; }
};

// A knob bound to one parameter: a black skirt with a cream cap and a dark pointer line, inside its gold range arc.
// The bounds are the arc's square plus 2 units, so the whole ring can be grabbed.
class KyKnob : public juce::Slider
{
public:
    KyKnob (juce::AudioProcessorValueTreeState&, const char* paramId);
private:
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
};

// A round push button bound to an on/off parameter: on while it is held down, off when let go.
class KyButton : public juce::Component
{
public:
    explicit KyButton (juce::RangedAudioParameter&);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override { press(); }
    void mouseUp (const juce::MouseEvent&) override { release(); }
    void press();               // what the mouse does (also used by the check program)
    void release();
    bool isDown() const { return on; }
private:
    juce::RangedAudioParameter& param;
    bool on = false, held = false;
    juce::ParameterAttachment attachment;
};

// A switch bound to one parameter, drawn in one of three ways:
//   Pill:   a row of choices in a gold pill; the chosen one is lit by a blue lamp. Segments are as wide as their labels need.
//   List:   choices stacked with a lamp each.
//   Option: one on/off lamp with its label.
class KySegments : public juce::Component
{
public:
    enum class Kind { Pill, List, Option };
    KySegments (juce::RangedAudioParameter&, juce::StringArray labels, Kind kind, float rowHeight = 15.0f);

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    const juce::StringArray& getLabels() const { return labels; }
    void setUpsideDown() { upsideDown = true; repaint(); }      // List: the last choice is drawn at the top
    // True when every label fits its segment / row (for the check program).
    bool labelsFit() const;
    // The width a pill needs at least for its labels; the width an Option needs.
    static float pillMinWidth (const juce::StringArray&);
    static float optionWidth (const juce::String& label);

private:
    std::vector<float> pillEdges() const;      // x of every segment border, 0 .. width
    juce::RangedAudioParameter& param;
    juce::StringArray labels;
    Kind kind;
    float rowH;
    bool upsideDown = false;
    int selected = 0;
    juce::ParameterAttachment attachment;
};

// Root Send: two lamps, OSC and UFG, for one four-way choice (OSC / OSC + UFG / UFG / None). A click turns that lamp over.
class KySend : public juce::Component
{
public:
    explicit KySend (juce::RangedAudioParameter&);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent& e) override { toggle ((float) e.x < kSecond - 4.0f ? 0 : 1); }
    void toggle (int which);                       // 0 = OSC, 1 = UFG (also used by the check program)
    bool isLit (int which) const;
    static constexpr float kSecond = 64.0f;        // where the second lamp's half begins
private:
    int selected = 0;
    juce::ParameterAttachment attachment;
};

// The Morph ring: the eight positions with a lamp each, and an endless knob in the middle. Click a name to go there,
// drag the knob to move between positions (hold Shift for finer moves; it turns round and round), double-click it to
// snap to the nearest.
class KyMorphRing : public juce::Component
{
public:
    explicit KyMorphRing (juce::RangedAudioParameter&);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void choose (int position);                    // what a click on a name does (also used by the check program)
    void turnTo (float position);                  // what dragging does: any number, brought back onto the ring (also for the check)
    void setPlaying (float position);              // where the sound is, with modulation (the lit lamps)
    juce::Array<juce::Rectangle<float>> nameBoxes() const;    // for the check program
    static constexpr int kW = 212, kH = 172;
private:
    juce::Point<float> lampAt (int i) const;
    juce::Rectangle<float> nameBox (int i) const;
    float value = 7.0f, playing = 7.0f, dragFrom = 7.0f;
    bool dragging = false;
    juce::ParameterAttachment attachment;
};

// The Preset menu. Unlike a plain menu it also acts when the entry that is already shown is chosen: that brings the preset
// back as it was.
class KyPresetMenu : public juce::ComboBox
{
public:
    std::function<void (int)> onChosen;            // which entry, from 0
    void showPopup() override;
};

// A drop-down menu bound to a choice parameter.
class KyMenu : public juce::ComboBox
{
public:
    KyMenu (juce::AudioProcessorValueTreeState&, const char* paramId, const juce::String& name);
private:
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> attachment;
};
