// The delta-sigma pattern generator (manual ch. 9): a loop of up to 32 steps, clocked by the UFG.
//
// Every clock adds the Mod's present value (0..1) to a running total that wraps at 1 (figs 9.3 to 9.5). New steps take
// that total. The steps are kept on a "tape" of 32; Length only chooses which part of it loops (fig. 9.6), Chance plays
// new totals in place of stored steps without storing them, and Undo steps back through the last 1024 edits.
//
// What is saved with the project is the Pattern. Playback always starts from the saved Pattern, at its first step.
#pragma once
#include "Maths.h"
#include "Params.h"
#include <cstdint>
#include <vector>

namespace kayak020
{
    struct Pattern
    {
        static constexpr int kSteps = 32;
        // The first pattern (also what a 0.1.0 project gets): totals of a Mod that turns 0.72 times per clock.
        uint16_t step[kSteps] = { 2623, 17833, 15532, 54440, 54440, 27812, 25511, 40721, 49602, 43344, 24528, 25558, 56268, 56010, 13116, 17169,
                                  5288, 58943, 62996, 20103, 19844, 50555, 51584, 32768, 26510, 35391, 50601, 48300, 21672, 21672, 60580, 58279 };
        int seed = 0;                // 0..31: which steps glide first as Smooth rises
        int start = 0, length = 7;   // the looping part: its first step, and its Length setting

        bool operator== (const Pattern& o) const
        {
            for (int i = 0; i < kSteps; ++i) if (step[i] != o.step[i]) return false;
            return seed == o.seed && start == o.start && length == o.length;
        }
        bool operator!= (const Pattern& o) const { return ! (*this == o); }
        // Anything read from a file is brought into range.
        void makeValid()
        {
            seed &= 31;
            length = std::min (kNumLengths - 1, std::max (0, length));
            start = std::min (kSteps - kLengths[length], std::max (0, start));
        }
    };

    struct DeltaSigma
    {
        static constexpr int kUndo = 1024;

        Pattern tape;                                                         // what loops now
        int pos = 0;                                                          // the step that sounds, 0..31
        float target = 0.0f;                                                  // its value (Chance may have replaced it)
        double total = 0.0;                                                   // the running total

        DeltaSigma() : history ((size_t) kUndo) { restart(); }

        // ---- the encoder
        static double add (double total, double s) { return wrap1 (total + s); }
        static uint16_t toStep (double total) { return (uint16_t) ((uint32_t) std::floor (total * 65536.0 + 0.5) & 65535u); }
        static float value (uint16_t s) { return (float) s * (1.0f / 65536.0f); }

        float chanceDraw()                                                    // 0 <= x < 1
        {
            rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5;
            return (float) (rng >> 8) * (1.0f / 16777216.0f);
        }

        // ---- playback starts: the saved pattern, its first step, everything repeatable
        void restart()
        {
            tape = saved;
            head = savedHead = std::min (savedHead, dirtyFrom);              // edits made since are forgotten
            tail = std::min (tail, head);
            dirtyFrom = kNever;
            total = 0.0;
            rng = 0x6C078965u;
            pos = tape.start;
            waiting = true;
            target = value (tape.step[pos]);
            rest();
        }
        void rest() { from = glide = target; glideLen = 0.0f; e1 = e2 = target; filt.s = target; }

        // ---- the clock. s = the Mod's value (0..1), or below 0 while nothing sounds (the Mod stands still then).
        // 'natural' = the UFG began a new cycle by itself; otherwise a key or the button started it. After a (re)start,
        // the first key still plays step 1.
        void clock (double s, float chance, float smooth, bool natural)
        {
            if (s >= 0.0) total = add (total, s);
            if (natural || ! waiting)
            {
                const int end = tape.start + kLengths[tape.length];
                pos = pos + 1 >= end || pos < tape.start ? tape.start : pos + 1;
            }
            waiting = false;
            const float dice = chanceDraw();
            from = glide;
            target = value (dice < chance ? toStep (total) : tape.step[pos]);
            glideLen = glides (pos, smooth) ? smooth : 0.0f;
            along = 0.0f;
        }

        // Glides belong to fixed steps: as Smooth rises, more steps glide, and for longer. Spread so that any eight
        // neighbouring steps join in evenly.
        bool glides (int k, float smooth) const
        {
            int x = (k ^ tape.seed) & 31, r = 0;
            for (int b = 0; b < 5; ++b) r |= ((x >> b) & 1) << (4 - b);
            return smooth > 0.02f + 0.73f * (float) r / 31.0f;
        }

