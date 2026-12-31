#include "PluginEditor.h"
#include <kayak/Scales.h>

using namespace KyStyle;
using Kind = KySegments::Kind;

namespace
{
    // Section geometry (panel units), from the approved draft; shared by the controls and the artwork.
    constexpr float kAY = 110.0f, kAH = 158.0f;      // UFG, delta-sigma
    constexpr float kBY = 290.0f, kBH = 130.0f;      // Root, Mod
    constexpr float kCY = 442.0f, kCH = 246.0f;      // pitch and pulsar, Morph, shaping, sine / cosine
    constexpr float kDY = 710.0f, kDH = 84.0f;       // play, output
    constexpr float kL = 14.0f, kR = 458.0f;         // the left edges of the two columns

    const juce::Rectangle<float> kUfgBox { 322, kAY + 16, 114, 64 }, kStepBox { 472, kAY + 16, 400, 52 }, kModBox { 752, kBY + 88, 120, 34 },
                                 kFigureBox { 756, kCY + 18, 116, 116 }, kSineBox { 756, kCY + 144, 116, 42 }, kCosineBox { 756, kCY + 192, 116, 42 };

    void frame (juce::Graphics& g, float x, float y, float w, float h, const juce::String& title)
    {
        g.setColour (gold());
        g.drawRoundedRectangle (x, y, w, h, 10.0f, 0.9f);
        const float tw = widthOf (title, capsFont());
        g.setColour (panel());
        g.fillRect (x + 12.0f, y - 5.0f, tw + 12.0f, 10.0f);
        textIn (g, title, capsFont(), x + 18.0f, y + 4.0f, goldText(), juce::Justification::centredLeft);
    }
    void node (juce::Graphics& g, float x, float y)
    {
        g.setColour (panel());
        g.fillEllipse (x - 2.6f, y - 2.6f, 5.2f, 5.2f);
        g.setColour (gold());
        g.drawEllipse (x - 2.6f, y - 2.6f, 5.2f, 5.2f, 0.9f);
    }
    void arrow (juce::Graphics& g, float x, float y, char towards)
    {
        juce::Path p;
        const float s = 3.0f, l = 4.5f;
        if (towards == 'd')      { p.startNewSubPath (x - s, y - l); p.lineTo (x, y); p.lineTo (x + s, y - l); }
        else if (towards == 'u') { p.startNewSubPath (x - s, y + l); p.lineTo (x, y); p.lineTo (x + s, y + l); }
        else                     { p.startNewSubPath (x - l, y - s); p.lineTo (x, y); p.lineTo (x - l, y + s); }
        g.setColour (gold());
        g.strokePath (p, juce::PathStrokeType (0.9f));
    }
    // A flow line from one section to the next: where it comes from, where it goes.
    void flow (juce::Graphics& g, float x1, float y1, float x2, float y2, char towards)
    {
        g.setColour (gold());
        g.drawLine (x1, y1, x2, y2, 0.9f);
        node (g, x1, y1);
        arrow (g, x2, y2, towards);
    }
    void screen (juce::Graphics& g, juce::Rectangle<float> r)
    {
        g.setColour (juce::Colour (0xFF0F0F11));
        g.fillRoundedRectangle (r, 4.0f);
        g.setColour (gold().withAlpha (0.45f));
        g.drawRoundedRectangle (r.reduced (0.4f), 4.0f, 0.8f);
    }
    void strokeWave (juce::Graphics& g, const std::vector<float>& v, juce::Rectangle<float> box, float scale)
    {
        juce::Path p;
        for (size_t i = 0; i < v.size(); ++i)
        {
            const juce::Point<float> at (box.getX() + 4.0f + (box.getWidth() - 8.0f) * (float) i / (float) (v.size() - 1),
                                         box.getCentreY() - juce::jlimit (-1.0f, 1.0f, v[i] * scale) * (box.getHeight() * 0.5f - 3.0f));
            if (i == 0) p.startNewSubPath (at); else p.lineTo (at);
        }
        g.setColour (text().withAlpha (0.85f));
        g.strokePath (p, juce::PathStrokeType (1.1f));
    }
}

// ================================================================================================ panel

