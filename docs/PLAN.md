# Kayak Ummulator: plan (approved by Bryn, 2026-12-30)

Approved as proposed: the sounds, the panel (`panel-draft.png`), one voice, notes play exactly as played (the scale shapes
Freq and the patterns), and the 56 controls.

Specification: K-ACCUMULATOR manual, firmware 1.1.0. Inspired by it, not a copy, not affiliated.

## Engine: written new, not started from Tally
Read in full: `src/tally/tally_engine.h/.cpp` (commit b37532c). Reasons not to start from it:
- Its folder is `sin(g*x)`; the manual describes a second sine/cosine pair at a harmonic, with the Shift output as its angle.
- Feedback is taken before the folder in FBPM; the manual takes it after the folder.
- The pattern is an 8-level error-feedback quantiser with 16 steps; the manual is a wrapped running total with 32.
- 9 scales per system (manual 21), Stretch tops out near 1.5x (manual 6x), no two-pole filter, no sigmoid stage.
- No oversampling, the UFG is not anti-aliased, and triggers are read once per block.

Tally's idea of one settings vector per Morph position, blended round the ring, is used and will be credited in the
README. No Tally code is used. If any is used later, its MIT notice comes with it.

Reused from particledots/TZULATOR: repo layout, workflow, check program, down-filter, panel controls, installer.
Style.h from Anamnesis- (colours, fonts and lamps unchanged).

## Controls (56, order fixed from build 1). [n] = the milestone in which it starts working
| # | Name | Range (default) | |
|---|---|---|---|
| 1 | Morph | 0-8 round the ring: FMNT, FBPM2, 2OP2, XPM2, ASYM, XPM, 2OP, FBPM, FMNT (7 = FBPM) | 1 (three positions), 3 (all) |
| 2 | Morph Amount | -100..+100% (0) | 1 |
| 3 | Morph Source | UFG / D-S (UFG) | 1 / 2 |
| 4 | Freq | -48..+48 st (0) | 1 |
| 5 | Pitch Amount | -100..+100% = 5 octaves (0) | 1 |
| 6 | Pitch Source | UFG / D-S (D-S) | 1 / 2 |
| 7 | Q-Trig | off / on (off) | 2 |
| 8 | Stretch | 1x-6x (1x) | 2 |
| 9 | Damped / Pulsar | 0-100% (0) | 2 |
| 10 | Shift | 0-100% (0) | 1 |
| 11 | Shift Amount | -100..+100% (0) | 1 |
| 12 | Shift Source | UFG / D-S (UFG) | 1 / 2 |
| 13 | Depth | 0-100% (0) | 1 |
| 14 | Depth Amount | -100..+100% (0) | 1 |
| 15 | Depth Source | UFG / D-S (UFG) | 1 / 2 |
| 16 | Shape | 0-100% (0) | 1 |
| 17 | Shape Amount | -100..+100% (0) | 1 |
| 18 | Shape Source | UFG / D-S (UFG) | 1 / 2 |
| 19 | Asym Side | Below / Above (Above) | 3 |
| 20 | Mod Harmonic | -100..+100% (0 = the followed pitch) | 1 |
| 21 | Mod Order | 0-100% through Free, 3-6-9, 2-4-6, 1-2-3, 1-3-5, 1-4-7, Quantised (50% = 1-2-3) | 1 |
| 22 | Mod Detune | -100..+100 ct, fine near 0 (0) | 1 |
| 23 | Mod Follows | Root / OSC / UFG (OSC) | 1 |
| 24 | Mod Amount | -100..+100% (0) | 1 |
| 25 | Mod Source | UFG / D-S (UFG) | 1 / 2 |
| 26 | UFG Time | -13..+6 octaves about C3, shown in Hz (-6 = 2 Hz) | 1 |
| 27 | UFG Walk | -100..+100% (0) | 1 |
| 28 | UFG Skew | 0-100% (50%) | 1 |
| 29 | UFG Skew Mod | -100..+100%, from D-S (0) | 2 |
| 30 | UFG Shape | Linear - Sine - Raised cosine - Exponential, continuous (Sine) | 1 |
| 31 | UFG Mode | Loop / One-shot (Loop) | 1 |
| 32 | UFG Trigger Type | Hard sync / Reverse / Sustain + sync / Sustain + reverse (Hard sync) | 1 |
| 33 | UFG Keys Trigger | off / on (on) | 1 |
| 34 | UFG Trigger | button | 1 |
| 35 | Length | 1-10, 12, 16, 20, 24, 32 steps (8) | 2 |
| 36 | Smooth | 0-100% (0) | 2 |
| 37 | Chance | 0-100% (0) | 2 |
| 38 | New Step | button | 2 |
| 39 | New All | button | 2 |
| 40 | Undo | button (hold = keep stepping back) | 2 |
| 41 | Root | -84..+84 st from the played note (0) | 1 |
| 42 | Root Steps | Free / Semitones / Octaves (Semitones) | 1 |
| 43 | Root Fine | 0..+12 st (0) | 1 |
| 44 | Scale System | Off / 12-TET / Just (Off) | 1 |
| 45 | Scale | 1-21 (11, the densest) | 1 |
| 46 | Root Send | OSC / OSC + UFG / UFG / None (OSC) | 1 |
| 47 | Drone | off / on (off) | 1 |
| 48 | Glide | off-5 s (off) | 1 |
| 49 | Attack | 1 ms-10 s (4 ms) | 1 |
| 50 | Release | 5 ms-20 s (300 ms) | 1 |
| 51 | Velocity | 0-100% (50%) | 1 |
| 52 | OSC Level | 0-100% (100%) | 1 |
| 53 | Mod Level | 0-100% (0) | 1 |
| 54 | UFG Level | 0-100% (0) | 1 |
| 55 | Volume | -60..+6 dB (-6) | 1 |
| 56 | Quality | 2x / 4x / 8x (4x) | 1 |