        // ---- the window
        bool setLength (int setting)
        {
            setting = std::min (kNumLengths - 1, std::max (0, setting));
            if (setting == tape.length) return false;
            tape.length = setting;
            const int n = kLengths[setting];
            tape.start = std::min (Pattern::kSteps - n, std::max (0, pos - (n - 1) / 2));      // around the current step
            return true;
        }

        // ---- edits. All are heard at once, without waiting for the clock.
        void newStep (double s)
        {
            push();
            total = add (total, s);
            tape.step[pos] = toStep (total);
            showStep();
        }
        template <typename Sample> void newAll (Sample&& s)                   // s (k) = the Mod k clocks from now
        {
            push();
            for (int k = 0; k < Pattern::kSteps; ++k) { total = add (total, s (k)); tape.step[k] = toStep (total); }
            tape.seed = (int) (chanceDraw() * 32.0f) & 31;
            showStep();
        }
        bool undo()
        {
            if (head <= tail) return false;
            --head;
            const Entry& e = history[(size_t) (head % kUndo)];
            std::copy (e.step, e.step + Pattern::kSteps, tape.step);
            tape.seed = e.seed;
            showStep();
            return true;
        }
        int undoSteps() const { return (int) (head - tail); }

        // ---- saving
        const Pattern& kept() const { return saved; }
        void keepSteps()                                                      // the steps as they are now are saved
        {
            std::copy (tape.step, tape.step + Pattern::kSteps, saved.step);
            saved.seed = tape.seed;
            savedHead = head;
            dirtyFrom = kNever;
        }
        void keepWindow() { saved.start = tape.start; saved.length = tape.length; }      // so is the part that loops
        void load (const Pattern& p)
        {
            saved = p;
            saved.makeValid();
            head = tail = savedHead = 0;
            dirtyFrom = kNever;
            restart();
        }

        // ---- one oversampled sample. inc = UFG cycles per sample, fresh = the share of this sample after a clock (0..1),
        // fast = 0 at sequencer speeds .. 1 at audio speeds, gSmooth and gEdge = filter settings.
        // Returns the output with its corners taken off (about a millisecond, less at audio speeds).
        float tick (float inc, bool clocked, float fresh, float smooth, float fast, float gSmooth, float gEdge)
        {
            const float was = glide;
            if (glideLen > 0.0f)
            {
                along += clocked ? inc * fresh : inc;
                const float t = along / glideLen;
                if (t >= 1.0f) { glide = target; glideLen = 0.0f; }
                else glide = from + (target - from) * t;
            }
            else glide = target;
            if (fast > 0.0f)
            {
                // at audio speed Smooth is a filter on the bare steps
                const float y = filt.lp (target, gSmooth);
                glide = lerp (glide, lerp (target, y, std::min (1.0f, 20.0f * smooth)), fast);
            }
            else filt.s = target;
            e1 += gEdge * ((clocked ? lerp (was, glide, fresh) : glide) - e1);
            e2 += gEdge * (e1 - e2);
            if (std::fabs (glide - e1) < 1.0e-6f && std::fabs (glide - e2) < 1.0e-6f) e1 = e2 = glide;
            return e2;
        }
        float stepped() const { return glide; }                               // with its corners: for pitches

    private:
        static constexpr int64_t kNever = INT64_MAX;
        struct Entry { uint16_t step[Pattern::kSteps]; int seed; };

        void push()
        {
            Entry& e = history[(size_t) (head % kUndo)];
            std::copy (tape.step, tape.step + Pattern::kSteps, e.step);
            e.seed = tape.seed;
            dirtyFrom = std::min (dirtyFrom, head);
            ++head;
            tail = std::max (tail, head - kUndo);
        }
        void showStep() { target = value (tape.step[pos]); glideLen = 0.0f; }

        Pattern saved;
        std::vector<Entry> history;                                           // a ring; [tail, head) can be undone
        int64_t head = 0, tail = 0, savedHead = 0, dirtyFrom = kNever;
        uint32_t rng = 1u;
        bool waiting = true;
        float from = 0.0f, glide = 0.0f, glideLen = 0.0f, along = 0.0f;
        float e1 = 0.0f, e2 = 0.0f;
        OnePole filt;
    };
}
