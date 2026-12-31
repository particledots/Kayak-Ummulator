#include "Controls.h"
#include <KyFontData.h>
#include <kayak/Params.h>

using namespace KyStyle;

// ------------------------------------------------------------------------------------------------ fonts

namespace
{
    juce::Typeface::Ptr load (const char* data, int size)
    {
        return juce::Typeface::createSystemTypefaceFor (data, (size_t) size);
    }
    struct Faces
    {
        juce::Typeface::Ptr regular = load (KyFontData::SpaceGroteskRegular_ttf, KyFontData::SpaceGroteskRegular_ttfSize);
        juce::Typeface::Ptr medium  = load (KyFontData::SpaceGroteskMedium_ttf, KyFontData::SpaceGroteskMedium_ttfSize);
        juce::Typeface::Ptr title   = load (KyFontData::MarcellusRegular_ttf, KyFontData::MarcellusRegular_ttfSize);
    };
    Faces& faces() { static Faces f; return f; }

    juce::Font make (juce::Typeface::Ptr face, float size, float spacing)
    {
        // If a font could not be read for any reason, fall back to the system font rather than draw nothing.
        juce::FontOptions o = face != nullptr ? juce::FontOptions (face) : juce::FontOptions();
        juce::Font f (o.withPointHeight (size));
        if (spacing > 0.0f)
            f = f.withExtraKerningFactor (spacing / f.getHeight());
        return f;
    }

    constexpr float kPillPad = 15.5f;      // what a segment needs beside its label (the lamp left of it, and room)
}

juce::Font KyStyle::font (float size, bool medium, float spacing)
{
    return make (medium ? faces().medium : faces().regular, size, spacing);
}

juce::Font KyStyle::titleFont()
{
    return make (faces().title, titleSize, titleSpacing);
}

// ------------------------------------------------------------------------------------------------ look

KyLookAndFeel::KyLookAndFeel()
{
    setColour (juce::PopupMenu::backgroundColourId, menu());
    setColour (juce::PopupMenu::textColourId, text());
    setColour (juce::PopupMenu::highlightedBackgroundColourId, lampFill());
    setColour (juce::PopupMenu::highlightedTextColourId, text());
    setColour (juce::ComboBox::textColourId, text());
    setColour (juce::ComboBox::backgroundColourId, panel());
    setColour (juce::ComboBox::outlineColourId, gold());
    setColour (juce::ComboBox::arrowColourId, gold());
    setColour (juce::BubbleComponent::backgroundColourId, menu());
    setColour (juce::BubbleComponent::outlineColourId, gold());
    setColour (juce::TooltipWindow::textColourId, text());
    setColour (juce::Label::textColourId, text());
}

void KyLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float start, float end,
                                      juce::Slider& slider)
{
    const float dimA = dimOf (slider);
    const auto r = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h);
    const float ring = juce::jmin (r.getWidth(), r.getHeight()) * 0.5f - 2.0f;   // the gold range arc (2 units of margin)
    const float u = 2.0f * ring / 62.0f;                                   // one panel unit of the 62-unit knob
    const auto c = r.getCentre();

    // The gold range arc (7:30 round to 4:30) with a dot at each end is drawn here, not in the fixed artwork,
    // so a dimmed knob dims with its arc.
    {
        juce::Path arcPath;
        arcPath.addCentredArc (c.x, c.y, ring, ring, 0.0f, juce::degreesToRadians (-135.0f), juce::degreesToRadians (135.0f), true);
        g.setColour (gold().withMultipliedAlpha (dimA));
        g.strokePath (arcPath, juce::PathStrokeType (0.9f));
        const float d = ring * 0.70710678f;
        g.fillEllipse (c.x - d - 1.8f, c.y + d - 1.8f, 3.6f, 3.6f);
        g.fillEllipse (c.x + d - 1.8f, c.y + d - 1.8f, 3.6f, 3.6f);
    }
    auto disc = [&] (float radius, juce::Colour fill, juce::Colour line, float lw)
    {
        g.setColour (fill.withMultipliedAlpha (dimA));
        g.fillEllipse (c.x - radius, c.y - radius, radius * 2.0f, radius * 2.0f);
        g.setColour (line.withMultipliedAlpha (dimA));
        g.drawEllipse (c.x - radius, c.y - radius, radius * 2.0f, radius * 2.0f, lw);
    };
    disc (22.0f * u, skirt(), skirtLine(), 1.2f * u);
    disc (16.0f * u, cap(), capLine(), 0.8f * u);

    const float a = start + pos * (end - start);
    const float sx = std::sin (a), sy = -std::cos (a);
    juce::Path p;
    p.startNewSubPath (c.x + 5.0f * u * sx, c.y + 5.0f * u * sy);
    p.lineTo (c.x + 15.0f * u * sx, c.y + 15.0f * u * sy);
    g.setColour (pointer().withMultipliedAlpha (dimA));
    g.strokePath (p, juce::PathStrokeType (juce::jmax (2.0f * u, 1.2f), juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
}

void KyLookAndFeel::drawComboBox (juce::Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox& box)
{
    const auto r = juce::Rectangle<float> (0.0f, 0.0f, (float) w, (float) h).reduced (0.5f);
    g.setColour (gold().withMultipliedAlpha (dimOf (box)));
    g.drawRoundedRectangle (r, r.getHeight() * 0.5f, 0.8f);
    juce::Path chevron;
    const float cx = (float) w - 13.0f, cy = (float) h * 0.5f;
    chevron.startNewSubPath (cx - 4.0f, cy - 2.5f);
    chevron.lineTo (cx, cy + 2.5f);
    chevron.lineTo (cx + 4.0f, cy - 2.5f);
    g.strokePath (chevron, juce::PathStrokeType (0.9f));
}

void KyLookAndFeel::positionComboBoxText (juce::ComboBox& box, juce::Label& label)
{
    label.setBorderSize (juce::BorderSize<int> (0));
    label.setBounds (0, 0, box.getWidth() - 14, box.getHeight());
    label.setJustificationType (juce::Justification::centred);
    label.setFont (menuFont());
}

// ------------------------------------------------------------------------------------------------ knob

KyKnob::KyKnob (juce::AudioProcessorValueTreeState& state, const char* paramId)
    : juce::Slider (juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::NoTextBox)
{
    setRotaryParameters (juce::degreesToRadians (-135.0f), juce::degreesToRadians (135.0f), true);
    setPopupDisplayEnabled (true, true, nullptr);
    setVelocityModeParameters (0.6, 1, 0.0, true, juce::ModifierKeys::shiftModifier);   // hold Shift for fine moves
    attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (state, paramId, *this);
    if (auto* p = state.getParameter (paramId))
        setDoubleClickReturnValue (true, p->convertFrom0to1 (p->getDefaultValue()));   // double-click: back to default
}

// ------------------------------------------------------------------------------------------------ button

KyButton::KyButton (juce::RangedAudioParameter& p)
    : param (p), attachment (p, [this] (float v) { on = v > 0.5f; repaint(); }, nullptr)
{
    attachment.sendInitialUpdate();
}

void KyButton::paint (juce::Graphics& g)
{
    const auto c = getLocalBounds().toFloat().getCentre();
    const float a = dimOf (*this);
    auto disc = [&] (float r, juce::Colour fill, juce::Colour line, float lw)
    {
        g.setColour (fill.withMultipliedAlpha (a));
        g.fillEllipse (c.x - r, c.y - r, 2.0f * r, 2.0f * r);
        g.setColour (line.withMultipliedAlpha (a));
        g.drawEllipse (c.x - r, c.y - r, 2.0f * r, 2.0f * r, lw);
    };
    disc (11.0f, skirt(), gold(), 0.9f);
    disc (on ? 5.9f : 6.6f, cap(), capLine(), 0.9f);
    if (on) drawLamp (g, c.x, c.y, true, 2.6f);
}

void KyButton::press()
{
    if (! isEnabled() || held) return;
    held = true;
    attachment.beginGesture();
    attachment.setValueAsPartOfGesture (1.0f);
}

void KyButton::release()
{
    if (! held) return;
    held = false;
    attachment.setValueAsPartOfGesture (0.0f);
    attachment.endGesture();
}

// ------------------------------------------------------------------------------------------------ segments

KySegments::KySegments (juce::RangedAudioParameter& p, juce::StringArray l, Kind k, float rowHeight)
    : param (p), labels (std::move (l)), kind (k), rowH (rowHeight),
      attachment (p, [this] (float v) { selected = juce::roundToInt (v); repaint(); }, nullptr)
{
    attachment.sendInitialUpdate();
}

float KySegments::pillMinWidth (const juce::StringArray& l)
{
    float t = 0.0f;
    for (const auto& s : l) t += widthOf (s, pillFont()) + kPillPad;
    return t;
}

float KySegments::optionWidth (const juce::String& label)
{
    return std::ceil (17.0f + widthOf (label, labelFont()) + 3.0f);     // lamp, gap, label
}

std::vector<float> KySegments::pillEdges() const
{
    // Segments share the width in proportion to what their labels need.
    const int n = labels.size();
    std::vector<float> need ((size_t) n), edges ((size_t) n + 1);
    float total = 0.0f;
    for (int i = 0; i < n; ++i) total += (need[(size_t) i] = widthOf (labels[i], pillFont()) + kPillPad);
    float x = 0.0f;
    edges[0] = 0.0f;
    for (int i = 0; i < n; ++i)
    {
        x += need[(size_t) i] * (float) getWidth() / total;
        edges[(size_t) i + 1] = x;
    }
    return edges;
}

bool KySegments::labelsFit() const
{
    const int n = labels.size();
    if (kind == Kind::Pill)
        return pillMinWidth (labels) <= (float) getWidth() + 0.01f;
    if (kind == Kind::Option)
        return optionWidth (labels[0]) <= (float) getWidth() + 0.01f;
    for (int i = 0; i < n; ++i)
        if (17.0f + widthOf (labels[i], labelFont()) > (float) getWidth()) return false;
    return (float) n * rowH <= (float) getHeight() + 0.01f;
}

void KySegments::paint (juce::Graphics& g)
{
    const auto b = getLocalBounds().toFloat();
    const int n = labels.size();
    const float a = dimOf (*this);

    switch (kind)
    {
        case Kind::Option:
        {
            const bool on = selected == 1;
            drawLamp (g, b.getX() + 8.0f, b.getCentreY(), on, on ? 3.2f : 3.0f, a);
            textIn (g, labels[0], labelFont(), b.getX() + 17.0f, b.getCentreY() + 3.4f,
                    (on ? text() : soft()).withMultipliedAlpha (a), juce::Justification::centredLeft);
            return;
        }

        case Kind::List:
        {
            for (int i = 0; i < n; ++i)
            {
                const float cy = b.getY() + rowH * ((float) (upsideDown ? n - 1 - i : i) + 0.5f);
                const bool on = selected == i;
                drawLamp (g, b.getX() + 8.0f, cy, on, on ? 3.2f : 3.0f, a);
                textIn (g, labels[i], labelFont(), b.getX() + 17.0f, cy + 3.4f, (on ? text() : muted()).withMultipliedAlpha (a),
                        juce::Justification::centredLeft);
            }
            return;
        }

        case Kind::Pill:
        {
            const auto r = b.reduced (0.5f);
            g.setColour (gold().withMultipliedAlpha (a));
            g.drawRoundedRectangle (r, r.getHeight() * 0.5f, 0.7f);
            const auto e = pillEdges();
            for (int i = 1; i < n; ++i)
                g.fillRect (e[(size_t) i] - 0.35f, r.getY() + 0.5f, 0.7f, r.getHeight() - 1.0f);
            for (int i = 0; i < n; ++i)
            {
                const bool on = selected == i;
                const float cx = (e[(size_t) i] + e[(size_t) i + 1]) * 0.5f, cy = r.getCentreY();
                textIn (g, labels[i], pillFont(), cx + (on ? 4.0f : 0.0f), cy + 3.4f, (on ? text() : muted()).withMultipliedAlpha (a), juce::Justification::centred);
                if (on)
                    drawLamp (g, cx - widthOf (labels[i], pillFont()) * 0.5f - 2.5f, cy, true, 2.2f, a);
            }
            return;
        }
    }
}

void KySegments::mouseDown (const juce::MouseEvent& e)
{
    if (! isEnabled()) return;
    const int n = labels.size();
    if (kind == Kind::Option)
    {
        attachment.setValueAsCompleteGesture (selected == 1 ? 0.0f : 1.0f);
        return;
    }
    int i = 0;
    if (kind == Kind::List)
    {
        i = juce::jlimit (0, n - 1, (int) ((float) e.y / rowH));
        if (upsideDown) i = n - 1 - i;
    }
    else
    {
        const auto edges = pillEdges();
        while (i < n - 1 && (float) e.x >= edges[(size_t) i + 1]) ++i;
    }
    attachment.setValueAsCompleteGesture ((float) i);
}

// ------------------------------------------------------------------------------------------------ Root Send

KySend::KySend (juce::RangedAudioParameter& p)
    : attachment (p, [this] (float v) { selected = juce::roundToInt (v); repaint(); }, nullptr)
{
    attachment.sendInitialUpdate();
}

bool KySend::isLit (int which) const
{
    return selected == kayak::SendBoth || selected == (which == 0 ? kayak::SendOsc : kayak::SendUfg);
}

void KySend::toggle (int which)
{
    const bool osc = isLit (0) != (which == 0), ufg = isLit (1) != (which == 1);
    attachment.setValueAsCompleteGesture ((float) (osc ? (ufg ? kayak::SendBoth : kayak::SendOsc)
                                                       : (ufg ? kayak::SendUfg : kayak::SendNone)));
}

void KySend::paint (juce::Graphics& g)
{
    const float cy = (float) getHeight() * 0.5f;
    for (int i = 0; i < 2; ++i)
    {
        const float x = i == 0 ? 0.0f : kSecond;
        const bool on = isLit (i);
        drawLamp (g, x + 8.0f, cy, on, on ? 3.2f : 3.0f);
        textIn (g, i == 0 ? "OSC" : "UFG", labelFont(), x + 17.0f, cy + 3.4f, on ? text() : soft(), juce::Justification::centredLeft);
    }
}

// ------------------------------------------------------------------------------------------------ Morph ring

namespace
{
    const char* const kMorphNames[8] = { "FMNT", "FBPM2", "2OP2", "XPM2", "ASYM", "XPM", "2OP", "FBPM" };
    constexpr float kRing = 52.0f, kRingX = 106.0f, kRingY = 84.0f;
}

KyMorphRing::KyMorphRing (juce::RangedAudioParameter& p)
    : attachment (p, [this] (float v) { value = v; repaint(); }, nullptr)
{
    setSize (kW, kH);
    attachment.sendInitialUpdate();
}

juce::Point<float> KyMorphRing::lampAt (int i) const
{
    const float a = juce::MathConstants<float>::twoPi * (float) i / 8.0f;
    return { kRingX + kRing * std::sin (a), kRingY - kRing * std::cos (a) };
}

juce::Rectangle<float> KyMorphRing::nameBox (int i) const
{
    const auto p = lampAt (i);
    const float w = widthOf (kMorphNames[i], labelFont());
    if (i == 0) return { p.x - w * 0.5f, p.y - 21.0f, w, 10.0f };
    if (i == 4) return { p.x - w * 0.5f, p.y + 10.5f, w, 10.0f };
    return { i < 4 ? p.x + 11.0f : p.x - 11.0f - w, p.y - 5.0f, w, 10.0f };
}

juce::Array<juce::Rectangle<float>> KyMorphRing::nameBoxes() const
{
    juce::Array<juce::Rectangle<float>> a;
    for (int i = 0; i < 8; ++i) a.add (nameBox (i));
    return a;
}

void KyMorphRing::setPlaying (float p)
{
    if (std::fabs (p - playing) < 0.004f) return;
    playing = p;
    repaint();
}

void KyMorphRing::paint (juce::Graphics& g)
{
    g.setColour (gold());
    g.drawEllipse (kRingX - kRing, kRingY - kRing, 2.0f * kRing, 2.0f * kRing, 0.9f);
    for (int i = 0; i < 8; ++i)
    {
        const auto p = lampAt (i);
        g.setColour (panel());
        g.fillEllipse (p.x - 8.0f, p.y - 8.0f, 16.0f, 16.0f);
        // the two positions the sound lies between are lit, each by how near it is
        float d = std::fabs (playing - (float) i);
        d = juce::jmin (d, 8.0f - d);
        const float near = juce::jmax (0.0f, 1.0f - d);
        drawLamp (g, p.x, p.y, false, 3.0f);
        if (near > 0.02f) drawLamp (g, p.x, p.y, true, 3.2f, near);
        const auto b = nameBox (i);
        textIn (g, kMorphNames[i], labelFont(), b.getX(), p.y + (i == 0 ? -12.0f : (i == 4 ? 19.0f : 3.4f)),
                near > 0.5f ? text() : soft(), juce::Justification::centredLeft);
    }
    const float u = 26.0f / 31.0f;
    auto disc = [&] (float r, juce::Colour fill, juce::Colour line, float lw)
    {
        g.setColour (fill);
        g.fillEllipse (kRingX - r, kRingY - r, 2.0f * r, 2.0f * r);
        g.setColour (line);
        g.drawEllipse (kRingX - r, kRingY - r, 2.0f * r, 2.0f * r, lw);
    };
    disc (22.0f * u, skirt(), skirtLine(), 1.0f);
    disc (16.0f * u, cap(), capLine(), 0.7f);
    const float a = juce::MathConstants<float>::twoPi * value / 8.0f, sx = std::sin (a), sy = -std::cos (a);
    juce::Path p;
    p.startNewSubPath (kRingX + 5.0f * u * sx, kRingY + 5.0f * u * sy);
    p.lineTo (kRingX + 15.0f * u * sx, kRingY + 15.0f * u * sy);
    g.setColour (pointer());
    g.strokePath (p, juce::PathStrokeType (1.8f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
}

void KyMorphRing::choose (int i)
{
    // FMNT is both ends of the control: the nearer one is taken, so automation does not run round the whole ring
    attachment.setValueAsCompleteGesture ((i & 7) == 0 ? (value > 4.0f ? 8.0f : 0.0f) : (float) (i & 7));
}

void KyMorphRing::turnTo (float v)
{
    attachment.setValueAsPartOfGesture (kayak::onRing (v));
}

void KyMorphRing::mouseDown (const juce::MouseEvent& e)
{
    dragging = false;
    if (e.position.getDistanceFrom ({ kRingX, kRingY }) < 28.0f)
    {
        dragging = true;
        dragFrom = value;
        attachment.beginGesture();
        return;
    }
    for (int i = 0; i < 8; ++i)
        if (e.position.getDistanceFrom (lampAt (i)) < 10.0f || nameBox (i).expanded (4.0f, 4.0f).contains (e.position))
            { choose (i); return; }
}

void KyMorphRing::mouseDrag (const juce::MouseEvent& e)
{
    if (! dragging) return;
    const float move = (float) (e.getDistanceFromDragStartX() - e.getDistanceFromDragStartY());
    turnTo (dragFrom + move / (e.mods.isShiftDown() ? 400.0f : 80.0f));
}

void KyMorphRing::mouseUp (const juce::MouseEvent&)
{
    if (dragging) attachment.endGesture();
    dragging = false;
}

void KyMorphRing::mouseDoubleClick (const juce::MouseEvent& e)
{
    if (e.position.getDistanceFrom ({ kRingX, kRingY }) < 28.0f) choose (juce::roundToInt (value));
}

// ------------------------------------------------------------------------------------------------ menu

void KyPresetMenu::showPopup()
{
    juce::PopupMenu menu;
    const int shown = getSelectedId();
    for (int i = 0; i < getNumItems(); ++i) menu.addItem (getItemId (i), getItemText (i), true, getItemId (i) == shown);
    menu.setLookAndFeel (&getLookAndFeel());
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withItemThatMustBeVisible (shown).withInitiallySelectedItem (shown)
                            .withMinimumWidth (getWidth()).withMaximumNumColumns (1).withStandardItemHeight (getHeight() - 2),
                        [box = juce::Component::SafePointer<KyPresetMenu> (this)] (int id)
                        {
                            if (box == nullptr) return;
                            box->hidePopup();
                            if (id > 0 && box->onChosen) box->onChosen (id - 1);
                        });
}

KyMenu::KyMenu (juce::AudioProcessorValueTreeState& state, const char* paramId, const juce::String& name)
{
    setName (name);
    if (auto* p = dynamic_cast<juce::AudioParameterChoice*> (state.getParameter (paramId)))
        addItemList (p->choices, 1);
    attachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (state, paramId, *this);
}
