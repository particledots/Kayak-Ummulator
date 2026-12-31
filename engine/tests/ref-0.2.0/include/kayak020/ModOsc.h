// The Mod oscillator: a blend of harmonics of the pitch it follows (manual ch. 7).
//
// Each Order position is a set of harmonics; Harmonic picks the two neighbours it lies between and blends them. All
// harmonics and subharmonics are read from one running phase, so they stay locked to each other and to the followed
// pitch. Free pitch, scale notes and the slow end below 1/16 use a second phase of their own.
#pragma once
#include "Maths.h"
#include "Params.h"

namespace kayak020
{
    struct ModOsc
    {
        struct Partial { int num = 1, den = 1; float amp = 0.0f; };          // den 0 = the free phase
        struct Want    { int num = 1, den = 1; float amp = 0.0f; };

        double locked = 0.0, freeRun = 0.0;                                   // cycles
        Partial slot[4];                                                      // two Order positions x two neighbours
        float freeRatio = 1.0f, meanRatio = 1.0f;

        void reset() { locked = freeRun = 0.0; }

        static int member (int order, int k)                                  // the k-th harmonic of a set, from 1
        {
            if (k == 0) return 1;
            switch (order)
            {
                case OrdThirds:     return 3 * k;
                case OrdEven:       return 2 * k;
                case OrdOdd:        return 2 * k + 1;
                case OrdEveryThird: return 3 * k + 1;
                default:            return k + 1;
            }
        }

        // The two neighbours of 'ratio' in a set, each with its amplitude. Even members use w[0], odd ones w[1], so a
        // partial that stays keeps its slot while the other one changes.
        static void neighbours (int order, float ratio, Want w[2])
        {
            const bool up = ratio >= 1.0f;
            const float x = up ? std::min (ratio, 64.0f) : 1.0f / std::max (ratio, 1.0e-6f);
            int k = 0;
            if (up)
            {
                while ((float) member (order, k + 1) <= x) ++k;
                const float a = (float) member (order, k), b = (float) member (order, k + 1);
                const float f = (x - a) / (b - a);
                w[k & 1]       = { (int) a, 1, 1.0f - f };
                w[(k + 1) & 1] = { (int) b, 1, f };
                return;
            }
            while ((float) member (order, k + 1) <= x && member (order, k + 1) <= 16) ++k;
            const int a = member (order, k), b = member (order, k + 1);
            const float ra = 1.0f / (float) a;
            if (b > 16)                                                       // past the last subharmonic: free, to 0 Hz
            {
                const float f = clampf ((ra - ratio) / (0.12f * ra), 0.0f, 1.0f);
                w[k & 1]       = { 1, a, 1.0f - f };
                w[(k + 1) & 1] = { 1, 0, f };
                return;
            }
            const float rb = 1.0f / (float) b, f = (ra - ratio) / (ra - rb);
            w[k & 1]       = { 1, a, 1.0f - f };
            w[(k + 1) & 1] = { 1, b, f };
        }

        // Once per project sample: which partials should sound. 'quantised' = the ratio after the scale / whole harmonics.
        void aim (float ratio, float quantised, int orderA, int orderB, float second, float coef)
        {
            Want w[4];
            auto one = [&] (int order, float amount, Want* d)
            {
                if (order == OrdFree || order == OrdQuantised) { d[0] = { 1, 0, 1.0f }; d[1] = { 1, 0, 0.0f }; }
                else neighbours (order, ratio, d);
                d[0].amp *= amount;
                d[1].amp *= amount;
            };
            // (a position keeps its pair of slots while its neighbour changes)
            const int a = (orderA & 1) * 2, b = 2 - a;
            one (orderA, 1.0f - second, w + a);
            one (orderB, second, w + b);
            freeRatio = orderA == OrdQuantised || orderB == OrdQuantised ? quantised : ratio;
            meanRatio = 0.0f;
            for (int i = 0; i < 4; ++i)
            {
                Partial& p = slot[i];
                const bool same = p.num == w[i].num && p.den == w[i].den;
                const float target = same ? w[i].amp : 0.0f;
                p.amp += coef * (target - p.amp);
                if (std::fabs (target - p.amp) < 1.0e-5f) p.amp = target;
                if (! same && p.amp < 2.0e-3f) { p.num = w[i].num; p.den = w[i].den; p.amp = 0.0f; }
                meanRatio += p.amp * ratioOf (p);
            }
        }
        void snap (float ratio, float quantised, int orderA, int orderB, float second)
        {
            for (int n = 0; n < 3; ++n) aim (ratio, quantised, orderA, orderB, second, 1.0f);
        }
        float ratioOf (const Partial& p) const { return p.den == 0 ? freeRatio : (float) p.num / (float) p.den; }

        void advance (double inc)                                            // inc of the followed pitch, detuned
        {
            constexpr double kAll = 720720.0;                                 // divisible by 1 .. 16
            locked += inc;
            if (locked >= kAll || locked < 0.0) locked -= kAll * std::floor (locked / kAll);
            freeRun = wrap1 (freeRun + inc * (double) freeRatio);
        }
        // The exact value (-1..1) a little ahead (in cycles of the followed pitch): what a clock of the patterns reads.
        double sampleAt (double ahead, double pm) const
        {
            double y = 0.0;
            for (const Partial& p : slot)
            {
                if (p.amp <= 0.0f) continue;
                const double at = p.den == 0 ? freeRun + ahead * (double) freeRatio : (locked + ahead) * (double) p.num / (double) p.den;
                y += (double) p.amp * std::sin (6.283185307179586 * wrap1 (at + (p.num > 1 ? pm * std::sqrt ((double) p.num) : pm)));
            }
            return y;
        }
        // fades[i]: how much of each partial survives near the top of the audible band
        float wave (float pm, const float* fades, float quarter) const
        {
            float y = 0.0f;
            for (int i = 0; i < 4; ++i)
            {
                const Partial& p = slot[i];
                const float a = p.amp * fades[i];
                if (a <= 0.0f) continue;
                const double base = p.den == 0 ? freeRun : (p.num == 1 && p.den == 1 ? locked : locked * (double) p.num / (double) p.den);
                y += a * sin1 ((float) wrap1 (base) + (p.num > 1 ? pm * std::sqrt ((float) p.num) : pm) + quarter);
            }
            return y;
        }
    };
}
