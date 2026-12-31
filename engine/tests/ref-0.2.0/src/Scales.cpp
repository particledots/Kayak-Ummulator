#include "kayak020/Scales.h"
#include <cmath>
#include <cstdlib>

namespace kayak020::scales
{
namespace
{
    struct Row { const char* name; const char* notes; };

    constexpr Row kTet[kNumScales] = {
        { "Octaves only", "0" },
        { "Octaves & 5th", "0 7" },
        { "Octaves & 4th", "0 5" },
        { "Minor triad", "0 3 7" },
        { "4 Euclidean 5", "0 2 5 7" },
        { "4 Euclidean 7", "0 2 5 9" },
        { "Minor pentatonic", "0 3 5 7 9" },
        { "Dorian pentatonic", "0 2 5 7 10" },
        { "6 Euclidean 7", "0 2 3 5 7 9" },
        { "Dorian", "0 2 3 5 7 9 10" },
        { "Chromatic", "0 1 2 3 4 5 6 7 8 9 10 11" },
        { "Bebop Phrygian", "0 1 3 4 5 7 9 11" },
        { "7 Euclidean 9", "0 1 3 4 7 8 9" },
        { "Whole tone", "0 2 4 6 8 10" },
        { "Augmented", "0 1 4 5 8 9" },
        { "5 Euclidean 8", "0 2 5 8 9" },
        { "Whole tone pent.", "0 2 4 6 8" },
        { "Diminished 7th", "0 3 6 9" },
        { "Augmented triad", "0 4 8" },
        { "Tritones", "0 6" },
        { "Octaves only", "0" } };

    constexpr Row kJust[kNumScales] = {
        { "Octaves only", "1/1" },
        { "Fifth", "1/1 3/2" },
        { "Fourth & fifth", "1/1 4/3 3/2" },
        { "Pentatonic harmonics", "1/1 9/8 5/4 3/2 5/3" },
        { "7-limit extended", "1/1 8/7 5/4 4/3 3/2 5/3 7/4" },
        { "Harmonic series 8-16", "1/1 9/8 5/4 11/8 3/2 13/8 7/4 15/8" },
        { "11-limit neutral", "1/1 12/11 11/9 14/11 16/11 3/2 18/11 11/6" },
        { "Odd harmonic series", "1/1 9/8 5/4 11/8 3/2 13/8 7/4 15/8 17/9" },
        { "7-limit dense", "1/1 16/15 9/8 6/5 5/4 4/3 7/5 3/2 8/5 5/3 7/4 15/8" },
        { "Extended harmonics", "1/1 13/12 11/10 9/8 7/6 6/5 5/4 13/10 4/3 11/8 7/5 3/2 11/7 13/8 5/3 7/4" },
        { "All harmonics to 12", "1/1 13/12 12/11 11/10 10/9 9/8 8/7 7/6 13/11 6/5 11/9 5/4 14/11 9/7 13/10 4/3 11/8 7/5 17/12 "
                                 "10/7 13/9 16/11 3/2 17/11 14/9 11/7 19/12 8/5 13/8 5/3 17/10 12/7 19/11 7/4 16/9 9/5 20/11 11/6 "
                                 "13/7 15/8 17/9 19/10 21/11 23/12" },
        { "Quarter-tone JI", "1/1 33/32 16/15 11/10 9/8 7/6 6/5 11/9 5/4 9/7 4/3 11/8 10/7 16/11 3/2 14/9 8/5 18/11 5/3 12/7 "
                             "7/4 11/6 15/8 64/33" },
        { "Euler-Fokker genus", "1/1 21/20 9/8 7/6 5/4 21/16 7/5 3/2 63/40 5/3 7/4 15/8" },
        { "Pythagorean", "1/1 256/243 9/8 32/27 81/64 4/3 1024/729 3/2 128/81 27/16 16/9 243/128" },
        { "Partch primary ratios", "1/1 12/11 11/10 10/9 9/8 8/7 7/6 11/8 3/2 7/4 11/6" },
        { "Septimal blues", "1/1 8/7 7/6 6/5 4/3 7/5 3/2 12/7 7/4" },
        { "Subharmonic segment", "1/1 16/15 8/7 16/13 4/3 16/11 8/5 16/9" },
        { "JI major", "1/1 9/8 5/4 4/3 3/2 5/3 15/8" },
        { "Neutral thirds", "1/1 11/10 6/5 4/3 3/2 33/20 9/5" },
        { "Hexany 1-3-5-7", "1/1 7/6 7/5 3/2 5/3 7/4" },
        { "Octaves only", "1/1" } };

    struct Tables
    {
        Scale t[2][kNumScales];
        Tables()
        {
            for (int s = 0; s < 2; ++s)
                for (int i = 0; i < kNumScales; ++i)
                {
                    const Row& r = s == 0 ? kTet[i] : kJust[i];
                    Scale& d = t[s][i];
                    d.name = r.name;
                    d.count = 0;
                    const char* p = r.notes;
                    while (*p != 0 && d.count < kMaxNotes)
                    {
                        char* end = nullptr;
                        double v = std::strtod (p, &end);
                        if (*end == '/')
                        {
                            const double den = std::strtod (end + 1, &end);
                            v = 12.0 * std::log2 (v / den);
                        }
                        d.semitones[d.count++] = (float) v;
                        p = end;
                        while (*p == ' ') ++p;
                    }
                }
        }
    };
    const Tables& tables() { static const Tables t; return t; }
}

const Scale& get (int system, int index)
{
    return tables().t[system == Just ? 1 : 0][index < 0 ? 0 : (index >= kNumScales ? kNumScales - 1 : index)];
}

float quantise (int system, int index, float st)
{
    if (system == Off) return st;
    const Scale& s = get (system, index);
    const float oct = std::floor (st / 12.0f), in = st - 12.0f * oct;
    float best = 12.0f, dist = 12.0f - in;              // the octave above is a note of every scale
    for (int i = 0; i < s.count; ++i)
    {
        const float d = std::fabs (in - s.semitones[i]);
        if (d <= dist) { dist = d; best = s.semitones[i]; }
    }
    return 12.0f * oct + best;
}
}