KayakPanel::KayakPanel (KayakAudioProcessor& p) : proc (p)
{
    setLookAndFeel (&lnf);
    using namespace KyParams;
    const auto centre = J (J::centred), left = J (J::centredLeft);

    backdrop.setBounds (0, 0, panelW, panelH);
    backdrop.setInterceptsMouseClicks (false, false);
    backdrop.setBufferedToImage (true);
    addAndMakeVisible (backdrop);

    // ---------------------------------------------------------------- header
    for (int i = 0; i < KayakAudioProcessor::kNumZooms; ++i)
        zoomMenu.addItem ("ZOOM " + juce::String (juce::roundToInt (KayakAudioProcessor::kZooms[i] * 100.0f)) + "%", i + 1);
    zoomMenu.setSelectedId (proc.getZoom() + 1, juce::dontSendNotification);
    zoomMenu.setBounds (790, 15, 96, 22);
    zoomMenu.setName ("Zoom");
    zoomMenu.onChange = [this]
    {
        const int z = zoomMenu.getSelectedId() - 1;
        if (z >= 0 && onZoomChosen) onZoomChosen (z);
    };
    addAndMakeVisible (zoomMenu);
    presetMenu.setName ("Preset");
    for (int i = 0; i < proc.getNumPrograms(); ++i) presetMenu.addItem (proc.getProgramName (i), i + 1);
    presetMenu.setSelectedId (proc.getCurrentProgram() + 1, juce::dontSendNotification);
    presetMenu.setBounds (30, 64, 590, 21);
    presetMenu.onChosen = [this] (int index) { proc.setCurrentProgram (index); updateMenus(); };
    addAndMakeVisible (presetMenu);
    qualityMenu = &menu (quality, "Quality", { 720, 64, 150, 21 });
    qualityMenu->changeItemText (3, "8x heavy");

    auto P = [this] { return proc.readParams(); };

    // ---------------------------------------------------------------- UFG
    knob (ufgTime, 52, kAY + 44, true, "TIME", [P]
          {
              const auto q = P();
              const bool onRoot = q.rootSend == kayak::SendUfg || q.rootSend == kayak::SendBoth;
              return onRoot ? semitoneText (12.0f * q.time) : timeText (q.time);
          }, 60.0f);
    knob (ufgWalk, 112, kAY + 38, false, "WALK", [P] { return amountText (P().walk); });
    knob (ufgSkew, 166, kAY + 38, false, "SKEW", [P] { return percentText (P().skew); });
    knob (ufgSkewMod, 224, kAY + 38, false, "SKEW MOD", [P] { return amountText (P().skewMod); });
    knob (ufgShape, 284, kAY + 38, false, "SHAPE", [P] { return formText (P().ufgShape); });
    segs (ufgMode, { "LOOP", "ONE-SHOT" }, { 30, kAY + 112, 142, 19 }, Kind::Pill);
    menu (ufgType, "Trigger type", { 184, kAY + 112, 146, 19 });
    segs (ufgKeys, { "KEYS TRIGGER" }, { 30, kAY + 137, KySegments::optionWidth ("KEYS TRIGGER"), 15 }, Kind::Option);
    caption (ufgType, "TRIGGER TYPE", 250, kAY + 146, centre, 9.0f, 1.0f, soft());
    button (ufgTrigger, 394, kAY + 116, "TRIGGER");

    // ---------------------------------------------------------------- delta-sigma
    knob (dsLength, 500, kAY + 94, false, "LENGTH", [P]
          {
              const int n = kayak::kLengths[juce::jlimit (0, kayak::kNumLengths - 1, P().length)];
              return juce::String (n) + (n == 1 ? " step" : " steps");
          });
    knob (dsSmooth, 566, kAY + 94, false, "SMOOTH", [P] { return percentText (P().smooth); });
    knob (dsChance, 632, kAY + 94, false, "CHANCE", [P] { return percentText (P().chance); });
    button (dsNewStep, 708, kAY + 96, "NEW STEP");
    button (dsNewAll, 782, kAY + 96, "NEW ALL");
    button (dsUndo, 846, kAY + 96, "UNDO");

    // ---------------------------------------------------------------- Root
    knob (root, 52, kBY + 44, true, "ROOT", [P]
          {
              const auto q = P();
              return semitoneText (q.rootSteps == kayak::StepsSemitones ? std::round (q.root)
                                   : (q.rootSteps == kayak::StepsOctaves ? 12.0f * std::round (q.root / 12.0f) : q.root));
          });
    knob (rootFine, 112, kBY + 38, false, "FINE", [P] { return fineText (P().rootFine); });
    segs (rootSteps, { "FREE", "SEMITONES", "OCTAVES" }, { 206, kBY + 20, 228, 19 }, Kind::Pill);
    segs (scaleSystem, { "OFF", "12-TET", "JUST" }, { 206, kBY + 48, 228, 19 }, Kind::Pill);
    scaleMenu = &menu (scale, "Scale", { 206, kBY + 76, 228, 19 });
    keep (rootSend, std::make_unique<KySend> (param (rootSend)), { 214, kBY + 104, 100, 16 });
    caption (rootSteps, "STEPS", 160, kBY + 33.5f, left, 9.0f, 1.0f, soft());
    caption (scaleSystem, "SCALE", 160, kBY + 61.5f, left, 9.0f, 1.0f, soft());
    caption (rootSend, "SEND TO", 160, kBY + 115.0f, left, 9.0f, 1.0f, soft());

    // ---------------------------------------------------------------- Mod
    knob (modHarmonic, 502, kBY + 44, true, "HARMONIC", [P] { return harmonicText (P().harmonic); });
    knob (modOrder, 568, kBY + 38, false, "ORDER", [P] { return orderText (P().order); }, 56.0f);
    knob (modDetune, 626, kBY + 38, false, "DETUNE", [P] { return detuneText (P().detune); });
    segs (modFollows, { "ROOT", "OSC", "UFG" }, { 722, kBY + 20, 150, 19 }, Kind::Pill);
    knob (modAmt, 690, kBY + 72, false, "AMOUNT", [P] { return amountText (P().modAmt); });
    segs (modSrc, { "UFG", "D-S" }, { 752, kBY + 62, 120, 19 }, Kind::Pill);
    caption (modFollows, "FOLLOWS", 664, kBY + 33.5f, left, 9.0f, 1.0f, soft());
    caption (modSrc, "FROM", 716, kBY + 75.5f, left, 9.0f, 1.0f, soft());

    // ---------------------------------------------------------------- pitch and pulsar
    knob (freq, 60, kCY + 44, true, "FREQ", [P] { return semitoneText (P().freq); });
    knob (stretch, 134, kCY + 38, false, "STRETCH", [P] { return stretchText (P().stretch); });
    knob (pitchAmt, 60, kCY + 116, false, "AMOUNT", [P] { return amountText (P().pitchAmt); });
    segs (pitchSrc, { "UFG", "D-S" }, { 98, kCY + 104, 116, 19 }, Kind::Pill);
    caption (pitchAmt, "PITCH MOD", 156, kCY + 95, centre, 9.0f, 1.0f, soft());
    segs (qTrig, { "Q-TRIG" }, { 100, kCY + 129, KySegments::optionWidth ("Q-TRIG"), 16 }, Kind::Option);
    knob (damped, 60, kCY + 202, true, "DAMPED / PULSAR", [P] { return percentText (P().damped); }, 48.0f, true);

    // ---------------------------------------------------------------- Morph
    {
        auto r = std::make_unique<KyMorphRing> (param (morph));
        ring = r.get();
        keep (morph, std::move (r), { 248, kCY + 7, (float) KyMorphRing::kW, (float) KyMorphRing::kH });
    }
    knob (morphAmt, 284, kCY + 199, false, "AMOUNT", [P] { return amountText (P().morphAmt); });
    segs (morphSrc, { "UFG", "D-S" }, { 324, kCY + 199, 130, 19 }, Kind::Pill);
    caption (morphAmt, "MORPH MOD", 389, kCY + 190, centre, 9.0f, 1.0f, soft());

    // ---------------------------------------------------------------- shaping
    knob (shift, 524, kCY + 44, true, "SHIFT", [P] { return percentText (P().shift); });
    knob (depth, 607, kCY + 44, true, "DEPTH", [P] { return percentText (P().depth); });
    knob (shape, 690, kCY + 44, true, "SHAPE", [P] { return percentText (P().shape); });
    knob (shiftAmt, 524, kCY + 132, false, "AMOUNT", [P] { return amountText (P().shiftAmt); });
    knob (depthAmt, 607, kCY + 132, false, "AMOUNT", [P] { return amountText (P().depthAmt); });
    knob (shapeAmt, 690, kCY + 132, false, "AMOUNT", [P] { return amountText (P().shapeAmt); });
    segs (shiftSrc, { "UFG", "D-S" }, { 486, kCY + 180, 76, 19 }, Kind::Pill);
    segs (depthSrc, { "UFG", "D-S" }, { 569, kCY + 180, 76, 19 }, Kind::Pill);
    segs (shapeSrc, { "UFG", "D-S" }, { 652, kCY + 180, 76, 19 }, Kind::Pill);
    segs (asymSide, { "BELOW", "ABOVE" }, { 580, kCY + 213, 140, 19 }, Kind::Pill);
    caption (asymSide, "ASYM SIDE", 500, kCY + 226.5f, left, 9.0f, 1.0f, soft());

    // ---------------------------------------------------------------- play, output
    segs (drone, { "KEYS", "DRONE" }, { 30, kDY + 16, 72, 44 }, Kind::List, 22.0f);
    if (auto* s = dynamic_cast<KySegments*> (findControl (drone))) s->setUpsideDown();        // DRONE on top, as in the draft
    knob (glide, 152, kDY + 32, false, "GLIDE", [P] { return glideText (P().glide); });
    knob (attack, 234, kDY + 32, false, "ATTACK", [P] { return attackText (P().attack); });
    knob (release, 316, kDY + 32, false, "RELEASE", [P] { return releaseText (P().release); });
    knob (velocity, 398, kDY + 32, false, "VELOCITY", [P] { return percentText (P().velocity); });
    knob (levelOsc, 518, kDY + 32, false, "OSC", [P] { return percentText (P().oscLevel); });
    knob (levelMod, 586, kDY + 32, false, "MOD", [P] { return percentText (P().modLevel); });
    knob (levelUfg, 654, kDY + 32, false, "UFG", [P] { return percentText (P().ufgLevel); });
    knob (volume, 722, kDY + 32, false, "VOLUME", [P] { return volumeText (P().volume); });

    // ---------------------------------------------------------------- the screens
    traces[TraceSine].assign (217, 0.0f);
    traces[TraceCosine].assign (217, 0.0f);
    traces[TraceMod].assign (225, 0.0f);
    auto scope = [this] (const char* id, juce::Rectangle<float> box, std::function<void (juce::Graphics&)> draw)
    {
        lives.push_back ({ id, box.reduced (1.0f), [] { return juce::String(); },
                           [draw] (juce::Graphics& g, const juce::String&) { draw (g); }, {} });
    };
    scope ("scope:sine", kSineBox, [this] (juce::Graphics& g) { strokeWave (g, traces[TraceSine], kSineBox, 0.62f); });
    scope ("scope:cosine", kCosineBox, [this] (juce::Graphics& g) { strokeWave (g, traces[TraceCosine], kCosineBox, 0.62f); });
    scope ("scope:mod", kModBox, [this] (juce::Graphics& g) { strokeWave (g, traces[TraceMod], kModBox, 0.88f); });
    scope ("scope:figure", kFigureBox, [this] (juce::Graphics& g)
    {
        juce::Path path;
        const float half = kFigureBox.getWidth() * 0.5f - 5.0f;
        bool first = true;
        for (const auto& at : xy)
        {
            const juce::Point<float> q (kFigureBox.getCentreX() + half * juce::jlimit (-1.0f, 1.0f, 0.62f * at.x),
                                        kFigureBox.getCentreY() - half * juce::jlimit (-1.0f, 1.0f, 0.62f * at.y));
            if (first) path.startNewSubPath (q); else path.lineTo (q);
            first = false;
        }
        g.setColour (text().withAlpha (0.8f));
        g.strokePath (path, juce::PathStrokeType (0.9f));
    });
    // the UFG's shape: two cycles, or one when it runs once, with a blue dot where it is now
    lives.push_back ({ "ufgShapeView", kUfgBox.reduced (1.0f),
                       [this, P]
                       {
                           const auto q = P();
                           const float ph = proc.getEngine().ufgPhase();
                           return juce::String (q.skew, 3) + " " + juce::String (q.ufgShape, 3) + " " + juce::String (q.ufgMode) + " "
                                + juce::String (proc.getEngine().ufgHz() > 12.0f ? -2 : juce::roundToInt (ph * 200.0f));
                       },
                       [] (juce::Graphics& g, const juce::String& s)
                       {
                           const auto words = juce::StringArray::fromTokens (s, " ", "");
                           const float skew = juce::jlimit (0.01f, 0.99f, words[0].getFloatValue()), form = words[1].getFloatValue();
                           const int cycles = words[2].getIntValue() == 0 ? 2 : 1, dotAt = words[3].getIntValue();
                           const float w = kUfgBox.getWidth() - 12.0f;
                           auto yOf = [&] (float t)
                           {
                               const float x = t < skew ? t / skew : (1.0f - t) / (1.0f - skew);
                               return kUfgBox.getBottom() - 8.0f - kayak::ufgForm (x, form) * (kUfgBox.getHeight() - 16.0f);
                           };
                           juce::Path path;
                           for (int c = 0; c < cycles; ++c)
                               for (int i = 0; i <= 80; ++i)
                               {
                                   const float t = (float) i / 80.0f, x = kUfgBox.getX() + 6.0f + w * ((float) c + t) / (float) cycles;
                                   if (c == 0 && i == 0) path.startNewSubPath (x, yOf (t)); else path.lineTo (x, yOf (t));
                               }
                           g.setColour (text().withAlpha (0.85f));
                           g.strokePath (path, juce::PathStrokeType (1.1f));
                           if (dotAt >= 0)
                           {
                               const float t = (float) dotAt / 200.0f;
                               g.setColour (lamp());
                               g.fillEllipse (kUfgBox.getX() + 6.0f + w * t / (float) cycles - 2.4f, yOf (t) - 2.4f, 4.8f, 4.8f);
                           }
                       }, {} });
    // the pattern: all 32 steps, the part that loops framed, the step that sounds in blue (with the value Chance gave it)
    lives.push_back ({ "steps", kStepBox.reduced (1.0f),
                       [this]
                       {
                           const auto v = proc.getEngine().patternView();
                           juce::String s;
                           s << v.start << " " << v.count << " " << v.now;
                           for (int i = 0; i < kayak::Pattern::kSteps; ++i) s << " " << juce::roundToInt (200.0f * (i == v.now ? v.value : v.step[i]));
                           return s;
                       },
                       [] (juce::Graphics& g, const juce::String& s)
                       {
                           const auto words = juce::StringArray::fromTokens (s, " ", "");
                           if (words.size() != 3 + kayak::Pattern::kSteps) return;
                           const int start = words[0].getIntValue(), count = words[1].getIntValue(), now = words[2].getIntValue();
                           const float x0 = kStepBox.getX() + 4.0f, pitch = 12.25f, top = kStepBox.getY() + 2.0f, bottom = kStepBox.getBottom() - 2.0f;
                           const float from = x0 + pitch * (float) start, to = from + pitch * (float) count;
                           g.setColour (lamp().withAlpha (0.10f));
                           g.fillRect (from, top, to - from, bottom - top);
                           for (int i = 0; i < kayak::Pattern::kSteps; ++i)
                           {
                               const float h = 4.0f + 38.0f * (float) words[3 + i].getIntValue() / 200.0f;
                               const bool inside = i >= start && i < start + count;
                               g.setColour (i == now ? lamp() : text().withAlpha (inside ? 0.8f : 0.25f));
                               g.fillRect (x0 + 2.5f + pitch * (float) i, bottom - 2.0f - h, 7.0f, h);
                           }
                           g.setColour (gold());
                           g.fillRect (from - 0.45f, top, 0.9f, bottom - top);
                           g.fillRect (to - 0.45f, top, 0.9f, bottom - top);
                       }, {} });
    // the output level lamps
    lives.push_back ({ "output", { 780.0f, kDY + 24.0f, 90.0f, 16.0f },
                       [this]
                       {
                           const float db = juce::Decibels::gainToDecibels (outLevel, -100.0f);
                           int n = 0;
                           for (float t : { -36.0f, -24.0f, -12.0f, -6.0f, -1.2f }) if (db > t) ++n;
                           return juce::String (n);
                       },
                       [] (juce::Graphics& g, const juce::String& s)
                       {
                           for (int i = 0; i < 5; ++i) drawLamp (g, 788.0f + 18.0f * (float) i, kDY + 32.0f, i < s.getIntValue(), 2.9f);
                       }, {} });

    updateMenus();
    updateDimming();
    proc.setScopeActive (true);          // the engine records the scopes while the panel is open
    timerCallback();
    startTimerHz (30);
}

