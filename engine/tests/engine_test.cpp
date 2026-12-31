// Self-test of the Kayak Ummulator engine. Run by every build; the build fails if any check fails.

#include "kayak/Engine.h"
#include "kayak/Presets.h"
#include "kayak010/Engine.h"
#include "kayak020/Engine.h"

#include <array>
#include <chrono>
#include <complex>
#include <cstdio>
#include <cstring>
#include <set>
#include <functional>
#include <random>
#include <string>
#include <type_traits>
#include <vector>

using namespace kayak;

static int checks = 0, failures = 0;
#define CHECK(cond, ...)                                                   \
    do {                                                                   \
        ++checks;                                                          \
        if (! (cond)) {                                                    \
            std::printf ("FAIL line %d: %s   ", __LINE__, #cond);          \
            std::printf (__VA_ARGS__);                                     \
            std::printf ("\n");                                            \
            ++failures;                                                    \
        }                                                                  \
    } while (0)

// ------------------------------------------------------------------------------------------------ helpers

using Vec = std::vector<float>;
struct Stereo { Vec l, r; };

static Params drone()
{
    Params p;
    p.drone = true;
    p.attack = 0.0f;
    p.volume = 0.0f;
    return p;
}

struct Player
{
    Engine e;
    double sr;
    int block;
    explicit Player (const Params& p, int note = -1, double rate = 48000.0, int blockSize = 256, float vel = 1.0f) : sr (rate), block (blockSize)
    {
        e.setParams (p);
        e.prepare (rate, blockSize);
        if (note >= 0) e.noteOn (note, vel);
    }
    Stereo run (const Params& p, double seconds)
    {
        Stereo s;
        s.l.resize ((size_t) (seconds * sr));
        s.r.resize (s.l.size());
        for (size_t pos = 0; pos < s.l.size(); pos += (size_t) block)
        {
            float* ch[2] = { s.l.data() + pos, s.r.data() + pos };
            e.setParams (p);
            e.process (ch, 2, (int) std::min ((size_t) block, s.l.size() - pos));
        }
        return s;
    }
};
static Stereo play (const Params& p, int note, double seconds, double skip = 0.3, double sr = 48000.0)
{
    Player pl (p, note, sr);
    pl.run (p, skip);
    return pl.run (p, seconds);
}

static double rms (const Vec& v, size_t a = 0, size_t b = (size_t) -1)
{
    b = std::min (b, v.size());
    double s = 0.0;
    for (size_t i = a; i < b; ++i) s += (double) v[i] * v[i];
    return std::sqrt (s / (double) std::max<size_t> (1, b - a));
}
static double peak (const Vec& v) { double m = 0.0; for (float x : v) m = std::max (m, (double) std::fabs (x)); return m; }
static double step (const Vec& v, size_t a = 1, size_t b = (size_t) -1)
{
    double m = 0.0;
    for (size_t i = std::max<size_t> (1, a); i < std::min (b, v.size()); ++i) m = std::max (m, (double) std::fabs (v[i] - v[i - 1]));
    return m;
}
static double dB (double x) { return 20.0 * std::log10 (std::max (x, 1.0e-12)); }

// Power spectrum of N (a power of two) samples with a Blackman-Harris window: s[k] is the power at k * sr / N.
static std::vector<double> spectrum (const Vec& v, size_t N = 32768)
{
    std::vector<std::complex<double>> a (N);
    for (size_t i = 0; i < N; ++i)
    {
        const double t = 6.283185307179586 * (double) i / (double) N;
        const double w = 0.35875 - 0.48829 * std::cos (t) + 0.14128 * std::cos (2 * t) - 0.01168 * std::cos (3 * t);
        a[i] = i < v.size() ? w * (double) v[i] : 0.0;
    }
    for (size_t i = 1, j = 0; i < N; ++i)
    {
        size_t bit = N >> 1;
        for (; j & bit; bit >>= 1) j ^= bit;
        j ^= bit;
        if (i < j) std::swap (a[i], a[j]);
    }
    for (size_t len = 2; len <= N; len <<= 1)
    {
        const std::complex<double> wl = std::polar (1.0, -6.283185307179586 / (double) len);
        for (size_t i = 0; i < N; i += len)
        {
            std::complex<double> w (1.0);
            for (size_t k = 0; k < len / 2; ++k)
            {
                const auto u = a[i + k], x = a[i + k + len / 2] * w;
                a[i + k] = u + x;
                a[i + k + len / 2] = u - x;
                w *= wl;
            }
        }
    }
    std::vector<double> p (N / 2);
    for (size_t k = 0; k < N / 2; ++k) p[k] = std::norm (a[k]);
    return p;
}
static double around (const std::vector<double>& s, double hz, double sr = 48000.0, int width = 5)
{
    const int c = (int) std::lround (hz * 2.0 * (double) s.size() / sr);
    double t = 0.0;
    for (int k = std::max (0, c - width); k <= std::min ((int) s.size() - 1, c + width); ++k) t += s[(size_t) k];
    return t;
}
static double total (const std::vector<double>& s, double lo = 20.0, double hi = 20000.0, double sr = 48000.0)
{
    double t = 0.0;
    const double bin = sr / (2.0 * (double) s.size());
    for (size_t k = 0; k < s.size(); ++k) if ((double) k * bin >= lo && (double) k * bin <= hi) t += s[k];
    return t;
}
// Share of the power that lies on multiples of f0 (dB: how far the rest is below everything).
static double offGrid (const Vec& v, double f0, double hi = 16000.0)
{
    const auto s = spectrum (v);
    double on = 0.0;
    for (double f = f0; f < hi; f += f0) on += around (s, f, 48000.0, 5);
    const double all = total (s, 20.0, hi);
    return 10.0 * std::log10 (std::max (1.0e-14, (all - on) / all));
}
// Frequency of a steady tone, from its rising zero crossings.
static double pitchOf (const Vec& v, double sr = 48000.0)
{
    double first = -1.0, last = -1.0;
    int n = 0;
    for (size_t i = 1; i < v.size(); ++i)
        if (v[i - 1] < 0.0f && v[i] >= 0.0f)
        {
            const double at = (double) i - (double) v[i] / ((double) v[i] - v[i - 1]);
            if (first < 0.0) first = at; else ++n;
            last = at;
        }
    return n > 0 ? sr * n / (last - first) : 0.0;
}
static double hz (double note) { return 440.0 * std::pow (2.0, (note - 69.0) / 12.0); }
static double cents (double a, double b) { return 1200.0 * std::log2 (std::max (a, 1.0e-6) / b); }

// ------------------------------------------------------------------------------------------------ Centre, pitch

static void testCentre()
{
    double worst = -200.0, worstBalance = 0.0, worstQuad = 0.0;
    for (float m = 0.0f; m <= 8.0f; m += 0.25f)
    {
        Params p = drone();
        p.morph = m;
        const auto s = play (p, 57, 0.8);
        const auto sp = spectrum (s.l);
        const double f = hz (57);
        worst = std::max (worst, 10.0 * std::log10 ((total (sp) - around (sp, f, 48000.0, 6)) / total (sp) + 1.0e-20));
        worstBalance = std::max (worstBalance, std::fabs (dB (rms (s.l) / rms (s.r))));
        double c = 0.0;
        for (size_t i = 0; i < s.l.size(); ++i) c += (double) s.l[i] * s.r[i];
        worstQuad = std::max (worstQuad, std::fabs (c / (double) s.l.size() / (rms (s.l) * rms (s.r))));
    }
    CHECK (worst < -90.0, "Centre: anything beside the pure tone is %.1f dB down", worst);
    CHECK (worstBalance < 0.05 && worstQuad < 0.01, "Centre: sine and cosine equal (%.3f dB) and a quarter turn apart (%.4f)", worstBalance, worstQuad);
    std::printf ("centre: a pure sine and cosine at all 33 Morph settings tried, rest at %.0f dB\n", worst);
}

static void testPitch()
{
    double worst = 0.0;
    for (double sr : { 44100.0, 48000.0, 96000.0 })
        for (int q = 0; q < 3; ++q)
            for (int note : { 24, 48, 69, 96, 108 })
            {
                Params p = drone();
                p.quality = q;
                worst = std::max (worst, std::fabs (cents (pitchOf (play (p, note, 1.0, 0.3, sr).l, sr), hz (note))));
            }
    CHECK (worst < 0.2, "tuning: worst error %.3f cents", worst);

    auto at = [] (const Params& p, int note = 57) { return pitchOf (play (p, note, 1.0).l); };
    Params p = drone();
    p.root = 7.4f;
    CHECK (std::fabs (cents (at (p), hz (64))) < 0.3, "Root in semitones rounds 7.4 to 7");
    p.rootSteps = StepsFree;
    CHECK (std::fabs (cents (at (p), hz (64.4))) < 0.3, "Root free keeps 7.4");
    p.rootSteps = StepsOctaves;
    CHECK (std::fabs (cents (at (p), hz (69))) < 0.3, "Root in octaves rounds 7.4 to 12");
    p = drone();
    p.rootFine = 3.21f;
    CHECK (std::fabs (cents (at (p), hz (60.21))) < 0.3, "Fine adds 3.21");
    p = drone();
    p.freq = -5.5f;
    CHECK (std::fabs (cents (at (p), hz (51.5))) < 0.3, "Freq is relative to the note");
    p.rootSend = SendNone;
    CHECK (std::fabs (cents (at (p, 80), hz (42.5))) < 0.3, "Root not sent: Freq alone sets the pitch");
    {
        Params d = drone();
        Player pl (d, 57);
        pl.e.pitchBend (2.0f);
        pl.run (d, 0.2);
        CHECK (std::fabs (cents (pitchOf (pl.run (d, 1.0).l), hz (59))) < 0.3, "pitch bend");
    }
    {
        Params d = drone();
        d.glide = 0.8f;                                                  // 1.05 s
        Player pl (d, 45);
        pl.run (d, 0.3);
        pl.e.noteOn (57, 1.0f);
        const double half = 0.5 * (double) glideSeconds (0.8f);
        pl.run (d, half - 0.05);
        const double mid = pitchOf (pl.run (d, 0.1).l);
        pl.run (d, half);
        const double end = pitchOf (pl.run (d, 0.5).l);
        CHECK (std::fabs (cents (mid, hz (51))) < 15.0 && std::fabs (cents (end, hz (57))) < 0.3, "glide: %.1f Hz half way, %.1f Hz at the end", mid, end);
        pl.e.noteOff (57);
        pl.run (d, 1.2);
        CHECK (std::fabs (cents (pitchOf (pl.run (d, 0.5).l), hz (45))) < 0.3, "letting go returns to the note still held");
    }
    std::printf ("tuning: within %.3f cents at 44.1, 48 and 96 kHz and every Quality\n", worst);
}

// ------------------------------------------------------------------------------------------------ scales

static void testScales()
{
    // Tables 4.1 to 4.3 and fig. 4.3 of the manual, typed in a second time and in another form.
    const char* grid[21] = { "x...........", "x......x....", "x....x......", "x..x...x....", "x.x..x.x....", "x.x..x...x..", "x..x.x.x.x..",
                             "x.x..x.x..x.", "x.xx.x.x.x..", "x.xx.x.x.xx.", "xxxxxxxxxxxx", "xx.xxx.x.x.x", "xx.xx..xxx..", "x.x.x.x.x.x.",
                             "xx..xx..xx..", "x.x..x..xx..", "x.x.x.x.x...", "x..x..x..x..", "x...x...x...", "x.....x.....", "x..........." };
    const int tetCount[21] = { 1, 2, 2, 3, 4, 4, 5, 5, 6, 7, 12, 8, 7, 6, 6, 5, 5, 4, 3, 2, 1 };
    const int justCount[21] = { 1, 2, 3, 5, 7, 8, 8, 9, 12, 16, 44, 24, 12, 12, 11, 9, 8, 7, 7, 6, 1 };
    // cents of every just scale (from table 4.3)
    const std::vector<std::vector<double>> just = {
        { 0 }, { 0, 701.955 }, { 0, 498.045, 701.955 }, { 0, 203.910, 386.314, 701.955, 884.359 },
        { 0, 231.174, 386.314, 498.045, 701.955, 884.359, 968.826 },
        { 0, 203.910, 386.314, 551.318, 701.955, 840.528, 968.826, 1088.269 },
        { 0, 150.637, 347.408, 417.508, 648.682, 701.955, 852.592, 1049.363 },
        { 0, 203.910, 386.314, 551.318, 701.955, 840.528, 968.826, 1088.269, 1101.045 },
        { 0, 111.731, 203.910, 315.641, 386.314, 498.045, 582.512, 701.955, 813.686, 884.359, 968.826, 1088.269 },
        { 0, 138.573, 165.004, 203.910, 266.871, 315.641, 386.314, 454.214, 498.045, 551.318, 582.512, 701.955, 782.492, 840.528, 884.359, 968.826 },
        {}, {},
        { 0, 84.467, 203.910, 266.871, 386.314, 470.781, 582.512, 701.955, 786.422, 884.359, 968.826, 1088.269 },
        { 0, 90.225, 203.910, 294.135, 407.820, 498.045, 588.270, 701.955, 792.180, 905.865, 996.090, 1109.775 },
        { 0, 150.637, 165.004, 182.404, 203.910, 231.174, 266.871, 551.318, 701.955, 968.826, 1049.363 },
        { 0, 231.174, 266.871, 315.641, 498.045, 582.512, 701.955, 933.129, 968.826 },
        { 0, 111.731, 231.174, 359.472, 498.045, 648.682, 813.686, 996.090 },
        { 0, 203.910, 386.314, 498.045, 701.955, 884.359, 1088.269 },
        { 0, 165.004, 315.641, 498.045, 701.955, 866.959, 1017.596 },
        { 0, 266.871, 582.512, 701.955, 884.359, 968.826 }, { 0 } };
    int wrong = 0;
    for (int i = 0; i < 21; ++i)
    {
        const auto& t = scales::get (scales::Tet, i);
        std::string g (12, '.');
        for (int k = 0; k < t.count; ++k) g[(size_t) std::lround (t.semitones[k])] = 'x';
        if (g != grid[i] || t.count != tetCount[i]) { ++wrong; std::printf ("  12-TET scale %d: %s\n", i + 1, g.c_str()); }
        const auto& j = scales::get (scales::Just, i);
        bool ok = j.count == justCount[i];
        for (int k = 1; k < j.count; ++k) ok = ok && j.semitones[k] > j.semitones[k - 1] && j.semitones[k] < 12.0f;
        for (size_t k = 0; k < just[(size_t) i].size(); ++k)
            ok = ok && k < (size_t) j.count && std::fabs (100.0 * (double) j.semitones[k] - just[(size_t) i][k]) < 0.01;
        if (! ok) { ++wrong; std::printf ("  just scale %d (%s), %d notes\n", i + 1, j.name, j.count); }
    }
    // the two long ones, as fractions
    const int f11[44][2] = { {1,1},{13,12},{12,11},{11,10},{10,9},{9,8},{8,7},{7,6},{13,11},{6,5},{11,9},{5,4},{14,11},{9,7},{13,10},{4,3},{11,8},{7,5},{17,12},{10,7},
                             {13,9},{16,11},{3,2},{17,11},{14,9},{11,7},{19,12},{8,5},{13,8},{5,3},{17,10},{12,7},{19,11},{7,4},{16,9},{9,5},{20,11},{11,6},{13,7},{15,8},
                             {17,9},{19,10},{21,11},{23,12} };
    const int f12[24][2] = { {1,1},{33,32},{16,15},{11,10},{9,8},{7,6},{6,5},{11,9},{5,4},{9,7},{4,3},{11,8},{10,7},{16,11},{3,2},{14,9},{8,5},{18,11},{5,3},{12,7},{7,4},{11,6},{15,8},{64,33} };
    for (int k = 0; k < 44; ++k) if (std::fabs (scales::get (scales::Just, 10).semitones[k] - 12.0 * std::log2 ((double) f11[k][0] / f11[k][1])) > 1.0e-4) ++wrong;
    for (int k = 0; k < 24; ++k) if (std::fabs (scales::get (scales::Just, 11).semitones[k] - 12.0 * std::log2 ((double) f12[k][0] / f12[k][1])) > 1.0e-4) ++wrong;
    CHECK (wrong == 0, "%d of the 42 scales differ from the manual's tables", wrong);

    // Through the engine: Freq lands on the scale, counted from the played note, and the note itself is never moved.
    double worst = 0.0;
    for (int sys : { 1, 2 })
        for (int sc : { 0, 3, 9, 10, 15 })
            for (float fr : { 0.0f, 3.4f, 8.2f, -4.7f, 14.1f })
            {
                Params p = drone();
                p.scaleSystem = sys; p.scale = sc; p.freq = fr;
                double best = 1.0e9;
                const auto& s = scales::get (sys, sc);
                for (int o = -2; o <= 2; ++o) for (int k = 0; k < s.count; ++k)
                    if (std::fabs (12.0 * o + s.semitones[k] - fr) < std::fabs (best - fr)) best = 12.0 * o + s.semitones[k];
                worst = std::max (worst, std::fabs (cents (pitchOf (play (p, 58, 0.7).l), hz (58.0 + best))));
            }
    CHECK (worst < 0.3, "scales in the engine: worst error %.3f cents", worst);
    std::printf ("scales: all 21 + 21 match the manual's tables; played through the engine within %.3f cents\n", worst);
}

// ------------------------------------------------------------------------------------------------ Mod

static void testMod()
{
    // Heard alone: the Mod's frequency for every Order position
    auto only = []
    {
        Params p = drone();
        p.oscLevel = 0.0f; p.modLevel = 1.0f;
        return p;
    };
    struct Case { int order; float ratio; std::vector<double> at; };
    // Harmonic settings are given as the ratio they stand for; 'at' lists the harmonics that must sound.
    const Case cases[] = {
        { OrdFree, 1.0f, { 1 } }, { OrdFree, 1.37f, { 1.37 } }, { OrdFree, 0.4f, { 0.4 } },
        { OrdAll, 1.0f, { 1 } }, { OrdAll, 1.5f, { 1, 2 } }, { OrdAll, 6.3f, { 6, 7 } }, { OrdAll, 0.4f, { 0.5, 1.0 / 3 } },
        { OrdOdd, 2.0f, { 1, 3 } }, { OrdOdd, 6.0f, { 5, 7 } }, { OrdOdd, 0.25f, { 1.0 / 3, 0.2 } },
        { OrdEveryThird, 5.5f, { 4, 7 } }, { OrdEven, 3.0f, { 2, 4 } }, { OrdEven, 1.0f, { 1 } }, { OrdThirds, 4.5f, { 3, 6 } },
        { OrdQuantised, 2.8f, { 3 } }, { OrdQuantised, 0.24f, { 0.25 } }, { OrdQuantised, 14.7f, { 15 } } };
    int wrong = 0;
    for (const auto& c : cases)
    {
        Params p = only();
        p.order = (float) c.order / 6.0f;
        // invert harmonicRatio
        double lo = -1.0, hi = 1.0;
        for (int i = 0; i < 50; ++i) { const double mid = 0.5 * (lo + hi); (harmonicRatio ((float) mid) < c.ratio ? lo : hi) = mid; }
        p.harmonic = c.ratio == 1.0f ? 0.0f : (float) (0.5 * (lo + hi));
        const auto s = spectrum (play (p, 57, 0.8).l);
        double got = 0.0, least = 1.0e30;
        for (double h : c.at) { const double a = around (s, 220.0 * h, 48000.0, 6); got += a; least = std::min (least, a); }
        const bool ok = got > 0.9999 * total (s) && least > 0.02 * total (s);
        if (! ok) { ++wrong; std::printf ("  order %d ratio %.2f: %.5f of the power where it should be, weakest %.4f\n", c.order, c.ratio, got / total (s), least / total (s)); }
    }
    CHECK (wrong == 0, "%d Mod settings sound the wrong harmonics", wrong);

    // Quantised with a scale: semitone 8.4 in 'Minor triad' goes to 7
    Params p = only();
    p.order = 1.0f; p.scaleSystem = scales::Tet; p.scale = 3;
    p.harmonic = 0.02f + 0.98f * (8.4f / 48.0f);
    CHECK (std::fabs (cents (pitchOf (play (p, 57, 0.8).l), hz (64))) < 0.5, "Order quantised uses the Root's scale");
    // Follows
    p = only();
    p.freq = 12.0f;
    CHECK (std::fabs (cents (pitchOf (play (p, 57, 0.8).l), 440.0)) < 0.5, "the Mod follows the OSC");
    p.follows = FollowRoot;
    CHECK (std::fabs (cents (pitchOf (play (p, 57, 0.8).l), 220.0)) < 0.5, "the Mod follows Root");
    p.follows = FollowUfg; p.time = 1.0f;
    CHECK (std::fabs (cents (pitchOf (play (p, 57, 0.8).l), 2.0 * hz (48))) < 0.5, "the Mod follows the UFG");
    // Detune
    p = only();
    p.detune = 0.6f;
    CHECK (std::fabs (cents (pitchOf (play (p, 57, 1.0).l), 220.0) - (double) detuneCents (0.6f)) < 0.3 && detuneCents (1.0f) > 99.9f && detuneCents (0.01f) == 0.0f, "Detune");
    // Fully down stops
    p = only();
    p.harmonic = -1.0f; p.order = 0.0f;
    CHECK (rms (play (p, 57, 0.5, 1.5).l) < 1.0e-3, "Harmonic fully down: 0 Hz");
    // Sweeping Harmonic and Order never clicks
    {
        Params q = only();
        Player pl (q, 45);
        pl.run (q, 0.2);
        double worst = 0.0;
        for (int i = 0; i <= 300; ++i)
        {
            q.harmonic = std::sin (0.021f * (float) i);
            q.order = 0.5f - 0.5f * std::cos (0.05f * (float) i);
            worst = std::max (worst, step (pl.run (q, 0.01).l));
        }
        CHECK (worst < 0.5 * 6.2832 * 110.0 * 17.0 / 48000.0 + 0.02, "sweeping Harmonic and Order: biggest step %.4f", worst);
    }
    std::printf ("mod: every Order position sounds the manual's harmonics and subharmonics; follows OSC, Root and UFG\n");
}

// ------------------------------------------------------------------------------------------------ UFG

static void testUfg()
{
    // The four forms of fig. 8.1 at a quarter, half and three quarters of the way up
    const double want[4][3] = { { 0.25, 0.5, 0.75 }, { 0.3827, 0.7071, 0.9239 }, { 0.1464, 0.5, 0.8536 }, { 0.0169, 0.0759, 0.2809 } };
    double worst = 0.0;
    for (int s = 0; s < 4; ++s) for (int k = 0; k < 3; ++k)
        worst = std::max (worst, std::fabs ((double) ufgForm (0.25f * (float) (k + 1), (float) s) - want[s][k]));
    CHECK (worst < 0.001, "UFG forms: worst difference %.4f", worst);
    for (float s = 0.0f; s <= 3.0f; s += 0.5f) CHECK (std::fabs (ufgForm (0.0f, s)) < 1.0e-5f && std::fabs (ufgForm (1.0f, s) - 1.0f) < 1.0e-4f, "form %.1f runs 0 to 1", s);

    // Speed and peak position, run directly
    Ufg u;
    u.restart (true);
    std::vector<float> v;
    for (int i = 0; i < 40000; ++i) v.push_back (u.tick (1.0 / 10000.0, 0.2f, 0.0f, true, TrigSync, false, 0.98f));
    const auto top = std::max_element (v.begin(), v.begin() + 10000) - v.begin();
    CHECK (std::labs (top - 2000) < 4 && std::fabs (v[5999] - 0.5f) < 0.01f && std::fabs (v[15999] - v[5999]) < 0.001f, "UFG: peak at the skew (%ld), repeats", (long) top);

    // One-shot, sustain and reversal
    auto shot = [] (int type, bool loop, int on, int off, int again, int n)
    {
        Ufg f;
        f.restart (loop);
        std::vector<float> w;
        for (int i = 0; i < n; ++i)
        {
            if (i == on || i == again) { f.trigger (type, 0.25f); f.absorb (0.25f, 0.0f); }
            w.push_back (f.tick (1.0 / 4000.0, 0.25f, 0.0f, loop, type, i >= on && i < off, 0.98f));
        }
        return w;
    };
    auto w = shot (TrigSync, false, 100, 200, -1, 9000);
    CHECK (w[50] == 0.0f && w[1100] > 0.99f && w[2600] > 0.45f && w[2600] < 0.55f && w[4200] == 0.0f && w[8000] == 0.0f, "one-shot: rises, falls once, rests");
    w = shot (TrigSustainSync, false, 100, 5000, -1, 9000);
    CHECK (w[1200] > 0.999f && w[4900] > 0.999f && w[6500] > 0.45f && w[6500] < 0.55f && w[8200] == 0.0f, "sustain holds the peak while the key is down");
    w = shot (TrigReverse, false, 100, 200, 2600, 9000);
    CHECK (w[2500] < 0.6f && w[3900] > 0.9f && w[8000] == 0.0f, "reversal turns the fall round");
    w = shot (TrigSustainReverse, false, 100, 200, 3100, 9000);
    CHECK (w[3000] < 0.4f && w[4900] > 0.8f, "sustain + reversal climbs back to the peak");
    w = shot (TrigSync, true, 0, 1, 2600, 9000);
    double jump = 0.0;
    for (size_t i = 2590; i < 2700; ++i) jump = std::max (jump, (double) std::fabs (w[i] - w[i - 1]));
    CHECK (w[2850] < 0.3f && jump < 0.02, "hard sync starts again without a jump (biggest step %.4f)", jump);

    // In the engine: at audio speed it is heard at the right pitch, follows Root when sent, and aliases little
    Params p = drone();
    p.oscLevel = 0.0f; p.ufgLevel = 0.7f; p.time = 2.0f; p.keysTrig = false; p.volume = -6.0f;
    CHECK (std::fabs (cents (pitchOf (play (p, 57, 0.8).l), hz (72))) < 0.5, "UFG alone: Time 2 octaves up");
    p.rootSend = SendBoth;
    CHECK (std::fabs (cents (pitchOf (play (p, 57, 0.8).l), hz (81))) < 0.5, "UFG with Root");
    p.scaleSystem = scales::Tet; p.scale = 1; p.time = 0.7f;              // 8.4 semitones: the fifth
    CHECK (std::fabs (cents (pitchOf (play (p, 57, 0.8).l), hz (64))) < 0.5, "UFG speed on the scale");
    p = drone();
    p.oscLevel = 0.0f; p.ufgLevel = 0.7f; p.time = 3.0f; p.keysTrig = false; p.volume = -6.0f; p.rootSend = SendUfg;
    double alias = -200.0;
    for (float form : { 0.0f, 1.0f, 2.0f, 3.0f }) for (float sk : { 0.0f, 0.5f })
    {
        p.ufgShape = form; p.skew = sk;
        alias = std::max (alias, offGrid (play (p, 47, 0.8).l, 8.0 * hz (47)));
    }
    CHECK (alias < -55.0, "UFG at 1 kHz, every form, extreme skew: off-pitch energy %.0f dB", alias);

    // Walk moves the speed, repeatably; none at 0
    p = Params();
    p.walk = 1.0f; p.time = -6.0f;
    auto speeds = [&] { Player pl (p); std::vector<float> s; for (int i = 0; i < 60; ++i) { pl.run (p, 0.5); s.push_back (pl.e.ufgHz()); } return s; };
    const auto a = speeds(), b = speeds();
    const auto mm = std::minmax_element (a.begin(), a.end());
    CHECK (a == b && *mm.second / *mm.first > 2.0f, "Walk wanders %.2f to %.2f Hz, the same way every time", *mm.first, *mm.second);
    std::printf ("ufg: forms, one-shot, sustain, reversal, sync, Root and scale; aliasing at 1 kHz %.0f dB; Walk at full: %.2f to %.2f Hz around 2.04\n", alias, *mm.first, *mm.second);
}

// ------------------------------------------------------------------------------------------------ the three positions

static Params shaped (float morph, float shift, float depth, float shape)
{
    Params p = drone();
    p.morph = morph; p.shift = shift; p.depth = depth; p.shape = shape;
    p.follows = FollowRoot;
    p.harmonic = 0.02f + 0.98f * 0.25f;                                  // the Mod an octave up
    p.order = 0.0f;
    p.volume = -3.0f;
    return p;
}

static void testPositions()
{
    const double f = 220.0;
    // FBPM: Depth fills in the harmonic series, each harmonic weaker than the one before
    {
        const auto s = spectrum (play (shaped (7, 0, 1, 0), 57, 0.8).l);
        bool falling = true;
        for (int n = 2; n <= 8; ++n) falling = falling && around (s, n * f) < around (s, (n - 1) * f) && around (s, n * f) > 1.0e-4 * around (s, f);
        CHECK (falling, "FBPM Depth: a falling series of every harmonic");
        const auto half = spectrum (play (shaped (7, 0, 0.4f, 0), 57, 0.8).l);
        CHECK (around (half, 3 * f) / around (half, f) < 0.2 * around (s, 3 * f) / around (s, f), "FBPM Depth: brighter as it rises");
    }
    // Shift walks up the harmonics and keeps the loudness
    {
        double last = 0.0;
        bool climbs = true;
        double lo = 1.0e9, hi = 0.0;
        for (float sh : { 0.0f, 0.2f, 0.4f, 0.6f, 0.8f, 1.0f })
        {
            const auto out = play (shaped (7, sh, 0, 0), 45, 0.8).l;
            const auto s = spectrum (out);
            double centre = 0.0, all = 0.0;
            for (int n = 1; n < 40; ++n) { const double a = around (s, n * 110.0); centre += n * a; all += a; }
            centre /= all;
            climbs = climbs && centre > last;
            last = centre;
            lo = std::min (lo, rms (out)); hi = std::max (hi, rms (out));
        }
        CHECK (climbs && std::fabs (last - 26.0) < 0.05, "Shift climbs to harmonic 26 (%.2f)", last);
        CHECK (dB (hi / lo) < 3.1, "Shift keeps its loudness within %.1f dB", dB (hi / lo));
    }
    // Shape: harmonics only (exactly on the series), brighter as it rises
    {
        double was = 0.0;
        bool brighter = true;
        for (float sp : { 0.1f, 0.3f, 0.6f, 1.0f })
        {
            const auto out = play (shaped (7, 0, 0, sp), 57, 0.8).l;
            const auto s = spectrum (out);
            double centre = 0.0, all = 0.0;
            for (int n = 1; n < 60; ++n) { const double a = around (s, n * f); centre += n * a; all += a; }
            brighter = brighter && centre / all > was;
            was = centre / all;
            CHECK (offGrid (out, f) < -80.0, "Shape %.1f stays on the harmonic series (%.0f dB)", sp, offGrid (out, f));
        }
        CHECK (brighter, "Shape gets brighter");
    }
    // 2OP: sidebands at the Mod's distance (Mod at 1.37: carrier +- n x 1.37), none in FBPM
    {
        Params p = shaped (6, 0, 0.5f, 0);
        p.harmonic = 0.02f + 0.98f * (float) (std::log2 (1.37) / 4.0);
        const auto s = spectrum (play (p, 69, 0.8).l);
        CHECK (around (s, 440.0 * 2.37) > 1.0e-3 * total (s) && around (s, 440.0 * 0.37) > 1.0e-3 * total (s), "2OP: sidebands either side");
        p.morph = 7.0f;
        const auto t = spectrum (play (p, 69, 0.8).l);
        CHECK (around (t, 440.0 * 2.37) < 1.0e-9 * total (t), "FBPM does not use the Mod");
    }
    // XPM: the OSC also moves the Mod; 2OP leaves it alone
    {
        Params p = shaped (6, 0, 0.6f, 0);
        p.oscLevel = 0.0f; p.modLevel = 1.0f;
        const auto two = spectrum (play (p, 57, 0.8).l);
        p.morph = 5.0f;
        const auto x = spectrum (play (p, 57, 0.8).l);
        CHECK (total (two) - around (two, 440.0) < 1.0e-8 * total (two), "2OP leaves the Mod a pure tone");
        CHECK (total (x) - around (x, 440.0) > 0.02 * total (x), "XPM: the OSC modulates the Mod");
    }
    // Between the positions the sound changes gradually: neighbouring Morph settings are close
    {
        double worst = 0.0;
        auto spec = [&] (float m)
        {
            auto s = spectrum (play (shaped (m, 0.1f, 0.35f, 0.1f), 57, 0.8).l);
            std::vector<double> h;
            const double t = total (s);
            for (int n = 1; n < 24; ++n) h.push_back (std::sqrt (around (s, n * f) / t));
            return h;
        };
        auto was = spec (5.0f);
        for (float m = 5.1f; m <= 7.001f; m += 0.1f)
        {
            const auto now = spec (m);
            double d = 0.0;
            for (size_t i = 0; i < now.size(); ++i) d += (now[i] - was[i]) * (now[i] - was[i]);
            worst = std::max (worst, std::sqrt (d));
            was = now;
        }
        CHECK (worst < 0.3, "Morph from XPM to FBPM in 20 steps: the biggest change is %.2f", worst);
    }
    // Aliasing: with whole-number ratios, everything must lie on the note's own harmonics
    double worst4 = -200.0, worst8 = -200.0;
    for (int note : { 45, 69, 81 })
        for (float m : { 7.0f, 6.0f })
            for (auto k : { std::array<float, 3> { 0, 1, 0 }, { 0.5f, 0.3f, 0 }, { 0, 0.3f, 0.6f }, { 0.4f, 0.4f, 0.4f } })
                for (int q : { 1, 2 })
                {
                    Params p = shaped (m, k[0], k[1], k[2]);
                    p.quality = q;
                    const double a = offGrid (play (p, note, 0.8).l, hz (note));
                    (q == 1 ? worst4 : worst8) = std::max (q == 1 ? worst4 : worst8, a);
                }
    CHECK (worst4 < -60.0 && worst8 < -60.0, "aliasing at 4x %.0f dB, at 8x %.0f dB", worst4, worst8);
    std::printf ("aliasing, FBPM and 2OP, notes 110 to 880 Hz, worst case: %.0f dB at 4x, %.0f dB at 8x\n", worst4, worst8);
}

static void testModulation()
{
    // A slow UFG and a pattern must each move all six, their amounts in both directions, and differently
    auto base = []
    {
        Params p = shaped (6.0f, 0.3f, 0.4f, 0.3f);
        p.time = -4.0f; p.keysTrig = false;
        return p;
    };
    auto diff = [] (const Params& a, const Params& b)
    {
        const auto x = play (a, 57, 0.6), y = play (b, 57, 0.6);
        double d = 0.0;
        for (size_t i = 0; i < x.l.size(); ++i) d += (double) (x.l[i] - y.l[i]) * (x.l[i] - y.l[i]);
        return std::sqrt (d / (double) x.l.size());
    };
    using Pick = std::function<float& (Params&)>;
    using PickS = std::function<int& (Params&)>;
    const std::pair<Pick, PickS> list[] = {
        { [] (Params& p) -> float& { return p.morphAmt; }, [] (Params& p) -> int& { return p.morphSrc; } },
        { [] (Params& p) -> float& { return p.shiftAmt; }, [] (Params& p) -> int& { return p.shiftSrc; } },
        { [] (Params& p) -> float& { return p.depthAmt; }, [] (Params& p) -> int& { return p.depthSrc; } },
        { [] (Params& p) -> float& { return p.shapeAmt; }, [] (Params& p) -> int& { return p.shapeSrc; } },
        { [] (Params& p) -> float& { return p.pitchAmt; }, [] (Params& p) -> int& { return p.pitchSrc; } },
        { [] (Params& p) -> float& { return p.modAmt; }, [] (Params& p) -> int& { return p.modSrc; } } };
    int n = 0;
    for (const auto& [amount, source] : list)
    {
        Params p = base();
        for (float a : { 0.7f, -0.7f })
        {
            Params q = base();
            amount (q) = a; source (q) = SrcUfg;
            CHECK (diff (p, q) > 0.01, "amount %d at %.1f changes the sound", n, a);
            source (q) = SrcDeltaSigma;
            CHECK (diff (p, q) > 0.01, "amount %d at %.1f from D-S changes the sound", n, a);
            Params r = q;
            source (r) = SrcUfg;
            CHECK (diff (q, r) > 0.01, "amount %d: UFG and D-S are different sources", n);
        }
        ++n;
    }
    // Pitch Amount: at full and with the UFG at its peak, five octaves; at audio speed, FM around the same pitch
    Params p = drone();
    p.pitchAmt = 1.0f; p.pitchSrc = SrcUfg; p.ufgMode = UfgOneShot; p.ufgType = TrigSustainSync; p.time = -4.0f;
    CHECK (std::fabs (cents (pitchOf (play (p, 33, 0.8).l), hz (93))) < 0.5, "Pitch Amount at full: five octaves at the UFG's peak");
    p = drone();
    p.pitchAmt = 0.5f; p.pitchSrc = SrcUfg; p.rootSend = SendBoth; p.time = 0.0f; p.skew = 0.5f; p.ufgShape = 2.0f;
    const auto s = play (p, 57, 0.8);
    CHECK (offGrid (s.l, 220.0) < -60.0 && total (spectrum (s.l), 400.0) > 0.05 * total (spectrum (s.l)), "UFG at audio speed: through-zero FM, still in tune (%.0f dB off the series)", offGrid (s.l, 220.0));
    std::printf ("modulation: the UFG and the patterns move Morph, Shift, Depth, Shape, pitch and the Mod, both ways; audio-rate FM stays in tune\n");
}

// ------------------------------------------------------------------------------------------------ milestone 2

// Earlier versions, frozen in engine/tests/ref-*: the same random performance must give the same samples. Morph stays
// between XPM and FBPM, where they worked, its modulation included. 0.1.0: the controls of milestone 2 at their defaults, and
// an Amount set to D-S at 0 (it had nothing to listen to). 0.2.0: everything it had, its patterns and their buttons too.
template <typename OldEngine, typename OldParams>
static void compareWith (const char* version, bool milestone2, int runs, unsigned seed)
{
    static_assert (sizeof (Params) == sizeof (OldParams), "the settings are the same list");
    std::mt19937 g (seed);
    auto r = [&] (float lo, float hi) { return std::uniform_real_distribution<float> (lo, hi) (g); };
    auto n = [&] (int k) { return std::uniform_int_distribution<int> (0, k) (g); };
    size_t compared = 0, different = 0;
    double sound = 0.0;
    const double rates[] = { 44100.0, 48000.0, 96000.0 };
    for (int run = 0; run < runs; ++run)
    {
        Params p;
        p.quality = run % 3;
        auto change = [&]
        {
            auto amount = [&] (float& a, int& src) { src = n (1); a = src == SrcUfg || milestone2 ? r (-1, 1) : 0.0f; };
            // Morph, and where its Amount takes it, both inside; now and then right on a position
            p.morph = n (3) == 0 ? (float) (5 + n (2)) : r (5.0f, 7.0f);
            amount (p.morphAmt, p.morphSrc);
            if (p.morphAmt != 0.0f)
            {
                p.morph = r (5.001f, 6.999f);
                const float reach = (r (5.001f, 6.999f) - p.morph) / 8.0f;
                p.morphAmt = (reach < 0.0f ? -1.0f : 1.0f) * (0.02f + 0.98f * std::sqrt (std::fabs (reach)));
            }
            p.freq = r (-24, 24); amount (p.pitchAmt, p.pitchSrc);
            p.shift = r (0, 1); amount (p.shiftAmt, p.shiftSrc); p.depth = r (0, 1); amount (p.depthAmt, p.depthSrc);
            p.shape = r (0, 1); amount (p.shapeAmt, p.shapeSrc); amount (p.modAmt, p.modSrc);
            p.harmonic = r (-1, 1); p.order = r (0, 1); p.detune = r (-1, 1); p.follows = n (2);
            p.time = r (-10, 5); p.walk = r (-1, 1); p.skew = r (0, 1); p.ufgShape = r (0, 3); p.ufgMode = n (1); p.ufgType = n (3);
            p.keysTrig = n (1) != 0; p.trigger = n (3) == 0; p.root = r (-24, 24); p.rootSteps = n (2); p.rootFine = r (0, 12);
            p.scaleSystem = n (2); p.scale = n (20); p.rootSend = n (3); p.drone = n (2) == 0; p.glide = n (1) ? r (0, 1) : 0.0f;
            p.attack = r (0, 0.7f); p.release = r (0, 0.7f); p.velocity = r (0, 1); p.oscLevel = r (0, 1); p.modLevel = r (0, 1);
            p.ufgLevel = r (0, 1); p.volume = r (-20, 6);
            if (n (7) == 0) p.quality = n (2);
            if (! milestone2) return;
            p.qTrig = n (1) != 0; p.stretch = n (1) ? r (1, 6) : 1.0f; p.damped = n (1) ? r (0, 1) : 0.0f; p.skewMod = n (1) ? r (-1, 1) : 0.0f;
            p.length = n (14); p.smooth = n (1) ? r (0, 1) : 0.0f; p.chance = n (1) ? r (0, 1) : 0.0f;
            p.newStep = n (4) == 0; p.newAll = n (4) == 0; p.undo = n (4) == 0;
            p.asymSide = n (1);                                          // (did nothing, and does nothing here)
        };
        if (run >= 3) change();                                          // (the first three: the first-load sound)
        const double sr = rates[(run / 3) % 3];
        Engine now;
        OldEngine then;
        auto give = [&]
        {
            OldParams old;
            std::memcpy (static_cast<void*> (&old), static_cast<const void*> (&p), sizeof p);
            now.setParams (p);
            then.setParams (old);
        };
        give();
        now.prepare (sr, 256); then.prepare (sr, 256);
        if (run % 4 == 1) { now.setScopeActive (true); then.setScopeActive (true); }
        float a[2][256], b[2][256];
        for (int blockNo = 0; blockNo < 700; ++blockNo)
        {
            if (run >= 3 && n (24) == 0) change();
            give();
            if (blockNo == 0 || n (14) == 0) { const int k = n (72) + 24; const float v = r (0.1f, 1.0f); now.noteOn (k, v); then.noteOn (k, v); }
            if (n (10) == 0) for (int k = 24; k < 97; ++k) if (n (1)) { now.noteOff (k); then.noteOff (k); }
            if (n (60) == 0) { now.startPlayback(); then.startPlayback(); }
            if (n (30) == 0) { const float bend = r (-2, 2); now.pitchBend (bend); then.pitchBend (bend); }
            if constexpr (! std::is_same_v<OldEngine, kayak010::Engine>)
                if (n (12) == 0) { const bool st = n (1) != 0, wi = n (1) != 0; now.keepPattern (st, wi); then.keepPattern (st, wi); }
            float* x[2] = { a[0], a[1] };
            float* y[2] = { b[0], b[1] };
            const int len = 1 + n (255);
            now.process (x, 2, len); then.process (y, 2, len);
            for (int c = 0; c < 2; ++c) for (int i = 0; i < len; ++i)
            {
                ++compared;
                sound += (double) b[c][i] * b[c][i];
                if (std::memcmp (&a[c][i], &b[c][i], sizeof (float)) != 0) ++different;
            }
        }
    }
    CHECK (different == 0 && sound / (double) compared > 1.0e-3, "%zu of %zu samples differ from %s", different, compared, version);
    std::printf ("same as %s, Morph from XPM to FBPM: %zu samples of %d random performances compared, %zu differ\n", version, compared, runs, different);
}
static void testSameAsBefore()
{
    compareWith<kayak010::Engine, kayak010::Params> ("0.1.0", false, 24, 2027u);
    compareWith<kayak020::Engine, kayak020::Params> ("0.2.0", true, 60, 2028u);
}

static float knobFor (double ratio)                                      // the Harmonic setting that gives a ratio
{
    double lo = -1.0, hi = 1.0;
    for (int i = 0; i < 60; ++i) { const double mid = 0.5 * (lo + hi); ((double) harmonicRatio ((float) mid) < ratio ? lo : hi) = mid; }
    return ratio == 1.0 ? 0.0f : (float) (0.5 * (lo + hi));
}
static double circle (double a, double b) { const double d = a - b; return std::fabs (d - std::floor (d + 0.5)); }

static void testEncoder()
{
    // Figs 9.3 to 9.5: the values printed at every clock, both the sampled ones and the running totals
    struct Fig { const char* name; double ratio, phase; std::vector<double> s, out; };
    const Fig figs[] = {
        { "9.3", 0.95, 0.75, { 0, .02, .10, .21, .34, .50, .66, .79, .90, .98, 1, .98, .90, .79, .66, .50, .34, .21, .10, .02, 0 },
          { 0, .02, .12, .33, .67, .17, .83, .62, .52, .50, .50, .48, .38, .17, .83, .33, .67, .88, .98, 0, 0 } },
        { "9.4", 0.75, 0.375, { .85, .85, .15, .15, .85, .85, .15, .15, .85, .85, .15, .15, .85 }, { .85, .70, .85, 0, .85, .70, .85, 0, .85, .70, .85, 0, .85 } },
        { "9.5", 0.618, 0.5, { .50, .84, 0, .90, .41, .23, .98, .06, .67, .69, .05, .98, .25, .39, .91, 0, .82, .52, .15, 1, .11 },
          { .50, .34, .34, .24, .65, .88, .86, .92, .59, .28, .33, .31, .56, .95, .86, .86, .68, .20, .35, .35, .46 } } };
    for (const auto& f : figs)
    {
        double total = 0.0, worstS = 0.0, worstOut = 0.0;
        for (size_t k = 0; k < f.s.size(); ++k)
        {
            const double s = 0.5 + 0.5 * std::sin (6.283185307179586 * (f.phase + f.ratio * (double) k));
            total = DeltaSigma::add (total, s);
            worstS = std::max (worstS, std::fabs (s - f.s[k]));
            worstOut = std::max (worstOut, circle ((double) DeltaSigma::value (DeltaSigma::toStep (total)), f.out[k]));
        }
        CHECK (worstS < 0.0085 && worstOut < 0.0125, "fig. %s: sampled values within %.4f, totals within %.4f", f.name, worstS, worstOut);
    }
    // The same through the engine: the Mod follows the UFG at that ratio, Chance at full plays every new total
    auto encode = [] (double ratio, float time, int clocks)
    {
        Params p = drone();
        p.follows = FollowUfg; p.order = 0.0f; p.harmonic = knobFor (ratio); p.chance = 1.0f; p.time = time; p.length = 14;
        Player pl (p, -1, 48000.0, 16);
        std::vector<double> got;
        int was = pl.e.patternView().now;
        while ((int) got.size() < clocks)
        {
            pl.run (p, 16.0 / 48000.0);
            const auto v = pl.e.patternView();
            if (v.now != was) { got.push_back ((double) v.value); was = v.now; }
        }
        return got;
    };
    double worst = 0.0;
    for (double ratio : { 0.95, 0.75, 0.618 })
    {
        const auto got = encode (ratio, -4.0f, 64);
        double total = 0.0;
        for (size_t k = 0; k < got.size(); ++k)
        {
            total = DeltaSigma::add (total, 0.5 + 0.5 * std::sin (6.283185307179586 * ratio * (double) (k + 1)));
            worst = std::max (worst, circle (got[k], total));
        }
    }
    CHECK (worst < 0.001, "the engine's running total is off by %.5f after up to 64 clocks", worst);
    const auto locked = encode (0.75, 1.0f, 2000);
    double apart = 0.0;
    for (size_t k = 4; k < locked.size(); ++k) apart = std::max (apart, circle (locked[k], locked[k - 4]));
    CHECK (apart < 0.001, "at 4 : 3 the pattern repeats every four clocks (%.5f)", apart);
    std::printf ("delta-sigma: figs 9.3, 9.4 and 9.5 number for number; the same through the engine (within %.5f)\n", worst);
}

static void testPattern()
{
    // Fig. 9.6, steps counted from 1 as printed
    {
        DeltaSigma d;
        Pattern p;
        p.length = 14;
        d.load (p);
        auto walk = [&] (int to) { while (d.pos + 1 != to) d.clock (0.3, 0.0f, 0.0f, true); };
        auto is = [&] (int first, int last, int now) { return d.tape.start + 1 == first && d.tape.start + kLengths[d.tape.length] == last && d.pos + 1 == now; };
        walk (7);  CHECK (is (1, 32, 7), "fig. 9.6, 01");
        walk (10); CHECK (is (1, 32, 10), "fig. 9.6, 02");
        d.setLength (3); CHECK (is (9, 12, 10), "fig. 9.6, 03");
        walk (12); CHECK (is (9, 12, 12), "fig. 9.6, 04");
        d.setLength (11); CHECK (is (5, 20, 12), "fig. 9.6, 05");
        walk (16); CHECK (is (5, 20, 16), "fig. 9.6, 06");
        d.setLength (7); CHECK (is (13, 20, 16), "fig. 9.6, 07");
        bool unchanged = true;
        for (int i = 0; i < 32; ++i) unchanged = unchanged && d.tape.step[i] == p.step[i];
        CHECK (unchanged, "Length never changes the steps");
        // every Length loops exactly that many steps, wherever it is changed, and stays inside the 32
        int wrong = 0;
        std::mt19937 g (5u);
        for (int i = 0; i < 400; ++i)
        {
            const int setting = (int) (g() % kNumLengths);
            d.setLength (setting);
            std::set<int> seen;
            for (int k = 0; k < 2 * kLengths[setting]; ++k) { d.clock (0.3, 0.0f, 0.0f, true); seen.insert (d.pos); }
            if ((int) seen.size() != kLengths[setting] || *seen.begin() < 0 || *seen.rbegin() > 31) ++wrong;
        }
        CHECK (wrong == 0, "%d Length settings loop the wrong steps", wrong);
    }
    // Chance: locked at 0, all new at full, in proportion between; the original always comes back
    {
        DeltaSigma d;
        const Pattern before = d.tape;
        auto replaced = [&] (float chance)
        {
            int k = 0;
            for (int i = 0; i < 4000; ++i) { d.clock (0.5 + 0.5 * std::sin (1.7 * i), chance, 0.0f, true); if (d.target != DeltaSigma::value (d.tape.step[d.pos])) ++k; }
            return (double) k / 4000.0;
        };
        const double none = replaced (0.0f), some = replaced (0.3f), all = replaced (1.0f), after = replaced (0.0f);
        CHECK (none == 0.0 && std::fabs (some - 0.3) < 0.03 && all > 0.99 && after == 0.0 && d.tape == before, "Chance 0, 30, 100%%: %.3f %.3f %.3f of the steps are new; back at 0: %.3f", none, some, all, after);
    }
    // Undo: 1024 edits, one by one; edits not kept are gone at the next start, with their undo
    {
        DeltaSigma d;
        std::vector<Pattern> all { d.tape };
        std::mt19937 g (9u);
        auto edit = [&]
        {
            d.clock (0.37, 0.0f, 0.0f, true);
            if (g() % 5 == 0) d.newAll ([&] (int) { return (double) (g() % 1000) * 0.001; }); else d.newStep ((double) (g() % 1000) * 0.001);
            all.push_back (d.tape);
        };
        for (int i = 0; i < 1100; ++i) edit();
        int wrong = 0, undone = 0;
        while (d.undo()) { ++undone; if (d.tape != all[all.size() - 1 - (size_t) undone]) ++wrong; }
        CHECK (undone == 1024 && wrong == 0, "Undo went back %d edits, %d wrong", undone, wrong);
        CHECK (d.target == DeltaSigma::value (d.tape.step[d.pos]), "Undo is heard at once");
        const Pattern before = d.tape;
        edit(); edit(); edit();
        d.keepSteps();
        const Pattern kept = d.tape;
        d.undo(); d.undo();
        edit(); edit(); edit(); edit();
        d.restart();
        CHECK (d.tape == kept && d.pos == kept.start, "edits by automation end with the next start");
        CHECK (d.undoSteps() == 1 && d.undo() && d.tape == before, "... and Undo still knows what came before them");
        // simple case: undo still works across a start
        DeltaSigma q;
        const Pattern first = q.tape;
        q.newStep (0.3); q.keepSteps(); q.restart();
        CHECK (q.tape != first && q.undo() && q.tape == first, "a kept edit can still be undone after a start");
    }
    // Smooth: more steps glide as it rises, always the same ones, evenly spread
    {
        DeltaSigma d;
        int last = 0;
        bool more = true, even = true;
        for (float sm : { 0.0f, 0.1f, 0.25f, 0.4f, 0.6f, 0.8f, 1.0f })
        {
            int k = 0, lo = 99, hi = 0;
            for (int i = 0; i < 32; ++i) if (d.glides (i, sm)) ++k;
            for (int i = 0; i + 8 <= 32; ++i) { int w = 0; for (int j = 0; j < 8; ++j) w += d.glides (i + j, sm) ? 1 : 0; lo = std::min (lo, w); hi = std::max (hi, w); }
            more = more && (k > last || sm == 0.0f || k == 32);
            even = even && hi - lo <= 1;
            if (sm == 0.0f) CHECK (k == 0, "Smooth 0: no glide");
            if (sm == 0.1f) CHECK (k > 0, "Smooth 10%% already glides");
            last = k;
        }
        CHECK (more && even && last == 32, "Smooth: more and more steps glide, evenly spread, all at full (%d)", last);
        // at full the output never stops moving and has no jump; at 0 it stands still between clocks
        auto shape = [] (float sm)
        {
            DeltaSigma e;
            double jump = 0.0; int still = 0, total = 0;
            float was = e.stepped();
            for (int c = 0; c < 16; ++c)
            {
                e.clock (0.4, 0.0f, sm, true);
                for (int i = 0; i < 1000; ++i)
                {
                    e.tick (0.001f, i == 0, 0.5f, sm, 0.0f, 1.0f, 0.1f);
                    const float v = e.stepped();
                    jump = std::max (jump, (double) std::fabs (v - was)); ++total; if (v == was) ++still;
                    was = v;
                }
            }
            return std::pair<double, double> { jump, (double) still / total };
        };
        const auto stepped = shape (0.0f), gliding = shape (1.0f);
        CHECK (stepped.first > 0.3 && stepped.second > 0.99 && gliding.first < 0.002 && gliding.second < 0.2, "Smooth 0: steps %.3f, still %.2f; 100%%: %.4f, %.2f", stepped.first, stepped.second, gliding.first, gliding.second);
    }
    // As a melody: Pitch Amount at full is five octaves; every step is exactly where it should be, and on the scale
    {
        Params p = drone();
        p.pitchAmt = 1.0f; p.time = -7.0f; p.keysTrig = false;           // 1.02 Hz
        for (int sys : { 0, 1 })
        {
            p.scaleSystem = sys; p.scale = 8;                            // "standard" scale 9
            Player pl (p, 33);
            double worst = 0.0;
            for (int k = 0; k < 10; ++k)
            {
                pl.run (p, k == 0 ? 0.3 : 0.4785);
                const auto v = pl.e.patternView();
                CHECK (v.now == k % 8 && v.start == 0 && v.count == 8, "beat %d plays step %d of 8", k + 1, v.now + 1);
                const double want = sys == 0 ? 60.0 * v.step[v.now] : (double) scales::quantise (1, 8, 60.0f * v.step[v.now]);
                worst = std::max (worst, std::fabs (cents (pitchOf (pl.run (p, 0.5).l), hz (33.0 + want))));
            }
            CHECK (worst < 0.5, "pattern as pitch, system %d: worst error %.3f cents", sys, worst);
        }
    }
    // Clocking by keys: one-shot, each key plays the next step, the first key plays the first; a chord counts once
    {
        Params p;
        p.ufgMode = UfgOneShot; p.time = -3.0f;
        Player pl (p);
        std::vector<int> steps;
        for (int k = 0; k < 10; ++k)
        {
            pl.e.noteOn (60, 1.0f); if (k == 4) pl.e.noteOn (64, 1.0f);
            pl.run (p, 0.2);
            steps.push_back (pl.e.patternView().now);
            pl.e.noteOff (60); pl.e.noteOff (64);
            pl.run (p, 0.1);
        }
        CHECK (steps == (std::vector<int> { 0, 1, 2, 3, 4, 5, 6, 7, 0, 1 }), "one-shot: every key plays the next step (%d %d %d ... %d %d)", steps[0], steps[1], steps[2], steps[8], steps[9]);
        // looping: a key at the start of playback, even a little late, does not skip step 1
        p = Params(); p.time = -7.0f;
        Player q (p);
        q.e.startPlayback();
        q.run (p, 0.03);
        q.e.noteOn (60, 1.0f);
        q.run (p, 0.5);
        const int one = q.e.patternView().now;
        q.run (p, 0.98);
        CHECK (one == 0 && q.e.patternView().now == 1, "a late first key: step %d, then %d", one + 1, q.e.patternView().now + 1);
    }
    // The buttons through the engine: also in silence, once per press, kept only when made by hand
    {
        Params p;
        Player pl (p);
        const Pattern first = pl.e.keptPattern();
        auto press = [&] (bool Params::* button, double seconds, bool hand)
        {
            Params q = p;
            q.*button = true;
            for (double t = 0.0; t < seconds; t += 0.01) { if (hand) pl.e.keepPattern (true, false); pl.run (q, 0.01); }
            pl.run (p, 0.02);
        };
        press (&Params::newAll, 0.1, true);
        const Pattern a = pl.e.keptPattern();
        std::set<int> kinds (a.step, a.step + 32);
        int moved = 0;
        for (int i = 0; i < 32; ++i) if (a.step[i] != first.step[i]) ++moved;
        CHECK (kinds.size() >= 24 && moved >= 31, "New All in silence: %d different steps, %d replaced", (int) kinds.size(), moved);
        press (&Params::newAll, 0.1, true);
        CHECK (pl.e.keptPattern() != a, "New All again: another pattern");
        press (&Params::undo, 0.1, true);
        CHECK (pl.e.keptPattern() == a, "Undo: the one before");
        press (&Params::newStep, 0.1, true);
        moved = 0;
        for (int i = 0; i < 32; ++i) if (pl.e.keptPattern().step[i] != a.step[i]) ++moved;
        CHECK (moved == 1, "New Step replaces one step (%d)", moved);
        press (&Params::undo, 1.0, true);                                // held: goes on stepping back
        CHECK (pl.e.keptPattern() == first, "Undo held down goes back to the start");
        press (&Params::newAll, 0.1, false);
        const float changed = pl.e.patternView().step[3];
        pl.e.startPlayback();
        pl.run (p, 0.01);
        CHECK (changed != DeltaSigma::value (first.step[3]) && pl.e.patternView().step[3] == DeltaSigma::value (first.step[3]), "an edit by automation lasts until the next start");
        // Length: the same, separately from the steps
        Params q = p; q.length = 3;
        pl.run (q, 0.1);
        CHECK (pl.e.keptPattern().length == 7 && pl.e.patternView().count == 4, "Length by automation is heard, not saved");
        pl.e.keepPattern (true, true); pl.run (q, 0.1);
        CHECK (pl.e.keptPattern().length == 7, "... nor when something else is kept later");
        q.length = 11; pl.e.keepPattern (false, true); pl.run (q, 0.1);
        CHECK (pl.e.keptPattern().length == 11, "Length by hand is saved with its window");
    }
    // First load, notes C: Mod and UFG are tuned 64 : 1. New All must still make varied patterns, and Chance varied steps
    {
        std::set<std::vector<int>> kinds;
        int dull = 0;
        for (int note : { -1, 60, 57 })
        {
            Params p, q;
            q.newAll = true;
            Player pl (p, note);
            for (int i = 0; i < 10; ++i)
            {
                pl.e.keepPattern (true, true); pl.run (q, 0.05); pl.run (p, 0.21);
                const Pattern a = pl.e.keptPattern();
                kinds.insert (std::vector<int> (a.step, a.step + 32));
                int turns = 0;
                for (int k = 2; k < 32; ++k) if ((a.step[k] > a.step[k - 1]) != (a.step[k - 1] > a.step[k - 2])) ++turns;
                if (turns < 5) ++dull;
            }
        }
        CHECK (kinds.size() == 30 && dull == 0, "New All, 30 times: %d different patterns, %d of them plain staircases", (int) kinds.size(), dull);
        for (int note : { 60, 57 })
        {
            Params p; p.chance = 1.0f; p.time = -3.0f;
            Player pl (p, note);
            std::set<int> values;
            for (int i = 0; i < 24; ++i) { pl.run (p, 1.0 / 16.3516); values.insert ((int) (40.0f * pl.e.patternView().value)); }
            CHECK (values.size() >= 10, "Chance at full on note %d: %d different values in 24 steps", note, (int) values.size());
        }
    }
    // At audio speed Smooth is a filter: the higher, the duller
    {
        double was = 1.0e9;
        bool duller = true;
        for (float sm : { 0.0f, 0.3f, 0.6f, 1.0f })
        {
            DeltaSigma d;
            Vec v;
            const float hzNow = 750.0f, step_ = 1.0f / 192000.0f;
            const float g1 = std::tan (3.14159265f * std::min (16000.0f, hzNow * std::exp2 (5.0f - 8.0f * sm)) * step_), g2 = 6.2832f * 3000.0f * step_;
            for (int i = 0; i < 40000 * 4; ++i)
            {
                const bool c = i % 256 == 0;
                if (c) d.clock (0.4, 0.0f, sm, true);
                const float y = d.tick (1.0f / 256.0f, c, 1.0f, sm, 1.0f, g1, g2);
                if (i % 4 == 0) v.push_back (y - 0.5f);
            }
            const auto s = spectrum (v);
            const double high = total (s, 375.0) / total (s, 5.0);
            duller = duller && high < was;
            was = high;
        }
        CHECK (duller && was < 0.02, "Smooth at audio speed: a low-pass (%.4f of the energy left above 375 Hz)", was);
    }
    // Skew Mod: moves the peak with the steps, never the speed
    {
        Params p = drone();
        p.time = -5.0f; p.keysTrig = false; p.ufgShape = 0.0f; p.skewMod = 1.0f; p.skew = 0.0f;
        p.oscLevel = 0.0f; p.ufgLevel = 0.5f;
        Player pl (p, -1, 48000.0, 32);
        std::vector<double> starts;
        int was = 0; double t = 0.0;
        for (int i = 0; i < 6000; ++i) { pl.run (p, 32.0 / 48000.0); t += 32.0 / 48000.0; const int k = pl.e.patternView().now; if (k != was) { starts.push_back (t); was = k; } }
        double off = 0.0;
        for (size_t i = 1; i < starts.size(); ++i) off = std::max (off, std::fabs (starts[i] - starts[i - 1] - 32.0 / 130.8128));
        CHECK (starts.size() >= 15 && off < 0.0015, "Skew Mod leaves the speed alone (%.4f s, %d cycles)", off, (int) starts.size());
        Params q = p; q.skewMod = 0.0f;
        const auto a = play (p, -1, 1.0), b = play (q, -1, 1.0);
        double d = 0.0; for (size_t i = 0; i < a.l.size(); ++i) d = std::max (d, (double) std::fabs (a.l[i] - b.l[i]));
        CHECK (d > 0.05, "Skew Mod changes the UFG's shape (%.3f)", d);
    }
    // Q-Trig: every new scale note starts a resting one-shot UFG; not without it, nor without a scale; no runaway
    {
        auto fired = [] (bool on, int system)
        {
            Params p = drone();
            p.ufgMode = UfgOneShot; p.time = 0.0f; p.keysTrig = false; p.qTrig = on; p.scaleSystem = system; p.scale = 10;
            Player pl (p, 48, 48000.0, 32);
            pl.run (p, 0.1);
            int k = 0;
            for (int i = 0; i < 12; ++i)
            {
                p.freq = (float) (i + 1);
                bool ran = false;
                for (int b = 0; b < 100; ++b) { pl.run (p, 32.0 / 48000.0); ran = ran || pl.e.ufgPhase() >= 0.0f; }
                if (ran) ++k;
            }
            return k;
        };
        CHECK (fired (true, 1) == 12 && fired (false, 1) == 0 && fired (true, 0) == 0, "Q-Trig: %d of 12 notes trigger", fired (true, 1));
        Params p = drone();
        p.qTrig = true; p.scaleSystem = 1; p.scale = 10; p.pitchAmt = 1.0f; p.smooth = 1.0f; p.time = -6.0f; p.keysTrig = false;
        Player pl (p, 40, 48000.0, 64);
        int moves = 0, was = 0;
        for (int i = 0; i < 7500; ++i) { pl.run (p, 64.0 / 48000.0); const int k = pl.e.patternView().now; if (k != was) ++moves; was = k; }
        CHECK (moves >= 5 && moves <= 21, "gliding pattern, Q-Trig and a scale together keep a sensible pace (%d steps in 10 s)", moves);
    }
    // Steps on the shaping controls do not click: compared with the brightest steady sound among them
    {
        Params p = shaped (7.0f, 0.0f, 0.0f, 0.0f);
        p.time = -2.0f; p.keysTrig = false; p.volume = -6.0f;            // 33 steps a second
        double steady = 0.0;
        for (float at : { 0.0f, 0.25f, 0.5f }) { Params q = p; q.shift = 0.4f * at; q.depth = at; q.shape = 0.4f * at; const auto s = play (q, 45, 0.5); steady = std::max ({ steady, step (s.l), step (s.r) }); }
        p.shiftAmt = 0.46f; p.depthAmt = 0.72f; p.shapeAmt = 0.46f; p.shiftSrc = p.depthSrc = p.shapeSrc = SrcDeltaSigma; p.time = -5.0f;
        const auto s = play (p, 45, 3.0);
        CHECK (std::max (step (s.l), step (s.r)) < 2.0 * steady, "pattern steps on Shift, Depth and Shape: biggest step %.4f (%.4f)", std::max (step (s.l), step (s.r)), steady);
    }
    std::printf ("pattern: fig. 9.6, Length, Chance, Smooth, New Step, New All, 1024 x Undo, keys, Skew Mod, Q-Trig, pitch on the scale\n");
}

static void testStretch()
{
    CHECK (stretchOf (1.0f) == 1.0f && stretchOf (6.0f) == 6.0f && std::fabs (stretchOf (2.55f) - 2.5f) < 0.02f && std::fabs (stretchOf (2.75f) - 2.75f) < 1.0e-4f, "Stretch settles near whole and half values");
    float was = 0.0f; bool rises = true;
    for (float k = 1.0f; k <= 6.0f; k += 0.01f) { rises = rises && stretchOf (k) >= was; was = stretchOf (k); }
    CHECK (rises, "Stretch never turns back");
    // Fig. 5.2: at every Stretch and every harmonic up to 26 times the fundamental, the tone is where the dot is
    const double f = hz (45);
    int dots = 0, wrong = 0;
    for (float st = 1.0f; st <= 6.0f; st += 0.5f)
        for (int n = 0; 1.0 + st * n <= 26.0; ++n)
        {
            Params p = drone();
            p.stretch = st;
            p.shift = n == 0 ? 0.0f : (float) ((-8.0 + std::sqrt (64.0 + 68.0 * n)) / 34.0) + 1.0e-6f;
            const auto s = spectrum (play (p, 45, 0.7).l);
            ++dots;
            if (around (s, f * (1.0 + (double) st * n), 48000.0, 6) < 0.9999 * total (s)) { ++wrong; std::printf ("  stretch %.1f, harmonic %d: only %.4f where it should be\n", st, n + 1, around (s, f * (1.0 + (double) st * n)) / total (s)); }
        }
    CHECK (dots == 113 && wrong == 0, "fig. 5.2: %d of %d dots wrong", wrong, dots);
    // No effect without Shift or Shape, whatever Depth does; at 2x only odd harmonics; the fundamental stays
    {
        Params p = shaped (7.0f, 0.0f, 0.8f, 0.0f), q = p;
        q.stretch = 3.3f;
        const auto a = play (p, 57, 0.5), b = play (q, 57, 0.5);
        CHECK (a.l == b.l && a.r == b.r, "without Shift or Shape, Stretch changes nothing");
        p = drone(); p.shift = 0.25f; p.shape = 0.5f; p.depth = 0.0f; p.stretch = 2.0f;
        const auto s = spectrum (play (p, 57, 0.8).l);
        double odd = 0.0; for (int n = 1; n < 80; n += 2) odd += around (s, 220.0 * n);
        CHECK (odd > 0.9999 * total (s) && around (s, 220.0) > 1.0e-3 * total (s), "2x: only odd harmonics (%.5f)", odd / total (s));
        p.shift = 0.0f; p.shape = 0.12f;
        double lo = 1.0e30, hi = 0.0;
        for (float st : { 1.0f, 1.3f, 2.0f, 3.7f, 6.0f }) { p.stretch = st; const auto t = spectrum (play (p, 57, 0.8).l); lo = std::min (lo, around (t, 220.0)); hi = std::max (hi, around (t, 220.0)); }
        CHECK (hi / lo < 4.0, "the fundamental stays while the harmonics move (%.1f dB)", 10.0 * std::log10 (hi / lo));
    }
    // Turned up and back, the sound is the one from before: the harmonics line up again
    {
        Params p = drone(); p.shift = 0.3f; p.shape = 0.3f;
        Player a (p, 45), b (p, 45);
        a.run (p, 0.5); b.run (p, 0.5);
        double worst = 0.0;
        Params q = p;
        for (int i = 0; i <= 100; ++i) { q.stretch = 1.0f + 2.5f * std::sin (0.0314159265f * (float) i); const auto s = b.run (q, 0.01); a.run (p, 0.01); worst = std::max ({ worst, step (s.l), step (s.r) }); }
        a.run (p, 0.6); b.run (p, 0.6);
        const auto x = a.run (p, 0.3), y = b.run (p, 0.3);
        double d = 0.0, still = step (x.l); for (size_t i = 0; i < x.l.size(); ++i) d = std::max (d, (double) std::fabs (x.l[i] - y.l[i]));
        CHECK (d < 0.002, "Stretch up and back again: difference %.5f", d);
        CHECK (worst < 4.0 * still, "sweeping Stretch does not click (%.4f, still %.4f)", worst, still);
    }
    // Aliasing, stretched
    double alias = -200.0;
    for (int note : { 45, 69, 81 }) for (float st : { 2.0f, 3.0f, 6.0f }) for (float m : { 6.0f, 7.0f }) for (float sh : { 0.0f, 0.5f })
    {
        Params p = shaped (m, sh, 0.4f, 0.6f);
        p.stretch = st;
        alias = std::max (alias, offGrid (play (p, note, 0.8).l, hz (note)));
    }
    CHECK (alias < -60.0, "Stretch: aliasing %.0f dB", alias);
    std::printf ("stretch: all %d dots of fig. 5.2; the fundamental stays; back at 1x the sound returns; aliasing %.0f dB\n", dots, alias);
}

static void testDamped()
{
    // Synced by a UFG on the Root: the OSC at 'ratio' of it. When it locks, everything lies on multiples of UFG / 2.
    auto synced = [] (double ratio, float damped)
    {
        Params p = drone();
        p.rootSend = SendUfg; p.time = 0.0f; p.damped = damped; p.keysTrig = false; p.ufgShape = 2.0f;
        p.freq = (float) (12.0 + 12.0 * std::log2 (ratio));              // Freq counts from note 48 here; the UFG plays note 60
        return p;
    };
    double leastFree = 0.0, worstLock = -200.0;
    for (double ratio : { 0.47, 1.04, 1.46, 2.05 })
    {
        const double base = hz (60) * 0.5;
        const auto free = play (synced (ratio, 0.0f), 60, 0.8, 1.0).l;
        leastFree = std::min (leastFree, offGrid (free, base));
        for (float d : { 0.1f, 0.25f, 0.5f, 1.0f }) worstLock = std::max (worstLock, offGrid (play (synced (ratio, d), 60, 0.8, 1.0).l, base));
    }
    CHECK (leastFree > -7.0 && worstLock < -40.0, "damped sync locks to 1/2, 1/1, 3/2 and 2/1 from 10%% up: off the lock %.0f dB (free: %.1f dB)", worstLock, leastFree);
    // Subharmonic lock: 0.52 is pulled to exactly half the UFG at a low setting; at full it restarts every cycle
    {
        const auto s = spectrum (play (synced (0.52, 0.1f), 60, 0.8, 1.0).l);
        CHECK (around (s, 0.5 * hz (60)) > 0.2 * total (s), "at 10%% an OSC near half speed sounds the octave below the UFG");
        for (double ratio : { 0.7, 1.31, 2.4, 3.77, 6.6 })
        {
            const double off = offGrid (play (synced (ratio, 1.0f), 60, 0.8, 1.0).l, hz (60));
            CHECK (off < -55.0, "at 100%% (hard sync, OSC at %.2f) everything is on the UFG's pitch: %.0f dB", ratio, off);
        }
    }
    // Pulsar aliasing, higher up
    double alias = -200.0;
    for (int note : { 48, 60, 72 }) for (double ratio : { 1.37, 3.21, 7.3 }) for (float form : { 0.0f, 1.0f, 2.0f, 3.0f })
    {
        Params p = synced (ratio, 1.0f);
        p.ufgShape = form; p.depth = 0.4f; p.shape = 0.2f;
        p.rootSend = SendBoth; p.freq = (float) (12.0 * std::log2 (ratio));
        alias = std::max (alias, offGrid (play (p, note, 0.8, 1.0).l, hz (note)));
    }
    CHECK (alias < -50.0, "pulsar aliasing %.0f dB", alias);
    // The UFG opens and closes the OSC: fully at 100%, in part below; the Mod and the UFG's own level are left alone
    {
        Params p = drone();
        p.time = -6.0f; p.keysTrig = false; p.ufgShape = 2.0f; p.damped = 1.0f; p.rootSend = SendOsc;
        Player pl (p, 69);
        pl.e.startPlayback();
        const auto s = pl.run (p, 1.0);
        const size_t cycle = (size_t) (48000.0 / 2.0439);
        const double shut = rms (s.l, cycle - 300, cycle + 300), open = rms (s.l, cycle / 2 - 300, cycle / 2 + 300);
        CHECK (dB (shut / open) < -40.0, "100%%: closed between the UFG's cycles (%.0f dB)", dB (shut / open));
        p.damped = 0.5f;
        Player h (p, 69);
        h.e.startPlayback();
        const auto t = h.run (p, 1.0);
        CHECK (std::fabs (dB (rms (t.l, cycle - 300, cycle + 300) / rms (t.l, cycle / 2 - 300, cycle / 2 + 300)) + 6.0) < 0.5, "50%%: half closed");
    }
    // One-shot with keys: a plucked note, silent at rest although the key is held; retriggering does not click
    {
        Params p;
        p.damped = 1.0f; p.ufgMode = UfgOneShot; p.time = -5.0f; p.skew = 0.1f; p.volume = 0.0f;
        Player pl (p, 57);
        const auto s = pl.run (p, 1.0);
        CHECK (rms (s.l, 1000, 5000) > 0.1 && peak (Vec (s.l.end() - 9600, s.l.end())) < 1.0e-4, "one-shot: a pluck, then silence");
        Params st = p; st.damped = 0.0f;
        const double steady = step (play (st, 57, 0.3).l);
        double worst = 0.0;
        for (int i = 0; i < 30; ++i) { pl.e.noteOn (57, 1.0f); const auto a = pl.run (p, 0.031 + 0.0017 * i); worst = std::max ({ worst, step (a.l), step (a.r) }); }
        CHECK (worst < 3.0 * steady, "retriggered plucks: biggest step %.4f (a steady tone %.4f)", worst, steady);
    }
    std::printf ("damped / pulsar: locks to 1/2, 1/1, 3/2, 2/1 from 10%% (%.0f dB); hard sync at full; aliasing %.0f dB; gates fully\n", worstLock, alias);
}

// ------------------------------------------------------------------------------------------------ milestone 3

// The finest grid f / d (d = 1 .. 8) that holds all but a thousandth of the power, or 0.
static int gridOf (const Vec& v, double f)
{
    const auto s = spectrum (v, 65536);
    const double all = total (s, 15.0, 22000.0);
    for (int d = 1; d <= 8; ++d)
    {
        double on = 0.0;
        for (double h = f / d; h < 20000.0; h += f / d) on += around (s, h, 48000.0, 5);
        if (on > 0.999 * all) return d;
    }
    return 0;
}
// Where the power lies, in multiples of f: its middle and its spread.
static std::pair<double, double> middle (const Vec& v, double f, int most = 100)
{
    const auto s = spectrum (v);
    double a = 0.0, m = 0.0, q = 0.0;
    for (int n = 1; n < most && n * f < 20000.0; ++n) { const double p = around (s, n * f); a += p; m += n * p; q += (double) n * n * p; }
    m /= a;
    return { m, std::sqrt (std::max (0.0, q / a - m * m)) };
}
static double apart (const Stereo& a, const Stereo& b)
{
    double d = 0.0;
    for (size_t i = 0; i < std::min (a.l.size(), b.l.size()); ++i) d = std::max ({ d, (double) std::fabs (a.l[i] - b.l[i]), (double) std::fabs (a.r[i] - b.r[i]) });
    return d;
}

static void testNewPositions()
{
    const double f = 110.0;                                              // note 45
    // FMNT. Depth: from one harmonic to a broad band around the one Shift is on; both sides stay equally loud
    {
        double was = -1.0, centre = 0.0, uneven = 0.0;
        bool wider = true;
        for (float d : { 0.0f, 0.2f, 0.4f, 0.7f, 1.0f })
        {
            const auto o = play (shaped (0, 0.4f, d, 0), 45, 0.8);
            const auto m = middle (o.l, f);
            wider = wider && m.second > was;
            was = m.second;
            if (d == 0.4f) centre = m.first;
            uneven = std::max (uneven, std::fabs (dB (rms (o.l) / rms (o.r))));
            const auto low = play (shaped (0, 0, d, 0), 45, 0.8);
            uneven = std::max (uneven, std::fabs (dB (rms (low.l) / rms (low.r))));
            CHECK (offGrid (o.l, f) < -70.0, "FMNT Depth %.1f stays on the harmonics", d);
        }
        CHECK (wider && was > 3.0 && std::fabs (centre - 7.0) < 0.4, "FMNT: Depth widens the band (to %.1f harmonics) around the seventh (%.2f)", was, centre);
        CHECK (uneven < 3.5, "FMNT: left and right within %.1f dB", uneven);
        double at = 0.0;
        bool climbs = true;
        for (float sh : { 0.0f, 0.2f, 0.4f, 0.6f, 0.8f }) { const double m = middle (play (shaped (0, sh, 0.35f, 0), 45, 0.8).l, f).first; climbs = climbs && m > at; at = m; }
        CHECK (climbs, "FMNT: Shift moves the formant up");
        // Shape: first half a sigmoid (odd harmonics), then the pitch falls below the note
        const auto half = spectrum (play (shaped (0, 0, 0, 0.5f), 45, 0.8).l);
        CHECK (around (half, 3 * f) > 0.03 * total (half) && around (half, 2 * f) < 1.0e-6 * total (half), "FMNT: Shape at half adds odd harmonics");
        const int a = gridOf (play (shaped (0, 0, 0.4f, 0.5f), 45, 1.6).l, f), b = gridOf (play (shaped (0, 0, 0.4f, 0.75f), 45, 1.6).l, f), c = gridOf (play (shaped (0, 0, 0.4f, 1.0f), 45, 1.6).l, f);
        CHECK (a == 1 && b > 1 && c > b, "FMNT: past half, Shape drops to 1/%d, then 1/%d of the note", b, c);
        std::printf ("FMNT: a band up to %.1f harmonics wide round Shift's harmonic; Shape at 50, 75, 100%%: the note, its 1/%d, its 1/%d\n", was, b, c);
    }
    // FBPM2: harmonics upward at first, then the loop latches to subharmonics, chosen by Depth and Shift together
    {
        CHECK (gridOf (play (shaped (1, 0.4f, 0.3f, 0), 45, 1.6).l, f) == 1, "FBPM2: a little Depth only adds harmonics");
        std::set<int> found;
        for (float sh : { 0.4f, 0.6f, 0.8f }) for (float d : { 0.5f, 0.6f, 0.7f, 0.8f, 1.0f }) found.insert (gridOf (play (shaped (1, sh, d, 0), 45, 1.6).l, f));
        CHECK (found.count (2) && found.count (3) && found.count (4) + found.count (5) + found.count (6) > 0, "FBPM2: latches to several subharmonics (%d kinds)", (int) found.size());
        const auto low = spectrum (play (shaped (1, 0.8f, 0.6f, 0), 45, 0.8).l);
        CHECK (around (low, 0.5 * f) > 0.1 * total (low), "FBPM2: an octave below the note");
        std::string list;
        for (int d : found) if (d > 1) list += " 1/" + std::to_string (d);
        std::printf ("FBPM2: latches to%s of the note\n", list.c_str());
    }
    // 2OP2: Depth as in 2OP; Shift a sigmoid, then a spike that leaves the middle; brightness follows the level
    {
        CHECK (apart (play (shaped (2, 0, 0.6f, 0), 45, 0.4), play (shaped (6, 0, 0.6f, 0), 45, 0.4)) == 0.0, "2OP2 with only Depth up is 2OP");
        CHECK (apart (play (shaped (2, 0, 0.3f, 0.4f), 45, 0.4), play (shaped (6, 0, 0.3f, 0.4f), 45, 0.4)) == 0.0, "... and Shape is the same fold");
        auto duty = [] (const Vec& v) { int k = 0; for (float x : v) if (x > 0.0f) ++k; return (double) k / (double) v.size(); };
        const auto sq = play (shaped (2, 0.5f, 0, 0), 45, 0.8).l;
        const auto s = spectrum (sq);
        CHECK (around (s, 3 * f) > 0.05 * total (s) && around (s, 2 * f) < 1.0e-6 * total (s) && std::fabs (duty (sq) - 0.5) < 0.01, "2OP2: Shift at half is square-like");
        double was = 0.5;
        bool narrower = true;
        for (float sh : { 0.65f, 0.8f, 1.0f }) { const double d = duty (play (shaped (2, sh, 0, 0), 45, 0.8).l); narrower = narrower && d < was; was = d; }
        CHECK (narrower && was < 0.25, "2OP2: past half the pulse gets narrow (%.2f)", was);
        Params p = shaped (2, 0.5f, 0, 0);
        p.ufgMode = UfgOneShot; p.keysTrig = false; p.damped = 0.7f;     // the UFG rests at 0: the level is 30%
        CHECK (middle (play (p, 45, 0.8).l, f).second < 0.6 * middle (sq, f).second, "2OP2: duller when quieter");
    }
    // XPM2: no harmonics and no fold of its own; Depth alone leaves the Mod alone; Shape is the way back; Shift dulls
    {
        CHECK (apart (play (shaped (3, 0.8f, 0, 0.8f), 45, 0.4), play (shaped (3, 0, 0, 0), 45, 0.4)) < 1.0e-6, "XPM2: Shift and Shape do nothing without Depth");
        auto modOf = [&] (float sh) { Params p = shaped (3, 0, 0.5f, sh); p.oscLevel = 0.0f; p.modLevel = 1.0f; const auto s = spectrum (play (p, 45, 0.8).l); return 1.0 - around (s, 2 * f) / total (s); };
        CHECK (modOf (0.0f) < 1.0e-6 && modOf (0.6f) > 0.02, "XPM2: Shape lets the OSC move the Mod");
        double was = 1.0e9;
        bool duller = true;
        for (float sh : { 0.0f, 0.5f, 1.0f }) { const double m = middle (play (shaped (3, sh, 0.6f, 0), 45, 0.8).l, f).second; duller = duller && m <= was; was = m; }
        CHECK (duller, "XPM2: Shift is the damping of Depth");
    }
    // Asym: sidebands on one side only, which one is Asym Side's or the sign of a modulated Depth's choice
    {
        const double carrier = hz (81);
        auto sides = [&] (float depth, int side, float amount)
        {
            Params p = shaped (4, 0, depth, 0);
            p.harmonic = knobFor (0.131); p.asymSide = side;
            p.depthAmt = amount; p.depthSrc = SrcUfg; p.ufgMode = UfgOneShot; p.ufgType = TrigSustainSync; p.time = 0.0f;      // the UFG stays at 1
            const auto s = spectrum (play (p, 81, 0.8).l);
            return 10.0 * std::log10 (total (s, 20.0, carrier - 30.0) / total (s, carrier + 30.0));
        };
        double least = 1.0e9;
        for (float d : { 0.2f, 0.5f, 0.8f }) least = std::min ({ least, -sides (d, 1, 0.0f), sides (d, 0, 0.0f) });
        CHECK (least > 60.0, "Asym: the other side is %.0f dB down", least);
        CHECK (sides (0.0f, 1, -0.7f) > 60.0 && sides (0.0f, 0, -0.7f) < -60.0, "Asym: a Depth modulated below zero changes sides");
        const auto full = play (shaped (4, 1, 0, 0), 45, 0.8);
        CHECK (middle (full.l, f).first < 7.0, "Asym: Shift is scaled back (harmonic %.1f)", middle (full.l, f).first);
        std::printf ("Asym: sidebands above or below only, the other side %.0f dB down\n", least);
        // turning the switch does not click
        Params p = shaped (4, 0, 0.5f, 0);
        Player pl (p, 45);
        pl.run (p, 0.3);
        double steady = 0.0, worst = 0.0;
        for (int sd : { 0, 1 }) { Params q = p; q.asymSide = sd; steady = std::max (steady, step (play (q, 45, 0.4).l)); }
        for (int i = 0; i < 20; ++i) { p.asymSide = i & 1; const auto a = pl.run (p, 0.043 + 0.001 * i); worst = std::max ({ worst, step (a.l), step (a.r) }); }
        CHECK (worst < 2.0 * steady, "Asym Side: biggest step %.4f (%.4f)", worst, steady);
    }
    // Aliasing at first-load Quality
    double alias = -200.0;
    for (int note : { 45, 69, 81 })
        for (auto k : { std::array<float, 4> { 0, 0.4f, 1, 0 }, { 0, 0.3f, 0.7f, 0.5f }, { 2, 0.5f, 0, 0 }, { 2, 1, 0, 0 }, { 2, 0.4f, 0.4f, 0.4f }, { 3, 0, 1, 0 }, { 4, 0, 1, 0 }, { 4, 1, 0.6f, 1 }, { 1, 0.5f, 0.2f, 0.5f } })
            alias = std::max (alias, offGrid (play (shaped (k[0], k[1], k[2], k[3]), note, 0.8).l, hz (note)));
    CHECK (alias < -55.0, "the new positions: aliasing %.0f dB", alias);
    std::printf ("aliasing, FMNT to Asym, notes 110 to 880 Hz, worst case: %.0f dB at 4x\n", alias);
}

static void testRing()
{
    // 0 and 8 are the same place, whatever else is up
    for (float d : { 0.3f, 0.8f }) CHECK (apart (play (shaped (0, 0.3f, d, 0.7f), 45, 0.4), play (shaped (8, 0.3f, d, 0.7f), 45, 0.4)) == 0.0, "Morph 0 is Morph 8");
    CHECK (onRing (8.0f) == 0.0f && onRing (-1.0f) == 7.0f && onRing (15.0f) == 7.0f && onRing (6.5f) == 6.5f && onRing (-1.0e-9f) < 8.0f, "onRing");
    // Neighbouring settings are close all the way round
    {
        const double f = 220.0;
        auto spec = [&] (float m)
        {
            const auto s = spectrum (play (shaped (m, 0.1f, 0.3f, 0.1f), 57, 0.8).l);
            std::vector<double> h;
            const double t = total (s);
            for (int n = 1; n < 24; ++n) h.push_back (std::sqrt (around (s, n * f) / t));
            return h;
        };
        double worst = 0.0;
        float where = 0.0f;
        auto was = spec (0.0f);
        for (int i = 1; i <= 80; ++i)
        {
            const auto now = spec (0.1f * (float) i);
            double d = 0.0;
            for (size_t k = 0; k < now.size(); ++k) d += (now[k] - was[k]) * (now[k] - was[k]);
            if (std::sqrt (d) > worst) { worst = std::sqrt (d); where = 0.1f * (float) i; }
            was = now;
        }
        CHECK (worst < 0.35, "once round the ring in 80 steps: the biggest change is %.2f, at %.1f", worst, where);
    }
    // No clicks: Morph thrown from place to place, swept across the top both ways, and turned by the UFG and the patterns
    {
        Params p = shaped (7, 0.1f, 0.25f, 0.1f);
        double steady = 0.0;
        for (float m = 0.0f; m < 8.0f; m += 0.5f) { Params q = p; q.morph = m; const auto a = play (q, 45, 0.2); steady = std::max ({ steady, step (a.l), step (a.r) }); }
        Player pl (p, 45);
        pl.run (p, 0.3);
        std::mt19937 g (21u);
        double thrown = 0.0, swept = 0.0, turned[2] = {};
        for (int i = 0; i < 80; ++i) { p.morph = (float) (g() % 17u) * 0.5f; const auto a = pl.run (p, 0.04); thrown = std::max ({ thrown, step (a.l), step (a.r) }); }
        for (int i = 0; i < 400; ++i) { p.morph = onRing (7.0f + 2.0f * std::sin (0.05f * (float) i)); const auto a = pl.run (p, 0.01); swept = std::max ({ swept, step (a.l), step (a.r) }); }
        for (int src : { 0, 1 })
        {
            p.morph = 7.0f; p.morphAmt = src ? 0.9f : 1.0f; p.morphSrc = src; p.time = -5.0f; p.ufgShape = 0.0f;       // 4 Hz: 16 positions in a quarter of a second
            const auto a = pl.run (p, 2.0);
            turned[src] = std::max (step (a.l), step (a.r));
        }
        CHECK (thrown < 2.0 * steady && swept < 1.6 * steady && turned[0] < 2.0 * steady && turned[1] < 2.0 * steady, "Morph thrown %.4f, swept over the top %.4f, turned by the UFG %.4f, by a pattern %.4f (steady %.4f)", thrown, swept, turned[0], turned[1], steady);
    }
    // From FBPM to FBPM2 the short way goes over FMNT, never past Asym
    {
        Params p = shaped (7.5f, 0, 0.2f, 0);
        Player pl (p, 45, 48000.0, 16);
        pl.run (p, 0.2);
        p.morph = 0.7f;
        bool shortWay = true;
        for (int i = 0; i < 200; ++i) { pl.run (p, 16.0 / 48000.0); const float m = pl.e.morphNow(); shortWay = shortWay && (m >= 7.4f || m <= 0.8f); }
        CHECK (shortWay && std::fabs (pl.e.morphNow() - 0.7f) < 0.01f, "the short way round");
    }
    // Stretch: no effect where neither harmonics nor a fold is up; at 2x a fold has only odd harmonics
    {
        int touched = 0;
        for (float m = 0.0f; m < 8.0f; m += 1.0f)
        {
            const bool own = m >= 1.0f && m <= 3.0f;                     // here Shift is no harmonic shift; at XPM2 and FMNT Shape is no fold
            Params p = shaped (m, own ? 0.4f : 0.0f, 0.5f, m == 0.0f || m == 3.0f ? 0.6f : 0.0f), q = p;
            q.stretch = 3.3f;
            if (apart (play (p, 45, 0.3), play (q, 45, 0.3)) != 0.0) ++touched;
        }
        CHECK (touched == 0, "Stretch changes %d positions where nothing is up to stretch", touched);
        for (float m : { 1.0f, 2.0f, 4.0f })
        {
            Params p = shaped (m, 0, 0, 0.7f);
            p.stretch = 2.0f;
            const auto s = spectrum (play (p, 45, 0.8).l);
            double odd = 0.0;
            for (int n = 1; n < 150; n += 2) odd += around (s, 110.0 * n, 48000.0, 5);
            CHECK (odd > 0.9999 * total (s), "position %.0f folded at 2x: only odd harmonics (%.5f)", m, odd / total (s));
        }
    }
    // What the panel is told: a control that is said to do nothing really does nothing
    {
        int wrong = 0;
        for (float m = 0.0f; m < 8.0f; m += 0.5f)
        {
            const auto u = usesAt (m, false);
            Params p = shaped (m, 0.3f, 0.4f, 0.4f), q = p;
            q.harmonic = 0.6f;
            if ((apart (play (p, 45, 0.2), play (q, 45, 0.2)) > 1.0e-6) != u.mod) { ++wrong; std::printf ("  Mod at %.1f\n", m); }
            q = p; q.asymSide = 0;
            if ((apart (play (p, 45, 0.2), play (q, 45, 0.2)) > 1.0e-6) != u.side) { ++wrong; std::printf ("  Asym Side at %.1f\n", m); }
            Params a = shaped (m, 0.3f, 0, 0), b = a;
            b.stretch = 2.6f;
            if ((apart (play (a, 45, 0.2), play (b, 45, 0.2)) > 1.0e-6) != u.harmonics) { ++wrong; std::printf ("  harmonics at %.1f\n", m); }
            a = shaped (m, 0, 0, 0.4f); b = a; b.stretch = 2.6f;
            if ((apart (play (a, 45, 0.2), play (b, 45, 0.2)) > 1.0e-6) != u.fold) { ++wrong; std::printf ("  fold at %.1f\n", m); }
        }
        CHECK (wrong == 0, "%d of 64 answers about what a position uses are wrong", wrong);
    }
    std::printf ("ring: 0 joins 8, even all the way round, no clicks, the short way over the top; Stretch only where there is something to stretch\n");
}

// Loudness as ITU-R BS.1770 has it (K-weighting, 400 ms blocks, both gates).
static double loudness (const Stereo& s)
{
    struct K
    {
        double z[2][2] = {};
        double next (double x)
        {
            static const double b[2][3] = { { 1.53512485958697, -2.69169618940638, 1.19839281085285 }, { 1.0, -2.0, 1.0 } };
            static const double a[2][2] = { { -1.69065929318241, 0.73248077421585 }, { -1.99004745483398, 0.99007225036621 } };
            for (int i = 0; i < 2; ++i)
            {
                const double y = b[i][0] * x + z[i][0];
                z[i][0] = b[i][1] * x - a[i][0] * y + z[i][1];
                z[i][1] = b[i][2] * x - a[i][1] * y;
                x = y;
            }
            return x;
        }
    } l, r;
    std::vector<double> tenth, block;
    double sum = 0.0;
    for (size_t i = 0; i < s.l.size(); ++i)
    {
        const double x = l.next (s.l[i]), y = r.next (s.r[i]);
        sum += x * x + y * y;
        if ((i + 1) % 4800 == 0) { tenth.push_back (sum / 4800.0); sum = 0.0; }
    }
    for (size_t i = 3; i < tenth.size(); ++i) block.push_back (0.25 * (tenth[i] + tenth[i - 1] + tenth[i - 2] + tenth[i - 3]));
    auto above = [&] (double gate) { double t = 0.0; int n = 0; for (double x : block) if (x > gate) { t += x; ++n; } return n > 0 ? t / n : 1.0e-12; };
    const double first = above (std::pow (10.0, -6.9309));
    return -0.691 + 10.0 * std::log10 (above (std::max (std::pow (10.0, -6.9309), 0.1 * first)));
}

static void testPresets()
{
    using namespace presets;
    std::set<std::string> names;
    std::set<std::vector<int>> patterns;
    std::set<int> places;
    // the same phrase for all: four octaves of C, three notes each, 2.5 s held and half a second let go
    auto phrase = [] (const Preset& a, int quality, std::vector<double>* each)
    {
        Params p = a.p;
        p.quality = quality;
        Stereo all;
        for (int note : { 36, 48, 60, 72 })
        {
            Player pl (p);
            pl.e.loadPattern (a.pattern);
            pl.e.startPlayback();
            Stereo one;
            for (int k = 0; k < 3; ++k)
            {
                pl.e.noteOn (note, 100.0f / 127.0f);
                auto x = pl.run (p, 2.5);
                pl.e.noteOff (note);
                auto y = pl.run (p, 0.5);
                for (auto* s : { &x, &y }) { one.l.insert (one.l.end(), s->l.begin(), s->l.end()); one.r.insert (one.r.end(), s->r.begin(), s->r.end()); }
            }
            if (each != nullptr) each->push_back (loudness (one));
            all.l.insert (all.l.end(), one.l.begin(), one.l.end()); all.r.insert (all.r.end(), one.r.begin(), one.r.end());
        }
        return all;
    };
    const Preset init = get (0);
    CHECK (std::string (init.name) == "Init" && init.pattern == Pattern(), "Init is first, with the first pattern");
    std::vector<double> initEach;
    const double target = loudness (phrase (init, 1, &initEach));
    std::printf ("  loudness of one phrase against Init (%.1f LUFS):", target);
    double worst = 0.0, worstNote = 0.0, highest = -100.0;
    for (int i = 1; i < kNumPresets; ++i)
    {
        const Preset a = get (i);
        const Params& p = a.p;
        names.insert (a.name);
        patterns.insert (std::vector<int> (a.pattern.step, a.pattern.step + Pattern::kSteps));
        places.insert ((int) std::lround (onRing (p.morph)) & 7);
        const Params d;
        CHECK (p.quality == d.quality && ! p.drone && ! p.trigger && ! p.newStep && ! p.newAll && ! p.undo, "%s: leaves Quality alone, no Drone, no button held", a.name);
        CHECK (a.pattern.length == p.length && a.pattern != init.pattern, "%s: its own pattern, with its Length", a.name);
        const std::pair<float, std::pair<float, float>> ranges[] = {
            { p.morph, { 0, 8 } }, { p.morphAmt, { -1, 1 } }, { p.freq, { -48, 48 } }, { p.pitchAmt, { -1, 1 } }, { p.stretch, { 1, 6 } }, { p.damped, { 0, 1 } },
            { p.shift, { 0, 1 } }, { p.shiftAmt, { -1, 1 } }, { p.depth, { 0, 1 } }, { p.depthAmt, { -1, 1 } }, { p.shape, { 0, 1 } }, { p.shapeAmt, { -1, 1 } },
            { p.harmonic, { -1, 1 } }, { p.order, { 0, 1 } }, { p.detune, { -1, 1 } }, { p.modAmt, { -1, 1 } }, { p.time, { -13, 6 } }, { p.walk, { -1, 1 } },
            { p.skew, { 0, 1 } }, { p.skewMod, { -1, 1 } }, { p.ufgShape, { 0, 3 } }, { p.smooth, { 0, 1 } }, { p.chance, { 0, 1 } }, { p.root, { -84, 84 } },
            { p.rootFine, { 0, 12 } }, { p.glide, { 0, 1 } }, { p.attack, { 0, 1 } }, { p.release, { 0, 1 } }, { p.velocity, { 0, 1 } }, { p.volume, { -60, 6 } } };
        for (const auto& r : ranges) CHECK (r.first >= r.second.first && r.first <= r.second.second, "%s: %.2f is out of range", a.name, r.first);
        std::vector<double> each;
        const auto sound = phrase (a, 1, &each);
        const double off = loudness (sound) - target, top = dB (std::max (peak (sound.l), peak (sound.r)));
        worst = std::max (worst, std::fabs (off));
        highest = std::max (highest, top);
        for (size_t k = 0; k < each.size(); ++k) worstNote = std::max (worstNote, std::fabs (each[k] - initEach[k]));
        std::printf (" %s %+.1f", a.name, off);
        CHECK (std::fabs (off) < 0.5, "%s is %+.2f LU from Init", a.name, off);
        CHECK (top < -1.5, "%s: peak %.1f dBFS stays below the limiter", a.name, top);
        CHECK (rms (sound.l, 0, 48000) > 0.01, "%s sounds within the first second", a.name);
        for (int q : { 0, 2 }) { const double x = loudness (phrase (a, q, nullptr)) - target; CHECK (std::fabs (x) < 1.5, "%s at Quality %d: %+.2f LU", a.name, q, x); }
    }
    std::printf ("\n");
    CHECK (names.size() == kNumPresets - 1 && patterns.size() == kNumPresets - 1 && kNumPresets == 21, "20 presets, all names and patterns different");
    CHECK (places.size() == 8, "all eight Morph positions are used (%d)", (int) places.size());
    CHECK (worstNote < 3.0, "at each C alone a preset is within %.1f LU of Init", worstNote);
    std::printf ("presets: 20 and Init; each within %.2f LU of Init (at every C within %.1f); highest peak %.1f dBFS\n", worst, worstNote, highest);
}

// ------------------------------------------------------------------------------------------------ playing

static void testPlaying()
{
    Params p;
    p.volume = 0.0f;
    {
        Player pl (p);
        CHECK (peak (pl.run (p, 0.5).l) == 0.0, "no note, no drone: silence");
        CHECK (! pl.e.isRunning(), "... and nothing is computed");
        pl.e.noteOn (57, 1.0f);
        const auto on = pl.run (p, 0.5);
        CHECK (rms (on.l, 12000) > 0.2, "a note sounds (%.3f)", rms (on.l, 12000));
        pl.e.noteOff (57);
        const auto off = pl.run (p, 1.2);
        const double t60 = 0.3;
        CHECK (rms (off.l, 0, 2400) > 0.05 && dB (rms (off.l, (size_t) (t60 * 48000), (size_t) (t60 * 48000) + 2400) / rms (on.l, 12000)) < -55.0, "Release: 60 dB in 300 ms");
        CHECK (peak (Vec (off.l.end() - 4800, off.l.end())) < 1.0e-5, "then silence");
    }
    auto level = [&] (float vel, float amount) { Params q = p; q.velocity = amount; Player pl (q, 57, 48000.0, 256, vel); pl.run (q, 0.2); return rms (pl.run (q, 0.4).l); };
    CHECK (std::fabs (dB (level (0.2f, 0.0f) / level (1.0f, 0.0f))) < 0.01 && level (0.2f, 1.0f) < 0.12 * level (1.0f, 1.0f), "Velocity");
    {
        Params q = p;
        q.attack = 0.75f;                                                // 1 s
        Player pl (q, 57);
        const auto v = pl.run (q, 1.2);
        CHECK (std::fabs (rms (v.l, 22800, 25200) / rms (v.l, 50000, 56000) - 0.5) < 0.05, "Attack: half way after half its time");
    }
    // Drone sounds without a note, and stops when it is switched off
    {
        Params q = p;
        q.drone = true;
        Player pl (q);
        pl.run (q, 0.1);
        CHECK (std::fabs (cents (pitchOf (pl.run (q, 1.0).l), hz (48))) < 0.3, "Drone sounds at note 48 before any key");
        q.drone = false;
        pl.run (q, 1.5);
        CHECK (peak (pl.run (q, 0.2).l) < 1.0e-5, "Drone off: silence");
    }
    // The first-load sound: a plain sine at a sensible level
    {
        Params q;
        Player pl (q, 60, 48000.0, 256, 100.0f / 127.0f);
        pl.run (q, 0.3);
        const auto s = pl.run (q, 0.5);
        std::printf ("first load, one note at velocity 100: %.1f dB RMS, peak %.1f dBFS\n", dB (rms (s.l)), dB (peak (s.l)));
        CHECK (dB (rms (s.l)) > -24.0 && dB (peak (s.l)) < -9.0, "first-load level");
    }
}

static void testClicks()
{
    // Notes, retriggers and switches: no step bigger than the wave itself makes
    Params p = shaped (6.0f, 0.1f, 0.3f, 0.1f);
    p.drone = false; p.attack = 0.15f; p.release = 0.3f; p.volume = -6.0f;
    Player ref (p, 45);
    ref.run (p, 0.3);
    const double steady = std::max (step (ref.run (p, 1.0).l), step (ref.run (p, 1.0).r));
    {
        Player pl (p);
        double worst = 0.0;
        for (int i = 0; i < 40; ++i)
        {
            pl.e.noteOn (45, 1.0f);
            auto a = pl.run (p, 0.031 + 0.0007 * i);
            pl.e.noteOff (45);
            auto b = pl.run (p, 0.017 + 0.0031 * i);
            worst = std::max ({ worst, step (a.l), step (a.r), step (b.l), step (b.r) });
        }
        CHECK (worst < 1.6 * steady, "notes on and off: biggest step %.4f, steady tone %.4f", worst, steady);
    }
    {
        Params q = p;
        q.drone = true;
        Player pl (q, 45);
        pl.run (q, 0.3);
        double worst = 0.0;
        for (int i = 0; i < 12; ++i)
        {
            pl.e.startPlayback();
            auto a = pl.run (q, 0.2 + 0.0013 * i);
            worst = std::max ({ worst, step (a.l), step (a.r) });
        }
        CHECK (worst < 1.6 * steady, "starting playback under a drone: biggest step %.4f (%.4f)", worst, steady);
        // every control thrown from end to end while the drone sounds
        std::mt19937 g (3u);
        double jump = 0.0;
        for (int i = 0; i < 60; ++i)
        {
            Params j = q;
            auto r = [&] { return (float) (g() & 1u); };
            j.shift = 0.15f * r(); j.depth = 0.35f * r(); j.shape = 0.15f * r(); j.morph = 5.0f + 2.0f * r();
            j.oscLevel = r(); j.modLevel = 0.5f * r();
            auto a = pl.run (j, 0.05);
            jump = std::max ({ jump, step (a.l), step (a.r) });
        }
        CHECK (jump < 3.0 * steady, "controls thrown end to end: biggest step %.4f (%.4f)", jump, steady);
        // Quality changed while playing
        double change = 0.0;
        for (int k : { 0, 2, 1, 0, 1, 2 })
        {
            Params j = q; j.quality = k;
            auto a = pl.run (j, 0.15);
            change = std::max ({ change, step (a.l), step (a.r) });
            CHECK (rms (a.l, 5000) > 0.5 * rms (ref.run (p, 0.1).l), "Quality %d sounds after the change", k);
        }
        CHECK (change < 1.6 * steady, "Quality changes: biggest step %.4f (%.4f)", change, steady);
    }
    std::printf ("no clicks: notes, playback start, controls thrown end to end, Quality changes\n");
}

static void testRepeatable()
{
    auto busy = []
    {
        Params p = shaped (5.3f, 0.2f, 0.9f, 0.4f);                      // XPM, near chaos: any difference would grow
        p.drone = false; p.walk = 0.8f; p.time = -5.0f; p.depthAmt = 0.4f; p.detune = 0.5f; p.release = 0.6f;
        p.chance = 0.5f; p.smooth = 0.4f; p.pitchAmt = 0.4f; p.shapeAmt = 0.4f; p.shapeSrc = SrcDeltaSigma; p.skewMod = 0.5f;
        p.damped = 0.3f; p.stretch = 1.7f; p.qTrig = true; p.scaleSystem = 1; p.scale = 7;
        return p;
    };
    const Params p = busy();
    auto bounce = [&] (Player& pl)
    {
        pl.e.startPlayback();
        Stereo all;
        for (int n : { 45, 52, 49, 57 })
        {
            pl.e.noteOn (n, 0.8f);
            auto a = pl.run (p, 0.8);
            pl.e.noteOff (n);
            auto b = pl.run (p, 0.3);
            for (auto* s : { &a, &b }) { all.l.insert (all.l.end(), s->l.begin(), s->l.end()); all.r.insert (all.r.end(), s->r.begin(), s->r.end()); }
        }
        return all;
    };
    auto far = [] (const Stereo& a, const Stereo& b)
    {
        double d = 0.0;
        for (size_t i = 0; i < std::min (a.l.size(), b.l.size()); ++i) d = std::max (d, (double) std::max (std::fabs (a.l[i] - b.l[i]), std::fabs (a.r[i] - b.r[i])));
        return d;
    };
    Player one (p), two (p);
    const auto a = bounce (one);
    CHECK (far (a, bounce (two)) == 0.0, "two instances bounce identically");
    // the same instance again, after playing something else and resting
    one.e.noteOn (70, 1.0f);
    one.run (p, 0.77);
    one.e.noteOff (70);
    one.run (p, 6.0);
    const double again = far (a, bounce (one));
    CHECK (again < 2.0e-5, "a second bounce from the same project: difference %.7f", again);
    // whether the panel is open makes no difference
    Player open (p);
    open.e.setScopeActive (true);
    open.run (p, 0.5);
    const double withPanel = far (a, bounce (open));
    CHECK (withPanel < 2.0e-5, "with the panel open: difference %.7f", withPanel);
    // a drone, started again while it sounds: the same as soon as the limiter has let go of what came before
    Params q = p;
    q.drone = true;
    Player d (q);
    d.e.startPlayback();
    const auto x = d.run (q, 2.0);
    d.run (q, 0.313);
    d.e.startPlayback();
    const auto y = d.run (q, 2.0);
    double late = 0.0;
    for (size_t i = 36000; i < x.l.size(); ++i) late = std::max (late, (double) std::fabs (x.l[i] - y.l[i]));
    CHECK (late < 5.0e-4, "a drone after restarting playback: difference %.6f", late);
    // ... and at the positions with the wildest loops
    for (float m : { 0.4f, 1.2f, 3.1f })
    {
        auto wild = [&] (Player& pl)
        {
            Params w = busy();
            w.morph = m; w.depth = 0.9f; w.shape = 0.8f;
            pl.e.setParams (w);
            pl.e.startPlayback();
            pl.e.noteOn (45, 0.8f);
            auto a1 = pl.run (w, 1.5);
            pl.e.noteOff (45);
            pl.run (w, 5.0);
            return a1;
        };
        Player x1 (p), x2 (p);
        const auto first = wild (x1);
        x2.e.noteOn (61, 1.0f); x2.run (p, 0.7); x2.e.noteOff (61); x2.run (p, 5.0);
        wild (x2);
        const double diff = far (first, wild (x2));
        CHECK (diff < 2.0e-5, "Morph %.1f bounces the same (%.7f)", m, diff);
    }
    std::printf ("repeatable: bounce after bounce the same (largest difference %.1e)\n", std::max (again, withPanel));
}

// ------------------------------------------------------------------------------------------------ safety, CPU

static void testSafety()
{
    // Everything at its worst for a long time
    double loudest = 0.0;
    bool finite = true;
    auto watch = [&] (const Stereo& s)
    {
        for (const Vec* v : { &s.l, &s.r })
            for (float x : *v) { if (! std::isfinite (x)) finite = false; loudest = std::max (loudest, (double) std::fabs (x)); }
    };
    for (int q : { 0, 1, 2 })
        for (float m : { 0.0f, 0.5f, 1.0f, 1.5f, 2.0f, 2.5f, 3.0f, 3.5f, 4.0f, 4.5f, 5.0f, 5.5f, 6.0f, 6.5f, 7.0f, 7.5f })
            for (int note : { 12, 45, 81, 120 })
            {
                const double secs = q == 1 && m == std::floor (m) ? 5.0 : 0.6;
                Params p = shaped (m, 1, 1, 1);
                p.quality = q; p.volume = 6.0f; p.modLevel = 1.0f; p.ufgLevel = 1.0f; p.detune = 1.0f;
                p.shiftAmt = -1.0f; p.depthAmt = -1.0f; p.shapeAmt = -1.0f; p.pitchAmt = 1.0f; p.pitchSrc = SrcUfg; p.modAmt = 1.0f;
                p.time = 3.0f; p.skew = 0.0f;
                watch (play (p, note, secs));
                p.stretch = 6.0f; p.damped = 0.5f; p.chance = 1.0f; p.pitchSrc = p.depthSrc = p.modSrc = SrcDeltaSigma; p.skewMod = 1.0f;
                watch (play (p, note, secs));
            }
    // The loops of FMNT, FBPM2 and XPM2 wide open, for a minute each, and the sound still there at the end
    for (float m : { 0.0f, 1.0f, 3.0f })
        for (float sh : { 0.0f, 0.5f, 1.0f })
        {
            Params p = shaped (m, sh, 1, 1);
            p.volume = 6.0f; p.detune = 0.7f;
            Player pl (p, 40);
            watch (pl.run (p, 59.0));
            const auto end = pl.run (p, 1.0);
            watch (end);
            CHECK (rms (end.l) > 0.02 && rms (end.r) > 0.02, "position %.0f, Shift %.1f: after a minute %.3f, %.3f", m, sh, rms (end.l), rms (end.r));
        }
    // Every control thrown about at random, with notes
    for (double sr : { 44100.0, 96000.0 })
    {
        std::mt19937 g (11u);
        auto r = [&] (float lo, float hi) { return std::uniform_real_distribution<float> (lo, hi) (g); };
        auto n = [&] (int k) { return std::uniform_int_distribution<int> (0, k) (g); };
        Params p;
        Player pl (p, 60, sr);
        for (int i = 0; i < 1500; ++i)
        {
            p.morph = r (0, 8); p.morphAmt = r (-1, 1); p.asymSide = n (1); p.freq = r (-48, 48); p.pitchAmt = r (-1, 1); p.pitchSrc = n (1);
            p.shift = r (0, 1); p.shiftAmt = r (-1, 1); p.depth = r (0, 1); p.depthAmt = r (-1, 1); p.shape = r (0, 1); p.shapeAmt = r (-1, 1);
            p.harmonic = r (-1, 1); p.order = r (0, 1); p.detune = r (-1, 1); p.follows = n (2); p.modAmt = r (-1, 1);
            p.time = r (-13, 6); p.walk = r (-1, 1); p.skew = r (0, 1); p.ufgShape = r (0, 3); p.ufgMode = n (1); p.ufgType = n (3);
            p.keysTrig = n (1) != 0; p.trigger = n (3) == 0; p.root = r (-84, 84); p.rootSteps = n (2); p.rootFine = r (0, 12);
            p.scaleSystem = n (2); p.scale = n (20); p.rootSend = n (3); p.drone = n (3) != 0; p.glide = r (0, 1);
            p.attack = r (0, 1); p.release = r (0, 1); p.velocity = r (0, 1); p.oscLevel = r (0, 1); p.modLevel = r (0, 1);
            p.stretch = r (1, 6); p.damped = r (0, 1); p.qTrig = n (1) != 0; p.skewMod = r (-1, 1);
            p.morphSrc = n (1); p.shiftSrc = n (1); p.depthSrc = n (1); p.shapeSrc = n (1); p.modSrc = n (1);
            p.length = n (14); p.smooth = r (0, 1); p.chance = r (0, 1); p.newStep = n (3) == 0; p.newAll = n (5) == 0; p.undo = n (3) == 0;
            if (n (3) == 0) pl.e.keepPattern (n (1) != 0, n (1) != 0);
            p.ufgLevel = r (0, 1); p.volume = r (-60, 6); if (n (20) == 0) p.quality = n (2);
            if (n (2) == 0) pl.e.noteOn (n (127), r (0, 1));
            if (n (2) == 0) pl.e.noteOff (n (127));
            if (n (30) == 0) pl.e.startPlayback();
            watch (pl.run (p, 0.013));
        }
    }
    CHECK (finite, "always a finite number");
    CHECK (loudest <= (double) Engine::kCeiling + 1.0e-6, "never louder than -1 dBFS (%.2f dBFS)", dB (loudest));
    // Below the ceiling the limiter changes nothing: the first-load sine is exactly as loud as it is set
    Params p = drone();
    const auto a = play (p, 57, 0.5);
    p.volume = -20.0f;
    const auto b = play (p, 57, 0.5);
    CHECK (std::fabs (dB (rms (a.l) / rms (b.l)) - 20.0) < 0.01, "the limiter leaves normal levels alone");
    std::printf ("safety: everything at its extremes, loudest sample %.2f dBFS\n", dB (loudest));
}

static void testCpu()
{
    const double limit[3] = { 6.0, 10.0, 20.0 };
    for (int q = 0; q < 3; ++q)
    {
        double most = 0.0;
        float where = 0.0f;
        for (float m : { 5.5f, 7.5f, 0.5f, 1.5f, 2.5f, 3.5f, 4.5f, 6.5f })
        {
            Params p = shaped (m, 0.6f, 0.7f, 0.6f);
            p.quality = q; p.modLevel = 0.5f; p.ufgLevel = 0.5f; p.order = 0.6f; p.harmonic = 0.3f; p.detune = 0.4f;
            p.shiftAmt = p.depthAmt = p.shapeAmt = p.pitchAmt = p.modAmt = 0.4f; p.pitchSrc = SrcUfg;
            p.morphAmt = 0.25f;                                          // (moves, but stays about here)
            p.time = -2.0f; p.walk = 0.5f; p.scaleSystem = 2; p.rootSend = SendBoth;
            p.stretch = 1.7f; p.damped = 0.6f; p.chance = 0.5f; p.smooth = 0.5f; p.skewMod = 0.4f; p.qTrig = true;
            p.depthSrc = p.pitchSrc = p.modSrc = SrcDeltaSigma;
            Player pl (p, 57);
            double best = 1.0e9;
            for (int k = 0; k < 4; ++k)
            {
                const auto t0 = std::chrono::steady_clock::now();
                pl.run (p, 1.5);
                best = std::min (best, std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count() / 1.5 * 100.0);
            }
            if (best > most) { most = best; where = m; }
        }
        std::printf ("cpu %dx, everything on, 48 kHz, dearest place on the ring (%.1f): %.2f%% of one core (limit %.0f%%)\n", Engine::factorFor (q), where, most, limit[q]);
        CHECK (most < limit[q], "%dx costs %.2f%% at Morph %.1f (limit %.0f%%)", Engine::factorFor (q), most, where, limit[q]);
    }
}

int main()
{
    testSameAsBefore();
    testCentre();
    testPitch();
    testScales();
    testMod();
    testUfg();
    testPositions();
    testModulation();
    testEncoder();
    testPattern();
    testStretch();
    testDamped();
    testNewPositions();
    testRing();
    testPresets();
    testPlaying();
    testClicks();
    testRepeatable();
    testSafety();
    testCpu();
    std::printf ("engine tests: %d checks, %d failed\n", checks, failures);
    return failures == 0 ? 0 : 1;
}
