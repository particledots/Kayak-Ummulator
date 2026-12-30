// Every control of Kayak Ummulator, as Logic sees it.
//
// IMPORTANT: these ids, their order, ranges and menu lists are fixed from the first build (0.1.0) and must never
// change. Saved projects and automation refer to them. KayakCheck keeps a copy of the list and fails if it differs.
// If something must be added one day, add it at the END with ParameterID version 2.

#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

// X (id, member of kayak::Params): the 56 controls in their fixed order. F = number, C = choice, B = on/off.
#define KAYAK_CONTROLS(F, C, B) \
    F (morph, morph) F (morphAmt, morphAmt) C (morphSrc, morphSrc) \
    F (freq, freq) F (pitchAmt, pitchAmt) C (pitchSrc, pitchSrc) B (qTrig, qTrig) \
    F (stretch, stretch) F (damped, damped) \
    F (shift, shift) F (shiftAmt, shiftAmt) C (shiftSrc, shiftSrc) \
    F (depth, depth) F (depthAmt, depthAmt) C (depthSrc, depthSrc) \
    F (shape, shape) F (shapeAmt, shapeAmt) C (shapeSrc, shapeSrc) C (asymSide, asymSide) \
    F (modHarmonic, harmonic) F (modOrder, order) F (modDetune, detune) C (modFollows, follows) \
    F (modAmt, modAmt) C (modSrc, modSrc) \
    F (ufgTime, time) F (ufgWalk, walk) F (ufgSkew, skew) F (ufgSkewMod, skewMod) F (ufgShape, ufgShape) \
    C (ufgMode, ufgMode) C (ufgType, ufgType) B (ufgKeys, keysTrig) B (ufgTrigger, trigger) \
    C (dsLength, length) F (dsSmooth, smooth) F (dsChance, chance) B (dsNewStep, newStep) B (dsNewAll, newAll) B (dsUndo, undo) \
    F (root, root) C (rootSteps, rootSteps) F (rootFine, rootFine) C (scaleSystem, scaleSystem) C (scale, scale) C (rootSend, rootSend) \
    B (drone, drone) F (glide, glide) F (attack, attack) F (release, release) F (velocity, velocity) \
    F (levelOsc, oscLevel) F (levelMod, modLevel) F (levelUfg, ufgLevel) F (volume, volume) C (quality, quality)

namespace KyParams
{
#define KAYAK_ID(id, member) inline constexpr const char* id = #id;
    KAYAK_CONTROLS (KAYAK_ID, KAYAK_ID, KAYAK_ID)
#undef KAYAK_ID
    inline constexpr int kNumControls = 56;

    juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

    // How values are written, in Logic and on the panel.
    juce::String percentText (float v);
    juce::String amountText (float v);         // -100% .. +100%
    juce::String semitoneText (float v);
    juce::String fineText (float v);
    juce::String detuneText (float knob);
    juce::String harmonicText (float knob);
    juce::String orderText (float knob);
    juce::String morphText (float v);
    juce::String stretchText (float v);
    juce::String formText (float v);           // the UFG's shape
    juce::String hzText (float hz);
    juce::String timeText (float octaves);     // the UFG's speed when it is not on Root
    juce::String attackText (float knob);
    juce::String releaseText (float knob);
    juce::String glideText (float knob);
    juce::String volumeText (float db);
}
