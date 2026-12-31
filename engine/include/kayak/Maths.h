// Small maths helpers of the Kayak Ummulator engine. Plain C++17.
#pragma once
#include <algorithm>
#include <cmath>

namespace kayak
{
    inline float clampf (float x, float a, float b) { return x < a ? a : (x > b ? b : x); }
    inline float lerp (float a, float b, float t) { return a + (b - a) * t; }
    inline float smooth01 (float x) { x = clampf (x, 0.0f, 1.0f); return x * x * (3.0f - 2.0f * x); }
    // floor() for values well inside the range of an int, without a call on processors that have no instruction for it.
    inline float floorOf (float x)   { const float t = (float) (int) x; return t > x ? t - 1.0f : t; }
    inline double floorOf (double x) { const double t = (double) (int) x; return t > x ? t - 1.0 : t; }
    inline double wrap1 (double x) { return x - floorOf (x); }

    // sin (2 pi x) and cos (2 pi x) for any x, by polynomial (error below 1e-6).
    inline float sin1 (float x)
    {
        x -= floorOf (x + 0.5f);
        const float y = x > 0.25f ? 0.5f - x : (x < -0.25f ? -0.5f - x : x);
        const float z = y * y;
        return y * (6.28318530718f + z * (-41.3417022404f + z * (81.6052492761f + z * (-76.7058597531f
                 + z * (42.0586939449f - z * 15.0946425768f)))));
    }
    inline float cos1 (float x) { return sin1 (x + 0.25f); }

    // tanh, to 1 part in 10000, flat beyond +-4.97.
    inline float saturate (float x)
    {
        x = clampf (x, -4.97f, 4.97f);
        const float x2 = x * x;
        return x * (135135.0f + x2 * (17325.0f + x2 * (378.0f + x2))) / (135135.0f + x2 * (62370.0f + x2 * (3150.0f + 28.0f * x2)));
    }

    // One-pole low-pass, trapezoidal (stays stable when its cutoff is moved at audio rate). g = tan (pi fc / fs).
    struct OnePole
    {
        float s = 0.0f;
        float lp (float x, float g) { const float v = (x - s) * (g / (1.0f + g)), y = v + s; s = y + v; return y; }
    };

    // A control that glides to its target and lands on it exactly.
    struct Smoother
    {
        float v = 0.0f;
        float next (float target, float coef)
        {
            v += coef * (target - v);
            if (std::fabs (target - v) < 1.0e-6f * (1.0f + std::fabs (target))) v = target;
            return v;
        }
    };

    // The response of every "Amount": a dead zone at the middle, then finer near it than at the ends (manual p. 43).
    inline float amountCurve (float a)
    {
        const float m = (std::fabs (a) - 0.02f) / 0.98f;
        return m <= 0.0f ? 0.0f : (a < 0.0f ? -m * m : m * m);
    }
}
