// Every setting the engine is given: the 56 controls of the plugin, with their first-load values.
#pragma once

namespace kayak
{
    // The Morph ring, clockwise from the top. The control runs 0..8, and 8 is 0 again.
    enum Morph { FMNT, FBPM2, TWOOP2, XPM2, ASYM, XPM, TWOOP, FBPM, kNumMorph };

    enum Source { SrcUfg, SrcDeltaSigma };
    enum Follow { FollowRoot, FollowOsc, FollowUfg };
    enum UfgMode { UfgLoop, UfgOneShot };
    enum UfgType { TrigSync, TrigReverse, TrigSustainSync, TrigSustainReverse };
    enum RootSteps { StepsFree, StepsSemitones, StepsOctaves };
    enum RootSend { SendOsc, SendBoth, SendUfg, SendNone };
    // The settings of Length (manual p. 76).
    constexpr int kNumLengths = 15;
    constexpr int kLengths[kNumLengths] = { 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 12, 16, 20, 24, 32 };
    // The seven positions of Mod Order (manual fig. 7.1), evenly spaced over the knob.
    enum Order { OrdFree, OrdThirds, OrdEven, OrdAll, OrdOdd, OrdEveryThird, OrdQuantised, kNumOrders };

    struct Params
    {
        float morph = 7.0f, morphAmt = 0.0f;  int morphSrc = SrcUfg;
        float freq = 0.0f, pitchAmt = 0.0f;   int pitchSrc = SrcDeltaSigma;
        bool qTrig = false;
        float stretch = 1.0f, damped = 0.0f;
        float shift = 0.0f, shiftAmt = 0.0f;  int shiftSrc = SrcUfg;
        float depth = 0.0f, depthAmt = 0.0f;  int depthSrc = SrcUfg;
        float shape = 0.0f, shapeAmt = 0.0f;  int shapeSrc = SrcUfg;
        int asymSide = 1;                                                   // 0 = below, 1 = above the fundamental

        float harmonic = 0.0f, order = 0.5f, detune = 0.0f;
        int follows = FollowOsc;
        float modAmt = 0.0f;                  int modSrc = SrcUfg;

        float time = -6.0f, walk = 0.0f, skew = 0.5f, skewMod = 0.0f, ufgShape = 1.0f;
        int ufgMode = UfgLoop, ufgType = TrigSync;
        bool keysTrig = true, trigger = false;

        int length = 7;  float smooth = 0.0f, chance = 0.0f;
        bool newStep = false, newAll = false, undo = false;

        float root = 0.0f;  int rootSteps = StepsSemitones;  float rootFine = 0.0f;
        int scaleSystem = 0, scale = 10, rootSend = SendOsc;

        bool drone = false;
        float glide = 0.0f, attack = 0.1505f, release = 0.4936f, velocity = 0.5f;

        float oscLevel = 1.0f, modLevel = 0.0f, ufgLevel = 0.0f;
        float volume = -6.0f;                                               // dB
        int quality = 1;                                                    // 2x, 4x, 8x
    };

    // How the 0..1 time controls map to seconds (the panel writes the same values).
    float attackSeconds (float knob);      // 1 ms .. 10 s
    float releaseSeconds (float knob);     // 5 ms .. 20 s
    float glideSeconds (float knob);       // off, 2 ms .. 5 s
    // Mod Harmonic as a frequency ratio: 0 = the followed pitch, up to the 16th harmonic, down to 0 Hz.
    float harmonicRatio (float knob);
    // Mod Detune in cents (fine near the middle), and the speed of the folder's slow bias turn it also sets.
    float detuneCents (float knob);
    float biasHz (float knob);
    // Stretch, 1..6: the knob settles near whole and half values, where the harmonics line up.
    float stretchOf (float knob);
    // A place on the Morph ring brought back to 0 <= x < 8.
    float onRing (float morph);
    // What the Morph position uses (with 'moving', a modulated Morph, everything): for the panel's dimming.
    struct Uses { bool mod, harmonics, fold, side; };
    Uses usesAt (float morph, bool moving);
    // Which two Order positions are heard, and how much of the second (0..1).
    void orderBlend (float order, int& first, float& second);
}