KayakPanel::~KayakPanel()
{
    proc.setScopeActive (false);
    stopTimer();
    setLookAndFeel (nullptr);
}

// ------------------------------------------------------------------------------------------------ building blocks

juce::RangedAudioParameter& KayakPanel::param (const char* id)
{
    auto* p = dynamic_cast<juce::RangedAudioParameter*> (proc.getValueTreeState().getParameter (id));
    jassert (p != nullptr);
    return *p;
}

void KayakPanel::keep (const juce::String& name, std::unique_ptr<juce::Component> c, juce::Rectangle<float> r)
{
    c->setBounds (r.toNearestInt());
    c->setName (name);
    addAndMakeVisible (*c);
    byId.push_back ({ name, c.get() });
    owned.push_back (std::move (c));
}

void KayakPanel::knob (const char* id, float cx, float cy, bool big, const char* name, std::function<juce::String()> textNow,
                       float valueWidth, bool aside)
{
    const float ring_ = big ? 22.0f : 14.5f, half = ring_ + 2.0f;
    keep (id, std::make_unique<KyKnob> (proc.getValueTreeState(), id), { cx - half, cy - half, 2.0f * half, 2.0f * half });
    if (aside)
    {
        caption (id, name, cx + 34.0f, cy - 3.0f, J (J::centredLeft), 9.5f, 1.0f, text());
        value (id, cx + 34.0f, cy + 9.0f, valueWidth, J (J::centredLeft), std::move (textNow));
        return;
    }
    const float y = cy + ring_ + (big ? 13.0f : 12.0f);
    caption (id, name, cx, y, J (J::centred), 9.5f, 1.0f, text());
    value (id, cx, y + 11.5f, valueWidth, J (J::centred), std::move (textNow));
}