Zoom and the Preset menu are not automatable controls. A control that does nothing yet is dimmed.
In milestone 1, Morph is held to the FBPM-2OP-XPM part of the ring.

## Where the manual contradicts itself
1. Stretch: the text says harmonics sit at f x stretch x n; Fig 5.2 plots 1 + stretch x (n - 1). The figure keeps the
   fundamental in place and gives only odd harmonics at 2x, as the text also says. Using the figure.
2. UFG Shape order: p.72 lists linear, sine, exponential, raised cosine; Fig 8.1 and p.70 put exponential last. Using Fig 8.1.
3. Depth: every position is a plain sine at minimum (p.44), but Asym's Depth goes negative (p.55). Using Depth 0-100% plus
   Asym Side; modulation can still push Depth below zero.
4. Table 4.2 "Minor pentatonic" is 0 3 5 7 9, not the usual 0 3 5 7 10. The JI noon scale leaves out 15/11 and 18/11.
   Both used as printed.

## My version's choices (no value in the manual; prototype values, to be listed in the README)
- FBPM: feedback up to 1.12 rad, one-pole filter from 1x to 32x the note.
- 2OP: index up to 6.8 rad, filter 1x to 32x the Mod. XPM: 4.8 rad one way, 3.4 rad back.
- Shift reaches harmonic 26 (the end of Fig 5.2). Shape blends in by 25% and climbs to about harmonic 12.
- FBPM2: feedback up to 40 rad before a two-pole filter, 32x down to 0.35x the note.
- Damped sync: the phase correction is released over half a UFG cycle, shrinking to an instant at 100%.
- PM depth and top harmonic are limited near the top of the audible band.
- Pitch Amount changes from pitch steps to through-zero FM as its source passes about 20-40 Hz.
- Notes set the Root. Scales start from the played note. Pitch bend is +/-2 st.
- Amp: Attack and Release only; the UFG is the shaped envelope.
- Chance and Walk restart from the same point when playback starts, so bounces repeat.

## CPU
Prototype with all eight positions' stages running, one voice, 48 kHz, on a 2.3 GHz cloud Intel core:
2x 2.5%, 4x 4.7%, 8x 9.1% of one core. Limits that fail the build: 2x 6%, 4x 10%, 8x 20%.

## Milestones
1. FBPM, 2OP, XPM; Mod; UFG; Root with 42 scales; notes, Drone, output; the real panel. Tested on both Macs.
2. The delta-sigma generator, Stretch, Damped / Pulsar, Q-Trig. Intel Mac.
3. FMNT, FBPM2, 2OP2, XPM2, Asym; presets. Intel Mac.
Stopping after milestone 2 still leaves a complete instrument.

