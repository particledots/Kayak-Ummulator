// The Kayak Ummulator engine: one voice, like the module. Plain C++17, no plugin code.
//
// The plugin wrapper hands it the settings (Params), notes and pitch bend, and asks for stereo audio: the oscillator's
// sine on the left, its cosine on the right. Everything runs at 2x, 4x (first load) or 8x the project's sample rate and
// is brought back down with one steep filter per channel.
//
// Per project sample: the smoothed controls, the pitches (Root, scale, OSC, Mod, UFG), the amp.
// Per oversampled sample, in the manual's order (figs 5.1 and 6.2 to 6.4):
//   1. The UFG, the pattern it clocks (DeltaSigma.h), and what the two add to Morph, Shift, Depth and Shape. The damped
//      sync: each new UFG cycle draws the OSC's phase to its start, slowly or (at full) at once.
//   2. The Morph position: what Shift, Depth and Shape do there. One set of amounts (Route) for all eight positions,
//      blended between neighbours: harmonics, fold, self-feedback through one pole or two, Mod -> OSC and OSC -> Mod
//      phase modulation (each through its own filter), the two raised-cosine windows, the sigmoid.
//   3. The Mod oscillator, then the OSC: phase modulation, blended harmonics (Shift), harmonic fold (Shape), both spaced
//      by Stretch.
//   4. The windows (FMNT, Asym) and the UFG's gating (Damped / Pulsar), the sigmoid (FMNT, 2OP2), the levels, the amp.
// Then: down-filter, DC removal, Volume, and the safety limiter, which has no switch.
//
// Nothing here is random except Walk and Chance, whose sequences start again from the same point every time playback starts, so
// the same settings give the same bounce.

#pragma once
#include "Decimator.h"
#include "DeltaSigma.h"
#include "Maths.h"
#include "ModOsc.h"
#include "Params.h"
#include "Scales.h"
#include "Ufg.h"

#include <atomic>
#include <cstdint>

namespace kayak
{
    class Engine
    {
    public:
        static constexpr int kMaxFactor = 8;
        static constexpr int kScopeSize = 4096;
        enum Scope { ScopeSine, ScopeCosine, ScopeMod, kNumScopes };
        static constexpr float kCeiling = 0.8912509f;                    // -1 dBFS: nothing ever leaves louder

        Engine();
        void prepare (double sampleRate, int maxBlockSize);
        void reset();                                                    // silence, everything at its starting point

        // Audio thread only, in time order.
        void setParams (const Params&);
        void noteOn (int note, float velocity);
        void noteOff (int note);
        void allNotesOff();
        void pitchBend (float semitones) { bendTarget = semitones; }
        void startPlayback();                                            // the transport started: begin from the same point
        // The pattern: what is saved with the project. Edits (New Step, New All, Undo, Length) are heard at once; they
        // last beyond the next start of playback only when keepPattern() is called before the process() that makes them
        // (edits by hand, not by automation: a project must bounce the same every time).
        void loadPattern (const Pattern&);                               // call after setParams()
        void keepPattern (bool steps, bool window) { keepSteps = steps; keepWindow = window; }
        const Pattern& keptPattern() const { return ds.kept(); }
        void process (float* const* out, int numChannels, int numSamples);

        double latencySamples() const { return decim[decimIdx][0].latency(); }
        static int factorFor (int quality) { return quality == 0 ? 2 : (quality == 2 ? 8 : 4); }

        // For the panel (any thread).
        float oscHz() const { return shownOsc.load (std::memory_order_relaxed); }
        float modHz() const { return shownMod.load (std::memory_order_relaxed); }
        float ufgHz() const { return shownUfg.load (std::memory_order_relaxed); }
        float ufgPhase() const { return shownPhase.load (std::memory_order_relaxed); }   // 0..1, or -1 when it rests
        float morphNow() const { return shownMorph.load (std::memory_order_relaxed); }   // with its modulation
        // What loops now, for the pattern's screen: the 32 steps (0..1), the window, the step that sounds and its value.
        struct PatternView { float step[Pattern::kSteps]; int start, count, now; float value; };
        PatternView patternView() const;
        float takeOutputPeak() { return outPeak.exchange (0.0f, std::memory_order_relaxed); }
        void setScopeActive (bool on) { scopeActive.store (on, std::memory_order_relaxed); }
        int scopePosition() const { return scopeWrite.load (std::memory_order_acquire); }
        void scopeCopy (int which, float* dst, int n, int end = -1) const;
        bool isRunning() const { return running.load (std::memory_order_relaxed); }