void KayakPanel::segs (const char* id, juce::StringArray labels, juce::Rectangle<float> r, Kind kind, float rowH)
{
    keep (id, std::make_unique<KySegments> (param (id), std::move (labels), kind, rowH), r);
}

void KayakPanel::button (const char* id, float cx, float cy, const char* name)
{
    keep (id, std::make_unique<KyButton> (param (id)), { cx - 12.0f, cy - 12.0f, 24.0f, 24.0f });
    caption (id, name, cx, cy + 22.0f, J (J::centred), 9.5f, 1.0f, text());
}

KyMenu& KayakPanel::menu (const char* id, const juce::String& name, juce::Rectangle<float> r)
{
    auto m = std::make_unique<KyMenu> (proc.getValueTreeState(), id, name);
    auto& ref = *m;
    keep (id, std::move (m), r);
    ref.setName (name);
    return ref;
}

// A control's name with its baseline at y, dimmed with its control.
void KayakPanel::caption (const char* id, const char* words, float x, float y, J just, float size, float spacing, juce::Colour colour)
{
    const juce::String owner (id), s_ (words);
    const float w = std::ceil (textWidth (s_, size, false, spacing)) + 4.0f;
    const float left = just == J (J::centred) ? x - w * 0.5f : x - 2.0f;
    lives.push_back ({ owner + "/name", { left, y - size, w, size + 3.0f },
                       [this, owner] { return juce::String (isDimmed (owner) ? "d" : "l"); },
                       [x, y, s_, just, size, spacing, colour] (juce::Graphics& g, const juce::String& s)
                       {
                           textIn (g, s_, font (size, false, spacing), x, y, colour.withMultipliedAlpha (s == "d" ? dimAlpha : 1.0f), just);
                       }, {} });
}

