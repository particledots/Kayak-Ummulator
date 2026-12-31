// The Kayak Ummulator presets (the Preset menu). Plain C++, no plugin code. Header only.
//
// Entry 0 is Init: every control at its default, and the first pattern. The other 20 are my own designs; all eight Morph
// positions are among them. Entries are only ever added at the END of the list: the choice is saved with a project, so the
// order must never change.
//
// A preset sets every control except Quality (what it does not mention goes back to its default) and brings its own
// pattern. None switches Drone on: nothing sounds until a note is played. Volume is chosen so that all play about as loud
// as Init (the engine test measures it).
#pragma once
#include "DeltaSigma.h"
#include "Params.h"

namespace kayak::presets
{
    constexpr int kNumPresets = 21;                                       // Init + 20

    struct Preset { const char* name; Params p; Pattern pattern; };

    inline Preset get (int index)
    {
        // The patterns: running totals of a Mod at a ratio of its own each, except 11 to 14, which are written by hand (11 to
        // 13 are tunes: with that preset's Pitch Amount the steps fall on notes of its scale).
        static constexpr uint16_t steps[kNumPresets - 1][Pattern::kSteps] = {
            { 50326, 50906, 24278, 19177, 25436, 50054, 49796, 1242, 13123, 11519, 42230, 45348, 36467, 15762, 15762, 60592,
              51711, 54830, 20004, 18401, 30282, 47263, 47005, 6088, 12346, 7245, 46153, 46734, 31524, 18016, 19046, 55920 },
            { 65, 62482, 7283, 52113, 19345, 40051, 29714, 32833, 32768, 34372, 26852, 43834, 15173, 56090, 4061, 64496,
              65077, 64496, 4061, 56090, 15173, 43834, 26852, 34372, 32768, 32833, 29714, 40051, 19345, 52113, 7283, 62482 },
            { 29275, 20950, 20950, 12349, 42033, 55209, 54590, 59258, 36027, 17211, 19745, 17876, 35039, 60058, 54391, 54704,
              42981, 11448, 21339, 21274, 28405, 966, 51465, 52600, 49028, 4581, 25478, 22000, 23188, 7978, 46279, 53282 },
            { 38908, 38973, 8262, 7682, 30324, 33443, 18233, 10713, 19594, 33101, 29048, 8343, 9372, 38033, 38033, 1159,
              2188, 47019, 42966, 56473, 65354, 57834, 42624, 45743, 2849, 2269, 37094, 37159, 10531, 8927, 27743, 32844 },
            { 54897, 55024, 48273, 9770, 24980, 23846, 27512, 6037, 51249, 54368, 52889, 3618, 29439, 23421, 23679, 12114,
              46117, 55861, 55819, 63339, 35086, 20907, 21741, 17487, 40130, 59319, 56705, 58574, 41230, 16611, 21935, 21498 },
            { 20133, 2058, 1079, 60597, 30912, 40951, 41003, 53851, 27828, 23775, 21696, 221, 17023, 17683, 24559, 55681,
              46658, 46493, 32482, 57101, 60488, 63102, 20404, 4845, 4442, 62193, 29631, 37684, 38025, 53235, 30004, 27227 },
            { 44831, 45089, 16428, 14127, 27634, 39515, 36397, 9769, 9833, 52727, 47626, 56507, 7953, 6924, 39692, 40721,
              23739, 14858, 19959, 42601, 42537, 3629, 6747, 60402, 46895, 49196, 12321, 12063, 32768, 39026, 31506, 12690 },
            { 580, 65087, 7071, 53791, 21023, 39839, 32319, 33348, 32768, 39026, 22044, 52755, 7924, 64579, 647, 388,
              5489, 55815, 18940, 41582, 31246, 33547, 33482, 37535, 24028, 50656, 9739, 63394, 976, 976, 4095, 57750 },
            { 5101, 13982, 62536, 61507, 28739, 29768, 46750, 37869, 32768, 55410, 55475, 16567, 13448, 1567, 15075, 17376,
              54251, 53992, 33287, 39545, 47065, 28249, 27668, 62494, 64098, 13772, 3435, 64918, 24001, 24001, 48620, 44566 },
            { 10337, 11366, 35985, 27104, 25500, 64408, 6392, 8693, 37354, 31096, 27978, 62803, 2368, 6421, 39189, 35136,
              30035, 60746, 63864, 4586, 41461, 39160, 31640, 58268, 59872, 3217, 44134, 43105, 32768, 55410, 55991, 2335 },
            { 0, 28898, 16857, 7225, 21674, 0, 36123, 28898, 0, 16857, 45756, 36123, 7225, 28898, 12041, 50572,
              0, 28898, 21674, 7225, 16857, 0, 40939, 28898, 0, 12041, 45756, 50572, 57797, 36123, 28898, 21674 },
            { 0, 19157, 10534, 32748, 24124, 38315, 32748, 19157, 43281, 51905, 32748, 10534, 0, 24124, 19157, 38315,
              32748, 51905, 56872, 43281, 38315, 19157, 24124, 5567, 0, 10534, 19157, 32748, 38315, 43281, 24124, 19157 },
            { 0, 39338, 11474, 50812, 19669, 59007, 8195, 31143, 3278, 42616, 22947, 47533, 14752, 54090, 27864, 34421,
              0, 31143, 19669, 59007, 11474, 39338, 22947, 50812, 8195, 47533, 14752, 42616, 3278, 27864, 34421, 54090 },
            { 0, 32767, 8191, 49151, 16383, 64879, 24575, 40959, 1310, 57670, 29490, 45874, 13107, 36044, 62258, 19660,
              6553, 39321, 22937, 52428, 3276, 58981, 32767, 42597, 9830, 26214, 55704, 18349, 47185, 38010, 5242, 60292 },
            { 42894, 29386, 23128, 21525, 21525, 19921, 13663, 155, 43049, 10281, 32923, 46431, 52689, 54293, 54293, 55896,
              62154, 10126, 32768, 0, 42894, 29386, 23128, 21525, 21525, 19921, 13663, 155, 43049, 10281, 32923, 46431 },
            { 1029, 11366, 37994, 17289, 11031, 10966, 6913, 55467, 20641, 34149, 36450, 37030, 45912, 4994, 47888, 40369,
              40110, 36992, 21781, 54549, 4224, 7342, 7601, 15120, 37762, 13144, 4262, 3682, 1381, 53409, 22699, 39681 },
            { 48554, 63764, 63829, 17109, 3601, 3343, 48174, 60055, 60635, 17741, 7404, 6375, 47292, 56173, 57777, 18869,
              11349, 9048, 45923, 52181, 55300, 20474, 15373, 11320, 44088, 48141, 53242, 22532, 19413, 13155, 41816, 44117 },
            { 65278, 20447, 32328, 31747, 54390, 64726, 63697, 22780, 31661, 30057, 56685, 64205, 61904, 25029, 31287, 28168,
              58879, 63980, 59927, 27159, 31212, 26111, 60936, 64055, 57797, 29136, 31437, 23917, 62825, 64429, 55548, 30929 },
            { 6626, 2960, 4501, 4189, 4205, 3545, 5770, 1102, 9020, 62675, 13583, 57644, 18938, 52118, 24476, 46727,
              29565, 42086, 33624, 38725, 36191, 37026, 36973, 37183, 35882, 39178, 33040, 42784, 28773, 47589, 23567, 53047 },
            { 61483, 16652, 17682, 54556, 54556, 25895, 26925, 47630, 43577, 30070, 38951, 46471, 31260, 28142, 50784, 51364,
              20654, 20589, 59497, 61101, 14381, 9280, 62935, 7736, 13994, 62548, 60247, 19330, 19588, 52356, 52098, 27479 } };

        // the control settings that stand for a value: Harmonic for a ratio of 1 or more, UFG Time for a speed in Hz
        const auto ratio = [] (float r) { return r <= 1.0f ? 0.0f : 0.02f + 0.245f * std::log2 (r); };
        const auto hz = [] (float f) { return std::log2 (f / 130.8128f); };
        enum { Free = 0, All = 3, Odd = 4 };
        const auto order = [] (int o) { return (float) o / 6.0f; };

        Preset r { "Init", Params(), Pattern() };
        Params& p = r.p;
        const auto named = [&r] (const char* name) { r.name = name; };
        switch (index)
        {
            // ---- basses
            case 1:
                named ("Keel Bass");                                      // 2OP2: the sigmoid's weight, a pluck of folds
                p.morph = TWOOP2; p.shift = 0.36f; p.depth = 0.12f; p.shape = 0.05f;
                p.depthAmt = 0.56f; p.shapeAmt = 0.46f; p.shiftAmt = 0.3f; p.shiftSrc = SrcDeltaSigma;
                p.ufgMode = UfgOneShot; p.time = hz (1.4f); p.skew = 0.0f; p.ufgShape = 2.8f;
                p.length = 3; p.release = 0.42f;
                break;
            case 2:
                named ("Undertow");                                       // FBPM2 latched an octave down
                p.morph = FBPM2; p.shift = 0.8f; p.depth = 0.6f; p.root = 12.0f;
                p.shapeAmt = 0.4f; p.ufgMode = UfgOneShot; p.time = hz (1.4f); p.skew = 0.02f; p.ufgShape = 2.6f;
                p.length = 5; p.release = 0.45f;
                break;
            case 3:
                named ("Acid Paddle");                                    // Asym as a resonant filter closing
                p.morph = ASYM; p.depth = 0.22f; p.depthAmt = 0.8f; p.shape = 0.1f;
                p.shapeAmt = 0.5f; p.shapeSrc = SrcDeltaSigma;
                p.ufgMode = UfgOneShot; p.time = hz (1.5f); p.skew = 0.0f; p.ufgShape = 2.4f;
                p.length = 7; p.glide = 0.42f; p.release = 0.4f;
                break;
            // ---- leads
            case 4:
                named ("Vowel Paddler");                                  // FMNT, the pattern gliding from vowel to vowel
                p.morph = FMNT; p.depth = 0.42f; p.shift = 0.16f; p.shape = 0.08f;
                p.shiftAmt = 0.7f; p.shiftSrc = SrcDeltaSigma; p.smooth = 0.9f; p.length = 7;
                p.time = hz (1.7f); p.keysTrig = false; p.attack = 0.35f; p.release = 0.55f; p.glide = 0.4f;
                break;
            case 5:
                named ("Split Current");                                  // XPM, the Mod at the third harmonic
                p.morph = XPM; p.depth = 0.4f; p.shape = 0.06f; p.harmonic = ratio (3.0f); p.order = order (Odd);
                p.depthAmt = 0.36f; p.time = hz (5.2f); p.ufgShape = 2.0f; p.walk = 0.25f; p.keysTrig = false;
                p.shiftAmt = 0.32f; p.shiftSrc = SrcDeltaSigma; p.length = 4; p.smooth = 0.4f;
                p.attack = 0.3f; p.release = 0.5f; p.glide = 0.36f;
                break;
            case 6:
                named ("Saw Rapids");                                     // FBPM: the sine turned to a saw, folds drifting
                p.morph = FBPM; p.depth = 0.92f; p.shape = 0.14f; p.detune = 0.3f;
                p.shiftAmt = 0.34f; p.time = hz (0.31f); p.ufgShape = 2.0f; p.keysTrig = false;
                p.shapeAmt = 0.3f; p.shapeSrc = SrcDeltaSigma; p.smooth = 1.0f; p.length = 9;
                p.attack = 0.2f; p.release = 0.48f; p.glide = 0.44f;
                break;
            // ---- keys and plucks
            case 7:
                named ("Glass Oar");                                      // 2OP: a bell, the Mod between the harmonics
                p.morph = TWOOP; p.depth = 0.1f; p.depthAmt = 0.6f; p.harmonic = ratio (3.52f); p.order = order (Free);
                p.damped = 1.0f; p.ufgMode = UfgOneShot; p.time = hz (0.55f); p.skew = 0.0f; p.ufgShape = 2.2f;
                p.shiftAmt = 0.24f; p.shiftSrc = SrcDeltaSigma; p.length = 6; p.release = 0.72f;
                break;
            case 8:
                named ("River Stones");                                   // XPM2: short, wooden, each hit another stone
                p.morph = XPM2; p.shift = 0.55f; p.depth = 0.3f; p.shape = 0.45f; p.harmonic = ratio (1.41f); p.order = order (Free);
                p.depthAmt = 0.6f; p.shapeAmt = 0.6f; p.shapeSrc = SrcDeltaSigma; p.damped = 1.0f;
                p.ufgMode = UfgOneShot; p.time = hz (1.7f); p.skew = 0.0f; p.ufgShape = 2.5f;
                p.length = 8; p.chance = 0.2f; p.release = 0.6f;
                break;
            case 9:
                named ("Reed Organ");                                     // FBPM stretched to the odd harmonics
                p.morph = FBPM; p.shift = 0.05f; p.depth = 0.3f; p.shape = 0.42f; p.stretch = 2.0f; p.detune = 0.22f;
                p.depthAmt = 0.28f; p.time = hz (5.6f); p.ufgShape = 2.0f; p.keysTrig = false;
                p.shapeAmt = 0.22f; p.shapeSrc = SrcDeltaSigma; p.smooth = 1.0f; p.length = 11;
                p.attack = 0.4f; p.release = 0.42f; p.velocity = 0.3f;
                break;
            case 10:
                named ("Frog Chorus");                                    // Asym below, the Mod slow: croaks
                p.morph = ASYM; p.asymSide = 0; p.depth = 0.62f; p.freq = 12.0f; p.follows = FollowUfg; p.harmonic = ratio (5.0f);
                p.modAmt = 0.34f; p.modSrc = SrcDeltaSigma; p.damped = 0.6f; p.time = hz (4.4f); p.walk = 0.3f; p.ufgShape = 1.5f;
                p.skew = 0.4f; p.pitchAmt = 0.3f; p.length = 6; p.chance = 0.25f; p.release = 0.55f;
                break;
            // ---- patterns that play themselves
            case 11:
                named ("Eddy Sequence");                                  // two octaves of pentatonic, plucked by the UFG
                p.morph = TWOOP; p.shift = 0.03f; p.depth = 0.2f; p.pitchAmt = 0.68f; p.scaleSystem = 1; p.scale = 6;
                p.depthAmt = 0.55f; p.damped = 1.0f; p.time = hz (4.0f); p.skew = 0.03f; p.ufgShape = 2.0f;
                p.length = 11; p.release = 0.62f;
                break;
            case 12:
                named ("Just Rowing");                                    // a twelve-step round in just intonation
                p.morph = 7.4f; p.shift = 0.04f; p.depth = 0.35f; p.pitchAmt = 0.64f; p.scaleSystem = 2; p.scale = 17;
                p.damped = 0.92f; p.time = hz (2.5f); p.skew = 0.12f; p.ufgShape = 2.0f; p.smooth = 0.12f;
                p.shapeAmt = 0.3f; p.length = 10; p.release = 0.64f;
                break;
            case 13:
                named ("Skipping Stones");                                // the pattern glides, Q-Trig plucks every note it crosses
                p.morph = 6.5f; p.depth = 0.3f; p.pitchAmt = 0.82f; p.scaleSystem = 1; p.scale = 7; p.qTrig = true;
                p.smooth = 1.0f; p.time = hz (0.9f); p.damped = 0.95f; p.skew = 0.02f; p.ufgShape = 2.9f;
                p.depthAmt = 0.4f; p.harmonic = ratio (2.0f); p.length = 7; p.release = 0.64f;
                break;
            case 14:
                named ("Portage");                                        // every step somewhere else on the Morph ring
                p.morph = 7.0f; p.morphAmt = 0.95f; p.morphSrc = SrcDeltaSigma; p.shift = 0.16f; p.depth = 0.42f; p.shape = 0.2f;
                p.damped = 0.9f; p.time = hz (3.0f); p.skew = 0.08f; p.ufgShape = 2.0f; p.length = 7; p.release = 0.6f;
                break;
            // ---- slow ones
            case 15:
                named ("Still Water");                                    // between 2OP and FBPM, breathing
                p.morph = 6.4f; p.shift = 0.02f; p.depth = 0.14f; p.shape = 0.09f; p.detune = 0.2f;
                p.depthAmt = 0.42f; p.time = hz (0.11f); p.ufgShape = 2.0f; p.keysTrig = false; p.walk = 0.3f;
                p.shiftAmt = 0.24f; p.shiftSrc = SrcDeltaSigma; p.smooth = 1.0f; p.length = 6;
                p.attack = 0.76f; p.release = 0.82f;
                break;
            case 16:
                named ("Fog Choir");                                      // FMNT, a wide vowel drifting
                p.morph = FMNT; p.shift = 0.12f; p.depth = 0.32f; p.shape = 0.05f;
                p.shiftAmt = 0.4f; p.time = hz (0.09f); p.ufgShape = 2.0f; p.walk = 0.5f; p.keysTrig = false;
                p.depthAmt = 0.36f; p.depthSrc = SrcDeltaSigma; p.smooth = 1.0f; p.length = 7;
                p.attack = 0.78f; p.release = 0.84f;
                break;
            case 17:
                named ("Night Ferry");                                    // XPM an octave down, close to coming apart
                p.morph = 5.2f; p.root = -12.0f; p.shift = 0.05f; p.depth = 0.36f; p.shape = 0.08f; p.harmonic = ratio (2.0f); p.detune = -0.32f;
                p.depthAmt = 0.4f; p.time = hz (0.17f); p.walk = 0.7f; p.ufgShape = 2.0f; p.keysTrig = false;
                p.shapeAmt = 0.4f; p.shapeSrc = SrcDeltaSigma; p.smooth = 1.0f; p.length = 9;
                p.attack = 0.7f; p.release = 0.8f;
                break;
            case 18:
                named ("Full Circle");                                    // round the whole Morph ring and back, 24 seconds each way
                p.morph = FBPM; p.morphAmt = 1.0f; p.skew = 0.5f; p.ufgShape = 0.0f; p.time = hz (1.0f / 48.0f);
                p.shift = 0.1f; p.depth = 0.4f; p.shape = 0.14f; p.detune = 0.15f;
                p.length = 2; p.attack = 0.5f; p.release = 0.7f;
                break;
            // ---- audio speed, and past the edge
            case 19:
                named ("Pulsar Buoy");                                    // the UFG on the played note opens a higher OSC
                p.morph = FBPM; p.rootSend = SendBoth; p.time = 0.0f; p.damped = 1.0f; p.skew = 0.18f; p.ufgShape = 2.0f;
                p.freq = 31.0f; p.depth = 0.2f; p.shape = 0.08f;
                p.shiftAmt = 0.4f; p.shiftSrc = SrcDeltaSigma; p.length = 1; p.smooth = 0.6f;
                p.attack = 0.3f; p.release = 0.55f;
                break;
            case 20:
                named ("Weather Buoy");                                   // FBPM2 left to itself: the latch wanders
                p.morph = 1.1f; p.shift = 0.62f; p.depth = 0.72f; p.shape = 0.24f; p.detune = 0.35f;
                p.shiftAmt = 0.44f; p.time = hz (0.13f); p.walk = 1.0f; p.ufgShape = 2.0f; p.keysTrig = false;
                p.depthAmt = -0.5f; p.depthSrc = SrcDeltaSigma; p.smooth = 0.7f; p.length = 10;
                p.attack = 0.55f; p.release = 0.78f;
                break;
            default: return r;                                            // Init
        }
        static constexpr float volumes[kNumPresets - 1] = { -7.1f, -4.9f, -4.0f, -3.3f, -5.9f, -2.8f, -2.8f, 1.0f, -7.4f, 1.7f,
                                                            -1.1f, -2.2f, -3.4f, -0.4f, -2.8f, -3.7f, -2.1f, -1.8f, -3.8f, -4.8f };
        p.volume = volumes[index - 1];
        std::copy (steps[index - 1], steps[index - 1] + Pattern::kSteps, r.pattern.step);
        r.pattern.seed = (7 * index) & 31;
        r.pattern.length = p.length;
        return r;
    }
}