    private:
        // What the Morph position decides: feedback and phase modulation amounts (radians) and filter heights (octaves
        // above the note, or above the Mod); how far the harmonics and the fold are up; the windows and the sigmoid.
        struct Route
        {
            float fb, fbCut, mpm, mCut, xpm, xCut;                       // FBPM, 2OP, XPM
            float harm, fold;                                            // 0..1, as Shift and Shape
            float fb2, fb2Cut, track;                                    // feedback through two poles (FBPM2, FMNT); how far
                                                                         // their cutoff follows Shift
            float form, asym;                                            // window depth (FMNT); index, below 0 = lower side
            float sig;                                                   // sigmoid, 0..1
            float held;                                                  // XPM2: how firmly the loop is kept from whistling
        };
        static Route node (int position, float shift, float depth, float shape, float signedDepth);
        static Route route (float morph, float shift, float depth, float shape, float signedDepth);

        void movePitch();
        void updateUfgSpeed (float coef);
        void tickIdle();
        float tickUfg (double inc, bool loop, bool held);
        void patternControls();
        double patternDrift() const;
        void patternFilters (float clockHz);
        void showPattern();
        void renderSample (float& left, float& right);
        void snapControls();
        void restartSound();
        void setFactor (int);
        void moveTo (int note);

        Params params;
        float stretchTo = 1.0f;
        double sr = 48000.0;
        float osStep = 1.0f / 192000.0f;
        int factor = 4, decimIdx = 1;
        Decimator decim[3][2];

        // notes and amp
        int stack[128] = {}, stackSize = 0, lastNote = 48;
        bool playedYet = false, gate = false, buttonWas = false;
        double pitch = 48.0;
        float glideLeft = 0.0f;
        float bendTarget = 0.0f;
        float amp = 0.0f, velTarget = 1.0f;
        std::atomic<bool> running { false };

        // smoothed controls
        // (the ...D ones are the Amounts of the delta-sigma patterns)
        Smoother sMorphD, sShiftD, sDepthD, sShapeD, sFmD, sModD, sSkewD, sStretch, sDamp;
        Smoother sMorph, sShift, sDepth, sShape, sMorphA, sShiftA, sDepthA, sShapeA, sBias, sVel, sBend, sRoot, sOsc, sFm,
                 sSide, sHarm, sModA, sTune, sSkew, sForm, sUfg, sOscL, sModL, sUfgL, sVol;
        float cCtl = 0.004f, cPitch = 0.007f, cAmpUp = 0.0f, cSlot = 0.04f, jumpDecay = 0.99f;

        // oscillators
        Ufg ufg;
        ModOsc mod;
        bool modSnap = true;
        double ph = 0.0, psi = 0.0, bias = 0.0;                          // psi: the phase of the spacing between harmonics
        double pullPh = 0.0, pullPsi = 0.0;                              // what the damped sync still has to move
        bool pullSoft = false;
        OnePole fFb, fMod, fCross;
        OnePole fTwoA, fTwoB, fModC;                                     // the two-pole feedback; the Mod's cosine (Asym)
        bool cosineOn = false;
        float lastSine = 0.0f, lastOut = 0.0f, ufgMean = 0.4f;           // what the self-feedback and the Mod hear
        float walkPos = 0.0f, walkNow = 0.0f;
        double walkClock = 0.0;
        uint32_t rng = 1u;
        float modulo = 0.0f;                                             // the UFG value, for the next sample's pitch

        // the patterns
        DeltaSigma ds;
        bool live = false;                                               // something sounds (the Mod runs)
        bool newStepWas = false, newAllWas = false, undoWas = false, quietStart = false, qReady = false;
        bool keepSteps = false, keepWindow = false, stepsEdited = false, windowMoved = false;
        int undoHeld = 0;
        int sinceStart = 1 << 30;                                        // project samples since the UFG last began a cycle
        float dsNow = 0.0f, dsMean = 0.5f, dsFast = 0.0f, dsSmoothG = 1.0f, dsEdgeG = 1.0f, skewNow = 0.5f;
        double drift = 0.0;                                              // see patternDrift()
        double modInc = 0.0, crossNow = 0.0;                             // the Mod's step and phase modulation, for the clock

        float qIn = 1.0e9f, qOut = 0.0f; int qSys = -1, qScale = -1;     // the last scale search

        // output
        double dcX[2] = {}, dcY[2] = {}, dcR = 0.999;
        float limiter = 1.0f, limRelease = 0.0001f;
        float joinL = 0.0f, joinR = 0.0f, joinDecay = 0.99f, rawL = 0.0f, rawR = 0.0f;   // hides the seam of a restart
        bool joinNext = false;
        float qGain = 1.0f, qStep = 0.005f; int qHold = 0;               // fade out / in around a change of Quality

        std::atomic<float> shownOsc { 130.8f }, shownMod { 130.8f }, shownUfg { 2.0f }, shownPhase { 0.0f }, shownMorph { 7.0f },
                           outPeak { 0.0f };
        std::atomic<float> viewStep[Pattern::kSteps] = {};
        std::atomic<int> viewStart { 0 }, viewCount { 8 }, viewNow { 0 };
        std::atomic<float> viewValue { 0.0f };
        std::atomic<bool> scopeActive { false };
        std::atomic<int> scopeWrite { 0 };
        float scope[kNumScopes][kScopeSize] = {};
    };
}