// A value text with its baseline at y, dimmed with its control.
void KayakPanel::value (const char* id, float x, float y, float width, J just, std::function<juce::String()> textNow)
{
    const juce::String name (id);
    const float left = just == J (J::centred) ? x - width * 0.5f : x;
    lives.push_back ({ name, { left - 1.0f, y - 9.0f, width + 2.0f, 12.0f },
                       [this, name, textNow] { return textNow() + (isDimmed (name) ? "\n" : ""); },
                       [x, y, just] (juce::Graphics& g, const juce::String& s)
                       {
                           const bool dim = s.endsWithChar ('\n');
                           textIn (g, dim ? s.dropLastCharacters (1) : s, font (9.5f, false, 0.3f), x, y,
                                   muted().withMultipliedAlpha (dim ? dimAlpha : 1.0f), just);
                       }, {} });
}

void KayakPanel::attachPopups (juce::Component* parent)
{
    for (auto& c : owned)
        if (auto* k = dynamic_cast<juce::Slider*> (c.get()))
            k->setPopupDisplayEnabled (true, true, parent);
}

juce::Component* KayakPanel::findControl (const juce::String& id) const
{
    for (const auto& [name, c] : byId)
        if (name == id) return c;
    return nullptr;
}

juce::String KayakPanel::shownText (const juce::String& id) const
{
    for (const auto& l : lives)
        if (l.id == id) return l.shown;
    return {};
}