## Checks before every build is handed over
- Engine test: Centre is a pure sine/cosine at every Morph position; tuning; all 42 scales against the tables; aliasing;
  no clicks; every feedback path at its extreme for long runs; limiter ceiling -1 dBFS; identical repeat renders; CPU limits.
  Milestone 2 adds: Figs 9.3-9.5 number for number, Fig 9.6, sync locking, Fig 5.2. Milestone 3 adds: subharmonic locking,
  one-sided Asym spectrum, preset levels.
- Plugin check: control list against a stored copy, saved projects, MIDI, the panel at every zoom, text overlap.
- macOS: universal build, auval (hard gate), pluginval, installer byte-identical, INSTALL.txt.

## Later (not built unless asked)
External sync and tracking, TZPM and UFG TZFM inputs, external clock, more voices, a link to a Rung Divisions plugin.

## Status
Milestone 1 is finished (0.1.0, tested on both Macs 2026-12-30). Milestone 2 is finished (0.2.0, tested on the
Intel Mac 2026-12-30). Milestone 3 is finished (0.3.0, tested on the Intel Mac 2026-12-30).

## Notes for milestone 3
- **0.2.0 projects must sound the same.** Freeze the 0.2.0 engine in `engine/tests/ref-0.2.0` (commit bead32a, namespace
  renamed as in `ref-0.1.0`) and compare every sample, with Morph from 5 to 7 (XPM, 2OP, FBPM) and its modulation staying
  inside that range.
- Known change to put in the CHANGELOG: where a Morph Amount pushes past XPM or FBPM, 0.2.0 stops at the edge; milestone 3
  goes on round the ring, so such a project will sound different.
- To open the ring: `kMorphLo`, `kMorphHi` in `Params.h`, the three places in `Engine.cpp` that clamp to them, and the
  Morph ring on the panel. The ring has to join up at 0 = 8 (FMNT) without a jump.
- Asym: modulation may push Depth below zero (0.2.0 clamps it to 0..1). Asym Side is in the list as control 19.
- The feedback of FBPM2 goes up to 40 rad: keep it limited, and test it at its extreme for long runs.
- Stretch has a second set of angles for the fold (`mS`, `mC` in `Engine.cpp`); the new positions must keep to the same
  grid, and be untouched by Stretch where neither Shift nor Shape is up.
- Presets: a preset has to carry its own pattern as well as its controls (`setPattern` in the processor). Init stays entry
  0 and keeps Quality. The saved `preset` number is always 0 so far.
- Add `check/golden/state-0.3.0.xml` with `--write-golden`, just before the push, and never change the older ones.
- Remove the dimming of Asym Side and the milestone 3 remark in the README.
- CPU, everything on, measured in the workspace for 0.2.0: 2x 3.8 to 4.9%, 4x 6.3 to 8.0%, 8x 11 to 13.2% (limits 6, 10,
  20%). There is little room at 2x and 4x: work out only the Morph positions that are in use.
- GitHub can run out of Mac machines ("not acquired by Runner"): restart that job, nothing is wrong with the build.
- Test lists for Bryn: name the section and the knob in every step (there are several AMOUNT knobs), and say when a key
  has to be held.


## Notes that were made for milestone 2 (all done)
- **0.1.0 projects must sound the same.** With the new controls at their defaults, milestone 2 must give the same sound as
  0.1.0. Keep a frozen copy of the 0.1.0 engine in `engine/tests/ref-0.1.0` and compare against it (Anamnesis does this).
- In 0.1.0 a source set to D-S gives nothing. Pitch Source starts on D-S, so a 0.1.0 project with Pitch Amount turned up
  will begin to move once patterns exist. Expected; say so in the CHANGELOG.
- Ready in the engine: the stretch phase (`psi`, fixed at 1x), the UFG as a sync source, and one place where every D-S source
  is switched off (`ufgAmount` in `Engine.cpp`).
- `prototype/core.h` holds the damped sync that was measured: it locks to 1/2, 1/1, 3/2 and 2/1 at 10% and becomes hard sync
  at the top. `prototype/damp.cpp` measures it.
- The pattern itself has to be saved with the project (it is not a control). A 0.1.0 project has none, so it needs a fixed
  first pattern.
- Panel: remove the "PATTERNS ARRIVE IN MILESTONE 2" text and the dimming of the milestone 2 controls (`updateDimming`).
- The Actions artifact cannot be downloaded from Claude's workspace; the same zip is in the repo's draft release.
- Before pushing, the check program and a Linux VST3 with pluginval can both be run in the workspace.
