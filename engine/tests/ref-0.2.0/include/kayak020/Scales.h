// The 21 + 21 scales of the manual (firmware 1.1.0, tables 4.2 and 4.3), exactly as printed there.
// The Scale control runs from 01 to 21: octaves only at both ends, the densest scale in the middle (11).
#pragma once

namespace kayak020::scales
{
    constexpr int kNumScales = 21;
    constexpr int kMaxNotes = 45;
    enum System { Off, Tet, Just };

    struct Scale { const char* name; int count; float semitones[kMaxNotes]; };

    // The scale (index 0..20) in 12-TET or Just Intonation. Built once, when the engine is made.
    const Scale& get (int system, int index);
    // The nearest note of the scale (which repeats every octave) to 'semitones'. System Off: unchanged.
    float quantise (int system, int index, float semitones);
}