bool KayakPanel::isDimmed (const juce::String& id) const
{
    auto* c = findControl (id);
    return c != nullptr && dimOf (*c) < 1.0f;
}

// ------------------------------------------------------------------------------------------------ what changes

// A control that does nothing at the moment is dimmed (it still moves, so it can be set up in advance).
void KayakPanel::updateDimming()
{
    using namespace KyParams;
    const auto P = proc.readParams();
    auto dim = [this] (const char* id, bool off) { if (auto* c = findControl (id)) setDim (*c, off); };
    const auto uses = kayak::usesAt (P.morph, P.morphAmt != 0.0f);
    dim (asymSide, ! uses.side);
    const bool harmonics = uses.harmonics && (P.shift > 0.0f || P.shiftAmt != 0.0f), folds = uses.fold && (P.shape > 0.0f || P.shapeAmt != 0.0f);
    dim (stretch, ! harmonics && ! folds);                                                             // nothing to space out
    dim (qTrig, P.scaleSystem == 0 || P.rootSend == kayak::SendUfg || P.rootSend == kayak::SendNone);  // no scale notes to cross
    // the Mod is not used from FBPM over FMNT to FBPM2, unless its level is up or a pattern, which is made from it, moves something
    // (Detune also turns the folder, so it stays lit)
    auto fromPattern = [] (float amount, int source) { return amount != 0.0f && source == kayak::SrcDeltaSigma; };
    const bool pattern = P.skewMod != 0.0f || fromPattern (P.morphAmt, P.morphSrc) || fromPattern (P.pitchAmt, P.pitchSrc)
                      || fromPattern (P.shiftAmt, P.shiftSrc) || fromPattern (P.depthAmt, P.depthSrc) || fromPattern (P.shapeAmt, P.shapeSrc);
    const bool noMod = ! uses.mod && P.modLevel <= 0.0f && ! pattern;
    for (const char* id : { modHarmonic, modOrder, modFollows, modAmt, modSrc }) dim (id, noMod);
    dim (scale, P.scaleSystem == 0);
}

void KayakPanel::updateMenus()
{
    if (presetMenu.getSelectedId() != proc.getCurrentProgram() + 1)          // (chosen in Logic, or a project was opened)
        presetMenu.setSelectedId (proc.getCurrentProgram() + 1, juce::dontSendNotification);
    const auto P = proc.readParams();
    const int system = P.scaleSystem == kayak::scales::Just ? kayak::scales::Just : kayak::scales::Tet;
    if (system != namedSystem)
    {
        namedSystem = system;
        for (int i = 0; i < kayak::scales::kNumScales; ++i)
            scaleMenu->changeItemText (i + 1, juce::String (i + 1).paddedLeft ('0', 2) + "  " + kayak::scales::get (system, i).name);
    }
    // (the control's own link puts in the plain name)
    const std::pair<KyMenu*, int> named[] = { { qualityMenu, P.quality }, { scaleMenu, P.scale } };
    for (const auto& [m, index] : named)
    {
        const auto t = m->getItemText (index);
        if (m->getText() != t) m->setText (t, juce::dontSendNotification);
    }
}

