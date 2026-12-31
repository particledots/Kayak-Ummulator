// The UFG: a looping or triggered rise-and-fall function, from minutes per cycle to audio rate (manual ch. 8).
#pragma once
#include "Maths.h"
#include "Params.h"

namespace kayak020
{
    // The four forms of fig. 8.1, 0..1 in and out, blended: 0 linear, 1 sine, 2 raised cosine, 3 exponential.
    inline float ufgForm (float x, float shape)
    {
        auto form = [x] (int k)
        {
            switch (k)
            {
                case 0:  return x;
                case 1:  return sin1 (0.25f * x);
                case 2:  return 0.5f - 0.5f * cos1 (0.5f * x);
                default: return (std::exp (5.0f * x) - 1.0f) * (1.0f / 147.413159f);
            }
        };
        const float s = clampf (shape, 0.0f, 3.0f);
        const int k = std::min (2, (int) s);
        const float f = s - (float) k;
        const float a = form (k);
        return f <= 0.0f ? a : lerp (a, form (k + 1), f);
    }

    struct Ufg
    {
        double phase = 0.0;          // 0 .. peak (= skew) .. 1
        float dir = 1.0f;
        bool running = true;
        float value = 0.0f;          // 0..1
        float jump = 0.0f;           // smooths the step a retrigger makes (about 1 ms)

        // What the last tick() did: a cycle began by itself, or was started by a trigger, 'ago' steps (0..1) before now.
        enum Start { None, Natural, Triggered };
        Start began = None, pending = None;
        double ago = 0.0;

        void restart (bool loop) { phase = 0.0; dir = 1.0f; running = loop; value = 0.0f; jump = 0.0f; began = pending = None; }

        void trigger (int type, float skewNow)
        {
            const bool reverse = type == TrigReverse || type == TrigSustainReverse;
            if (! running) { phase = 0.0; dir = 1.0f; running = true; pending = Triggered; return; }
            if (! reverse) { phase = 0.0; dir = 1.0f; pending = Triggered; return; }
            // Reversal turns round where it is. With sustain it only turns a falling function back up to its peak.
            const bool falling = dir > 0.0f ? phase > (double) skewNow : phase < (double) skewNow;
            if (type == TrigReverse || falling) dir = -dir;
        }

        // One step. inc = cycles per step; gate = a key (or the Trigger button) is held.
        float tick (double inc, float skew, float shape, bool loop, int type, bool gate, float jumpDecay)
        {
            // very short sides are widened at high speeds, which keeps the corners below the aliasing limit
            const float least = clampf ((float) inc * 24.0f, 0.002f, 0.5f);
            const float sk = clampf (skew, least, 1.0f - least);
            if (loop && ! running) { running = true; if (pending == None) pending = Natural; }
            began = pending;
            pending = None;
            ago = 1.0;
            if (running)
            {
                const bool sustain = type == TrigSustainSync || type == TrigSustainReverse;
                const double was = phase;
                phase += (double) dir * inc;
                if (sustain && gate && ((dir > 0.0f && was <= (double) sk && phase >= (double) sk)
                                        || (dir < 0.0f && was >= (double) sk && phase <= (double) sk)))
                {
                    phase = (double) sk;         // hold at the peak; the fall follows when the gate ends
                    dir = 1.0f;
                }
                if (phase >= 1.0 || phase < 0.0)
                {
                    if (loop)
                    {
                        const bool up = phase >= 1.0;
                        phase = wrap1 (phase);
                        began = Natural;
                        ago = inc > 0.0 ? std::min (1.0, (up ? phase : 1.0 - phase) / inc) : 1.0;
                    }
                    else { running = false; phase = 0.0; dir = 1.0f; }
                }
            }
            float now = 0.0f;
            if (running)
            {
                const float p = (float) phase;
                now = ufgForm (p < sk ? p / sk : (1.0f - p) / (1.0f - sk), shape);
            }
            jump *= jumpDecay;
            if (std::fabs (jump) < 1.0e-6f) jump = 0.0f;
            value = clampf (now + jump, 0.0f, 1.0f);
            return value;
        }
        // Call right after trigger(): the next value starts from the last one heard.
        void absorb (float skewNow, float shape)
        {
            const float p = (float) phase;
            const float now = running ? ufgForm (p < skewNow ? p / skewNow : (1.0f - p) / (1.0f - skewNow), shape) : 0.0f;
            jump = value - now;
        }
    };
}
