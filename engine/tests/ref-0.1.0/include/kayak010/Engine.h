// The Kayak Ummulator engine: one voice, like the module. Plain C++17, no plugin code.
//
// The plugin wrapper hands it the settings (Params), notes and pitch bend, and asks for stereo audio: the oscillator's
// sine on the left, its cosine on the right. Everything runs at 2x, 4x (first load) or 8x the project's sample rate and
// is brought back down with one steep filter per channel.
//
// Per project sample: the smoothed controls, the pitches (Root, scale, OSC, Mod, UFG), the amp.
// Per oversampled sample, in the manual's order (figs 5.1 and 6.2 to 6.4):
//   1. The UFG, and what it adds to Morph, Shift, Depth and Shape.
//   2. The Morph position: how much self-feedback, Mod -> OSC and OSC -> Mod phase modulation, each through its own
//      one-pole filter.
//   3. The Mod oscillator, then the OSC: phase modulation, blended harmonics (Shift), harmonic fold (Shape).
//   4. The three levels, the amp.
// Then: down-filter, DC removal, Volume, and the safety limiter, which has no switch.
//
// Nothing here is random except Walk, whose sequence starts again from the same point every time playback starts, so
// the same settings give the same bounce.

#pragma once
#include "Decimator.h"
#include "Maths.h"
#include "ModOsc.h"
#include "Params.h"
#include "Scales.h"
#include "Ufg.h"

#include <atomic>
#include <cstdint>

namespace kayak010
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
        void process (float* const* out, int numChannels, int numSamples);

        double latencySamples() const { return decim[decimIdx][0].latency(); }
        static int factorFor (int quality) { return quality == 0 ? 2 : (quality == 2 ? 8 : 4); }

        // For the panel (any thread).
        float oscHz() const { return shownOsc.load (std::memory_order_relaxed); }
        float modHz() const { return shownMod.load (std::memory_order_relaxed); }
        float ufgHz() const { return shownUfg.load (std::memory_order_relaxed); }
        float ufgPhase() const { return shownPhase.load (std::memory_order_relaxed); }   // 0..1, or -1 when it rests
        float morphNow() const { return shownMorph.load (std::memory_order_relaxed); }   // with its modulation
        float takeOutputPeak() { return outPeak.exchange (0.0f, std::memory_order_relaxed); }
        void setScopeActive (bool on) { scopeActive.store (on, std::memory_order_relaxed); }
        int scopePosition() const { return scopeWrite.load (std::memory_order_acquire); }
        void scopeCopy (int which, float* dst, int n, int end = -1) const;
        bool isRunning() const { return running.load (std::memory_order_relaxed); }

    private:
        // What the Morph position decides: feedback and phase modulation amounts (radians) and filter heights (octaves
        // above the note, or above the Mod).
        struct Route { float fb, fbCut, mpm, mCut, xpm, xCut; };
        static Route route (float morph, float depth);

        void movePitch();
        void updateUfgSpeed (float coef);
        void tickIdle();
        void renderSample (float& left, float& right);
        void snapControls();
        void restartSound();
        void setFactor (int);
        void moveTo (int note);

        Params params;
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
        Smoother sMorph, sShift, sDepth, sShape, sMorphA, sShiftA, sDepthA, sShapeA, sBias, sVel, sBend, sRoot, sOsc, sFm,
                 sHarm, sModA, sTune, sSkew, sForm, sUfg, sOscL, sModL, sUfgL, sVol;
        float cCtl = 0.004f, cPitch = 0.007f, cAmpUp = 0.0f, cSlot = 0.04f, jumpDecay = 0.99f;

        // oscillators
        Ufg ufg;
        ModOsc mod;
        bool modSnap = true;
        double ph = 0.0, psi = 0.0, bias = 0.0;
        OnePole fFb, fMod, fCross;
        float lastSine = 0.0f, ufgMean = 0.4f;
        float walkPos = 0.0f, walkNow = 0.0f;
        double walkClock = 0.0;
        uint32_t rng = 1u;
        float modulo = 0.0f;                                             // the UFG value, for the next sample's pitch
        float qIn = 1.0e9f, qOut = 0.0f; int qSys = -1, qScale = -1;     // the last scale search

        // output
        double dcX[2] = {}, dcY[2] = {}, dcR = 0.999;
        float limiter = 1.0f, limRelease = 0.0001f;
        float joinL = 0.0f, joinR = 0.0f, joinDecay = 0.99f, rawL = 0.0f, rawR = 0.0f;   // hides the seam of a restart
        bool joinNext = false;
        float qGain = 1.0f, qStep = 0.005f; int qHold = 0;               // fade out / in around a change of Quality

        std::atomic<float> shownOsc { 130.8f }, shownMod { 130.8f }, shownUfg { 2.0f }, shownPhase { 0.0f }, shownMorph { 7.0f },
                           outPeak { 0.0f };
        std::atomic<bool> scopeActive { false };
        std::atomic<int> scopeWrite { 0 };
        float scope[kNumScopes][kScopeSize] = {};
    };
}