// Two cycles of each wave, held still: of all the places where the sine (or the Mod) crosses its middle going up, the
// one whose picture looks most like the last one is taken.
void KayakPanel::updateScopes()
{
    constexpr int N = 4000;
    float s[N], c[N], m[N];
    auto& e = proc.getEngine();
    const int end = e.scopePosition();
    e.scopeCopy (kayak::Engine::ScopeSine, s, N, end);
    e.scopeCopy (kayak::Engine::ScopeCosine, c, N, end);
    e.scopeCopy (kayak::Engine::ScopeMod, m, N, end);
    const double rate = proc.getSampleRate() > 0.0 ? proc.getSampleRate() : 48000.0;

    auto sample = [] (const float* v, double at)
    {
        const int k = juce::jlimit (0, N - 2, (int) at);
        return v[k] + (v[k + 1] - v[k]) * (float) juce::jlimit (0.0, 1.0, at - (double) k);
    };
    auto find = [&] (const float* v, double window, const std::vector<float>& last)
    {
        double start = (double) (N - 2) - window, best = 1.0e30;
        int tried = 0;
        for (int i = N - 2; i > 0 && tried < 24; --i)
        {
            if (! (v[i - 1] < 0.0f && v[i] >= 0.0f)) continue;
            const double at = (double) (i - 1) + (double) (v[i - 1] / (v[i - 1] - v[i]));
            if (at + window > (double) (N - 2)) continue;
            ++tried;
            double error = 0.0;
            for (size_t k = 0; k < last.size(); k += 6)
            {
                const double d = (double) (sample (v, at + window * (double) k / (double) (last.size() - 1)) - last[k]);
                error += d * d;
            }
            if (error < best * 0.98) { best = error; start = at; }
        }
        return start;
    };
    auto fill = [&] (std::vector<float>& line, const float* v, double start, double window)
    {
        for (size_t i = 0; i < line.size(); ++i) line[i] = sample (v, start + window * (double) i / (double) (line.size() - 1));
    };
    const double window = juce::jlimit (16.0, (double) (N - 8), 2.0 * rate / juce::jmax (0.01, (double) e.oscHz()));
    const double start = find (s, window, traces[TraceSine]);
    fill (traces[TraceSine], s, start, window);
    fill (traces[TraceCosine], c, start, window);
    const double modWindow = juce::jlimit (16.0, (double) (N - 8), 3.0 * rate / juce::jmax (0.01, (double) e.modHz()));
    fill (traces[TraceMod], m, find (m, modWindow, traces[TraceMod]), modWindow);

    // the figure: the last three cycles, sine against cosine
    const double length = juce::jlimit (64.0, (double) (N - 2), 1.5 * window);
    const int points = juce::jlimit (120, 480, (int) length);
    xy.resize ((size_t) points);
    for (int i = 0; i < points; ++i)
    {
        const double at = (double) (N - 2) - length + length * (double) i / (double) (points - 1);
        xy[(size_t) i] = { sample (c, at), sample (s, at) };
    }
}

juce::Array<juce::Rectangle<int>> KayakPanel::liveAreas() const
{
    juce::Array<juce::Rectangle<int>> a;
    for (const auto& l : lives) a.add (l.area.getSmallestIntegerContainer());
    return a;
}

void KayakPanel::timerCallback()
{
    updateMenus();
    updateDimming();
    outLevel = std::max (proc.getEngine().takeOutputPeak(), outLevel * 0.82f);
    {
        // the ring's lamps show where the sound is, with its modulation while something plays
        const auto P = proc.readParams();
        ring->setPlaying (P.morphAmt != 0.0f && proc.getEngine().isRunning() ? proc.getEngine().morphNow() : kayak::onRing (P.morph));
    }
    updateScopes();
    tickAreas.clearQuick();
    for (auto& l : lives)
    {
        const auto now = l.state();
        if (l.id.startsWith ("scope") || now != l.shown)
        {
            l.shown = now;
            tickAreas.add (l.area.getSmallestIntegerContainer());
            repaint (tickAreas.getLast());
        }
    }
}

void KayakPanel::paintOverChildren (juce::Graphics& g)
{
    for (const auto& l : lives)
        if (g.clipRegionIntersects (l.area.getSmallestIntegerContainer()))
            l.draw (g, l.shown);
}

// ------------------------------------------------------------------------------------------------ fixed artwork

std::vector<juce::Rectangle<float>> KayakPanel::textBoxes()
{
    std::vector<juce::Rectangle<float>> boxes;
    textLog() = &boxes;
    juce::Image img (juce::Image::ARGB, panelW, panelH, true);
    juce::Graphics g (img);
    paintArt (g);
    for (const auto& l : lives) l.draw (g, l.shown);
    textLog() = nullptr;
    return boxes;
}

