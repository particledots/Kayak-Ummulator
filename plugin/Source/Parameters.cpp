#include "Parameters.h"
#include <kayak/Params.h>
#include <kayak/Scales.h>

namespace KyParams
{
namespace
{
    juce::String fixed (float v, int decimals) { return decimals > 0 ? juce::String (v, decimals) : juce::String (juce::roundToInt (v)); }
    juce::String seconds (float s)
    {
        return s < 0.9995f ? fixed (s * 1000.0f, s < 0.00995f ? 1 : 0) + " ms" : juce::String (s, s < 9.995f ? 2 : 1) + " s";
    }
    juce::String sign (float v, float least) { return v > least ? "+" : ""; }
    const juce::String times = juce::String::fromUTF8 ("\xc3\x97 ");
}

juce::String percentText (float v) { return juce::String (juce::roundToInt (v * 100.0f)) + "%"; }
juce::String amountText (float v)  { return sign (v, 0.005f) + percentText (v); }

juce::String semitoneText (float v)
{
    const bool whole = std::fabs (v - std::round (v)) < 0.005f;
    return sign (v, 0.0049f) + (whole ? juce::String (juce::roundToInt (v)) : juce::String (v, 1)) + " st";
}
juce::String fineText (float v) { return v < 0.005f ? juce::String ("0.00") : "+" + juce::String (v, 2); }

juce::String detuneText (float knob)
{
    const float c = kayak::detuneCents (knob);
    if (std::fabs (c) < 0.005f) return "0 ct";
    return sign (c, 0.0f) + fixed (c, std::fabs (c) < 0.995f ? 2 : (std::fabs (c) < 9.95f ? 1 : 0)) + " ct";
}

juce::String harmonicText (float knob)
{
    const float r = kayak::harmonicRatio (knob);
    if (r <= 0.0f) return "0 Hz";
    return times + juce::String (r, r < 0.995f ? 3 : (r < 9.995f ? 2 : 1));
}

juce::String orderText (float knob)
{
    static const char* const names[kayak::kNumOrders] = { "Free", "3.6.9", "2.4.6", "All", "Odd", "1.4.7", "Quant" };
    int first; float second;
    kayak::orderBlend (knob, first, second);
    if (second <= 0.001f) return names[first];
    if (second >= 0.999f) return names[first + 1];
    return juce::String (names[first]) + "/" + names[first + 1];
}

juce::String morphText (float v)
{
    static const char* const names[8] = { "FMNT", "FBPM2", "2OP2", "XPM2", "Asym", "XPM", "2OP", "FBPM" };
    const int i = (int) std::floor (juce::jlimit (0.0f, 8.0f, v));
    const float f = v - (float) i;
    if (f < 0.005f) return names[i % 8];
    if (f > 0.995f) return names[(i + 1) % 8];
    return juce::String (names[i % 8]) + " > " + names[(i + 1) % 8] + " " + percentText (f);
}

juce::String stretchText (float v) { return times + juce::String (kayak::stretchOf (v), 2); }

juce::String formText (float v)
{
    static const char* const names[4] = { "Linear", "Sine", "Raised", "Expo" }, *const brief[4] = { "Lin", "Sin", "Rai", "Exp" };
    const int i = juce::jlimit (0, 2, (int) v);
    const float f = v - (float) i;
    if (f < 0.03f) return names[i];
    if (f > 0.97f) return names[i + 1];
    return juce::String (brief[i]) + "/" + brief[i + 1];
}

juce::String hzText (float hz)
{
    if (hz >= 999.5f) return juce::String (hz / 1000.0f, 2) + " kHz";
    return fixed (hz, hz < 0.1f ? 3 : (hz < 9.995f ? 2 : (hz < 99.95f ? 1 : 0))) + " Hz";
}
juce::String timeText (float octaves)  { return hzText (130.8128f * std::exp2 (octaves)); }
juce::String attackText (float knob)   { return seconds (kayak::attackSeconds (knob)); }
juce::String releaseText (float knob)  { return seconds (kayak::releaseSeconds (knob)); }
juce::String glideText (float knob)    { return knob <= 0.0f ? juce::String ("off") : seconds (kayak::glideSeconds (knob)); }
juce::String volumeText (float db)     { return db <= -59.95f ? juce::String ("-inf dB") : juce::String (db, 1) + " dB"; }

juce::AudioProcessorValueTreeState::ParameterLayout createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout l;
    const kayak::Params d;                    // the engine's defaults are the first-load sound