void KayakPanel::paintArt (juce::Graphics& g)
{
    g.setColour (panel());
    g.fillRoundedRectangle (0.0f, 0.0f, (float) panelW, (float) panelH, 14.0f);

    textIn (g, "KAYAK UMMULATOR", titleFont(), 450.0f, titleBaseline, goldText(), J::centred);
    g.setColour (gold());
    g.fillRect (170.0f, 25.6f, ornamentLeftEnd - 170.0f, 0.8f);
    g.fillRect (ornamentRightStart, 25.6f, 730.0f - ornamentRightStart, 0.8f);
    for (float x : { ornamentLeftEnd, ornamentRightStart })
    {
        juce::Path diamond;
        diamond.addQuadrilateral (x, 22.5f, x + 3.5f, 26.0f, x, 29.5f, x - 3.5f, 26.0f);
        g.fillPath (diamond);
    }
    textIn (g, "PARTICLEDOTS", font (10.0f, false, 2.4f), 22.0f, 30.0f, muted(), J::centredLeft);

    frame (g, kL, 56.0f, 872.0f, 36.0f, juce::String::fromUTF8 ("PRESET \xc2\xb7 QUALITY"));
    textIn (g, "QUALITY", font (10.0f, false, 1.5f), 706.0f, 78.0f, goldText(), J::centredRight);

    frame (g, kL, kAY, 436.0f, kAH, "UFG");
    frame (g, kR, kAY, 428.0f, kAH, "DELTA-SIGMA");
    textIn (g, "CLOCK: UFG", font (9.0f, false, 1.0f), 742.0f, kAY + 146.0f, muted(), J::centred);
    textIn (g, "DATA: MOD", font (9.0f, false, 1.0f), 818.0f, kAY + 146.0f, muted(), J::centred);
    frame (g, kL, kBY, 436.0f, kBH, "ROOT");
    frame (g, kR, kBY, 428.0f, kBH, "MOD");
    frame (g, kL, kCY, 214.0f, kCH, juce::String::fromUTF8 ("PITCH \xc2\xb7 PULSAR"));
    g.setColour (gold().withAlpha (0.4f));
    g.fillRect (30.0f, kCY + 166.6f, 182.0f, 0.8f);
    frame (g, 236.0f, kCY, 236.0f, kCH, "MORPH");
    frame (g, 480.0f, kCY, 254.0f, kCH, "SHAPING");
    for (float x : { 524.0f, 607.0f, 690.0f })
    {
        g.setColour (gold().withAlpha (0.7f));
        g.drawLine (x, kCY + 96.0f, x, kCY + 113.0f, 0.9f);
        arrow (g, x, kCY + 95.0f, 'u');
    }
    frame (g, 742.0f, kCY, 144.0f, kCH, "SINE / COSINE");
    frame (g, kL, kDY, 458.0f, kDH, "PLAY");
    frame (g, 480.0f, kDY, 406.0f, kDH, "OUTPUT");
    textIn (g, "LEVEL", font (9.0f, false, 1.0f), 824.0f, kDY + 54.0f, soft(), J::centred);
    for (const auto& b : { kUfgBox, kStepBox, kModBox, kFigureBox, kSineBox, kCosineBox }) screen (g, b);

    flow (g, 100, kBY, 100, kAY + kAH, 'u');                 // Root sets the UFG's pitch,
    flow (g, 450, kBY + 90, kR, kBY + 90, 'r');              // the Mod's,
    flow (g, 196, kBY + kBH, 196, kCY, 'd');                 // and the oscillator's
    flow (g, 450, kAY + 130, kR, kAY + 130, 'r');            // the UFG clocks the patterns, the Mod feeds them
    flow (g, 860, kBY, 860, kAY + kAH, 'u');
    flow (g, 607, kBY + kBH, 607, kCY, 'd');                 // the Mod shapes the oscillator
    flow (g, 228, kCY + 150, 236, kCY + 150, 'r');
    flow (g, 472, kCY + 150, 480, kCY + 150, 'r');
    flow (g, 734, kCY + 150, 742, kCY + 150, 'r');
    flow (g, 814, kCY + kCH, 814, kDY, 'd');
}

// ================================================================================================ editor

KayakAudioProcessorEditor::KayakAudioProcessorEditor (KayakAudioProcessor& p)
    : juce::AudioProcessorEditor (p), proc (p), panel (p)
{
    addAndMakeVisible (panel);
    panel.setBounds (0, 0, panelW, panelH);
    panel.attachPopups (this);
    panel.onZoomChosen = [this] (int z) { applyZoom (z); };
    setResizable (false, false);
    applyZoom (proc.getZoom());
}

void KayakAudioProcessorEditor::applyZoom (int z)
{
    proc.setZoom (z);
    const float s = KayakAudioProcessor::kZooms[proc.getZoom()];
    setSize (juce::roundToInt ((float) panelW * s), juce::roundToInt ((float) panelH * s));
}

void KayakAudioProcessorEditor::paint (juce::Graphics& g) { g.fillAll (window()); }

void KayakAudioProcessorEditor::resized()
{
    panel.setTransform (juce::AffineTransform::scale ((float) getWidth() / (float) panelW));
}