    auto number = [&l] (const char* id, const char* name, float lo, float hi, float def, juce::String (*text) (float))
    {
        l.add (std::make_unique<juce::AudioParameterFloat> (
            juce::ParameterID { id, 1 }, name, juce::NormalisableRange<float> (lo, hi, 0.0f), def,
            juce::AudioParameterFloatAttributes().withStringFromValueFunction ([text] (float v, int) { return text (v); })));
    };
    auto choice = [&l] (const char* id, const char* name, const juce::StringArray& items, int def)
    {
        l.add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { id, 1 }, name, items, def));
    };
    auto onOff = [&l] (const char* id, const char* name, bool def)
    {
        l.add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { id, 1 }, name, def));
    };
    const juce::StringArray sources { "UFG", "D-S" };

    number (morph, "Morph", 0.0f, 8.0f, d.morph, morphText);
    number (morphAmt, "Morph Amount", -1.0f, 1.0f, d.morphAmt, amountText);
    choice (morphSrc, "Morph Source", sources, d.morphSrc);
    number (freq, "Freq", -48.0f, 48.0f, d.freq, semitoneText);
    number (pitchAmt, "Pitch Amount", -1.0f, 1.0f, d.pitchAmt, amountText);
    choice (pitchSrc, "Pitch Source", sources, d.pitchSrc);
    onOff  (qTrig, "Q-Trig", d.qTrig);
    number (stretch, "Stretch", 1.0f, 6.0f, d.stretch, stretchText);
    number (damped, "Damped / Pulsar", 0.0f, 1.0f, d.damped, percentText);
    number (shift, "Shift", 0.0f, 1.0f, d.shift, percentText);
    number (shiftAmt, "Shift Amount", -1.0f, 1.0f, d.shiftAmt, amountText);
    choice (shiftSrc, "Shift Source", sources, d.shiftSrc);
    number (depth, "Depth", 0.0f, 1.0f, d.depth, percentText);
    number (depthAmt, "Depth Amount", -1.0f, 1.0f, d.depthAmt, amountText);
    choice (depthSrc, "Depth Source", sources, d.depthSrc);
    number (shape, "Shape", 0.0f, 1.0f, d.shape, percentText);
    number (shapeAmt, "Shape Amount", -1.0f, 1.0f, d.shapeAmt, amountText);
    choice (shapeSrc, "Shape Source", sources, d.shapeSrc);
    choice (asymSide, "Asym Side", { "Below", "Above" }, d.asymSide);

    number (modHarmonic, "Mod Harmonic", -1.0f, 1.0f, d.harmonic, harmonicText);
    number (modOrder, "Mod Order", 0.0f, 1.0f, d.order, orderText);
    number (modDetune, "Mod Detune", -1.0f, 1.0f, d.detune, detuneText);
    choice (modFollows, "Mod Follows", { "Root", "OSC", "UFG" }, d.follows);
    number (modAmt, "Mod Amount", -1.0f, 1.0f, d.modAmt, amountText);
    choice (modSrc, "Mod Source", sources, d.modSrc);

    number (ufgTime, "UFG Time", -13.0f, 6.0f, d.time, timeText);
    number (ufgWalk, "UFG Walk", -1.0f, 1.0f, d.walk, amountText);
    number (ufgSkew, "UFG Skew", 0.0f, 1.0f, d.skew, percentText);
    number (ufgSkewMod, "UFG Skew Mod", -1.0f, 1.0f, d.skewMod, amountText);
    number (ufgShape, "UFG Shape", 0.0f, 3.0f, d.ufgShape, formText);
    choice (ufgMode, "UFG Mode", { "Loop", "One-shot" }, d.ufgMode);
    choice (ufgType, "UFG Trigger Type", { "Hard sync", "Reverse", "Sustain + sync", "Sustain + reverse" }, d.ufgType);
    onOff  (ufgKeys, "UFG Keys Trigger", d.keysTrig);
    onOff  (ufgTrigger, "UFG Trigger", d.trigger);

    juce::StringArray lengths;
    for (int n : kayak::kLengths) lengths.add (juce::String (n));
    choice (dsLength, "Length", lengths, d.length);
    number (dsSmooth, "Smooth", 0.0f, 1.0f, d.smooth, percentText);
    number (dsChance, "Chance", 0.0f, 1.0f, d.chance, percentText);
    onOff  (dsNewStep, "New Step", d.newStep);
    onOff  (dsNewAll, "New All", d.newAll);
    onOff  (dsUndo, "Undo", d.undo);

    number (root, "Root", -84.0f, 84.0f, d.root, semitoneText);
    choice (rootSteps, "Root Steps", { "Free", "Semitones", "Octaves" }, d.rootSteps);
    number (rootFine, "Root Fine", 0.0f, 12.0f, d.rootFine, fineText);
    choice (scaleSystem, "Scale System", { "Off", "12-TET", "Just" }, d.scaleSystem);
    juce::StringArray numbers;                // the names depend on the system; the panel shows them
    for (int i = 1; i <= kayak::scales::kNumScales; ++i) numbers.add (juce::String (i).paddedLeft ('0', 2));
    choice (scale, "Scale", numbers, d.scale);
    choice (rootSend, "Root Send", { "OSC", "OSC + UFG", "UFG", "None" }, d.rootSend);

    onOff  (drone, "Drone", d.drone);
    number (glide, "Glide", 0.0f, 1.0f, d.glide, glideText);
    number (attack, "Attack", 0.0f, 1.0f, d.attack, attackText);
    number (release, "Release", 0.0f, 1.0f, d.release, releaseText);
    number (velocity, "Velocity", 0.0f, 1.0f, d.velocity, percentText);

    number (levelOsc, "OSC Level", 0.0f, 1.0f, d.oscLevel, percentText);
    number (levelMod, "Mod Level", 0.0f, 1.0f, d.modLevel, percentText);
    number (levelUfg, "UFG Level", 0.0f, 1.0f, d.ufgLevel, percentText);
    number (volume, "Volume", -60.0f, 6.0f, d.volume, volumeText);
    choice (quality, "Quality", { "2x", "4x", "8x" }, d.quality);
    return l;
}
}
