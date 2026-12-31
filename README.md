# Kayak Ummulator

An AU instrument for Logic Pro by particledots (also built as VST3): one complex oscillator with a second oscillator, a
function generator, 42 scales and a Morph ring. Inspired by the K-ACCUMULATOR Eurorack module by Fancyyyyy and grrrwaaa.
It is not a copy, does not sound identical, contains none of their code or artwork, and is not affiliated with or
endorsed by them. The module's manual (firmware 1.1.0) was used to understand what the controls do.

Status: **all three milestones are finished (version 0.3.0). Tested in Logic on the Intel Mac: works.** Milestone 2 (0.2.0)
was tested on the Intel Mac, milestone 1 (0.1.0) on both Macs. The approved plan is in `docs/PLAN.md`.

## What works

- **The oscillator**: a sine on the left and its cosine on the right, and three controls, **Shift**, **Depth** and **Shape**,
  whose work depends on **Morph**, a ring of eight positions and everything between them (table below). With the three at
  zero every position is the same plain tone.
- **The Mod**: **Harmonic** against whatever it follows (Root, OSC or UFG), seven **Order** positions, **Detune** (which
  also slowly turns the folds between left and right).
- **The UFG**: a rise and fall from minutes to audio speed; Skew, four Shapes, Loop or One-shot, four trigger types, and
  **Walk**. It moves Morph, Shift, Depth, Shape, the pitch and the Mod by their **Amounts**. Above about 20 to 40 Hz the
  pitch and Mod Amounts become through-zero FM.
- **Delta-Sigma**, the pattern generator: at every new cycle of the UFG the Mod's value is added to a running total that
  wraps round, and the totals make a pattern of 32 steps. **Length** chooses how many loop, around the step that is
  sounding. **Chance** plays new values in place of stored ones and never overwrites them. **Smooth** makes more and more
  steps glide, for longer; at audio speed it is a filter. **New Step**, **New All** and **Undo** edit the pattern at once.
  Set any **Amount** to **D-S** and the pattern moves it.
- **Skew Mod** lets the pattern tilt the UFG. **Q-Trig** starts the UFG again at every new note of the scale.
- **Stretch** spreads the harmonics made by Shift and Shape: 1x to 6x, the fundamental stays where it is.
- **Damped / Pulsar**: each UFG cycle pulls the oscillator into step with it, from a soft glide to hard sync, and the UFG
  opens and closes its level. Slow it gives plucks, at audio speed pulsar synthesis.
- **Root**: the notes played, moved by Root and Fine. The 21 + 21 scales from the manual's tables quantise Freq, the UFG
  and the Mod (Order at its top), counted from the played note. The played notes themselves are never moved.
- **Presets**: Init and 20 of my own, each with its own pattern, all about as loud as Init. A preset sets everything except
  Quality. Choosing the one that is already shown brings it back as it was.
- **Playing**: one voice. Glide, Attack, Release, Velocity, pitch bend (2 semitones), **Drone** (sounds without a note).
- **Output**: levels for the OSC, the Mod and the UFG, Volume, Quality, and a safety limiter at -1 dBFS that cannot be
  switched off and does nothing below that.

| Morph | Shift | Depth | Shape |
|---|---|---|---|
| **FMNT** | harmonics, up to the 26th | a window that widens one harmonic to a vowel-like band | sigmoid; past half, two-pole feedback: the pitch falls below the note |
| **FBPM2** | cutoff of the feedback (up = duller) | feedback through two poles: harmonics, then latching an octave or more below | fold |
| **2OP2** | sigmoid (square-like); past half, feedback: a narrow pulse | the Mod modulates the oscillator | fold |
| **XPM2** | damping of Depth (up = duller) | the Mod modulates the oscillator, more than elsewhere | the oscillator modulates the Mod back |
| **Asym** | harmonics, scaled back | the Mod adds harmonics on one side only (**Asym Side**: above or below) | fold, scaled back |
| **XPM** | harmonics | the two modulate each other | fold |
| **2OP** | harmonics | the Mod modulates the oscillator | fold |
| **FBPM** | harmonics | the oscillator modulates itself | fold |

Dimmed while they have nothing to do: Stretch until harmonics or a fold are up, Asym Side away from Asym, Q-Trig until a
scale is on, the Scale menu while the system is Off, and the Mod section from FBPM over FMNT to FBPM2 until a pattern moves
something.

## My version's choices

The manual gives no numbers for these; they were chosen by measurement and approved by ear from samples.

- FBPM: up to 1.12 radians of feedback through a one-pole filter that opens from 1 to 32 times the note.
- 2OP: up to 6.8 radians, filter 1 to 32 times the Mod. XPM: 4.8 radians one way and 3.4 back.
- Shape is fully blended in by 25% and then climbs to about the 12th harmonic.
- FMNT: the window is exp (k (cos - 1)) of the fundamental, k up to 40. A narrow window is made louder in part, and the sine
  side is brought up to the cosine side (otherwise it nearly vanishes at low Shift). Its feedback: up to 24 radians through
  two poles, an octave below the harmonic that Shift is on.
- FBPM2: up to 40 radians before two poles that close from 32 to 0.35 times the note.
- 2OP2: the sigmoid is a tanh driven up to 8 times, less hard for high notes where it would alias. The feedback past half:
  up to 3 radians through one pole at the note's pitch, which is what makes the pulse narrow.
- XPM2: up to 9 radians one way through a filter from 32 to half the Mod, 5 radians back.
- The loops of FBPM2, FMNT and XPM2 are held so that they cannot whistle above about 12 kHz.
- Asym: index up to 6. The panel's Depth runs from 0 up and Asym Side chooses the side; modulation that pushes Depth below
  zero changes sides. Shift is scaled to 35%, Shape to 40%.
- Morph takes the short way round the ring when it is moved.
- Modulation depth is held back near the top of the audible band.
- Every Amount has a dead zone in the middle and is finer near it. Full Pitch and Mod Amount is five octaves.
- Free-running sections are tuned to MIDI note 48 (130.8 Hz). Drone sounds there until a note is played.
- Mod Order blends between neighbouring positions. Below 1/16 the Mod runs free down to 0 Hz.
- Keys and the Trigger button always retrigger the UFG at once. Sustain types return to the peak on a new note.
- A key or the Trigger button that starts a UFG cycle also moves the pattern on one step, so a One-shot UFG plays one step
  per note. The first key after playback starts plays step 1. Q-Trig does not move the pattern.
- Length keeps the window inside the 32 steps. New All makes all 32, whatever the Length.
- A UFG that is not on Root (and that the Mod does not follow) reads the Mod a twentieth of a cycle later at every clock.
  Otherwise both can be tuned to exactly the same numbers, which free knobs never are, and every step would be the same.
- Smooth: the first steps glide from about 2%, all from 75%. A glide lasts at most one step.
- Full Pitch Amount from D-S is five octaves, as from the UFG.
- Stretch settles near whole and half values. The fold's own angle is stretched too, so its harmonics keep to the grid of
  fig. 5.2. Harmonics stay below 16 kHz.
- Damped: the correction is let out over up to half a UFG cycle, shrinking to an instant at 100%. It pulls to the nearest
  cycle, fully from 25%.
- Walk wanders up to two octaves each way, less as the UFG nears audio speed.
- Attack is a straight line; Release is the time for a fall of 60 dB.

Where the manual contradicts itself, `docs/PLAN.md` says which version was used. Known printing choice: "Minor
pentatonic" is 0 3 5 7 9, as in the manual's table.

**The same every time**: when Logic starts playing, the oscillators, the UFG, Walk, Chance and the pattern begin from the
same point, so the same project bounces the same. For that reason edits of the pattern on the panel (New Step, New All,
Undo, Length) are saved with the project, but edits by automation, or by a controller while Logic plays, last only until
playback starts again.

## CPU and Quality

**Quality** (2x / **4x** on first load / 8x heavy) is the internal sample rate. The build fails if the engine with
everything switched on needs more than 6% (2x), 10% (4x) or 20% (8x) of one core on the GitHub machine. With no note, no
drone and the window closed, almost nothing runs.

## How it is built and checked

Every push runs the **Build Kayak Ummulator** workflow. Nothing is compiled on a Mac at home.

1. **Engine self-test** (Linux): the same samples as 0.2.0 with Morph from XPM to FBPM, and as 0.1.0 while the later controls
   are at their defaults (against frozen copies in `engine/tests`), what each control does at the five other positions, the
   ring's join, the presets' loudness, figs 5.2 and 9.3 to 9.6 of the manual number for number, sync locking, tuning, all 42 scales against a second copy of the manual's tables, every Order
   position, the UFG, the positions, aliasing, clicks, repeatability, extremes and the limiter, CPU limits.
2. **Plugin-layer check** (`KayakCheck`, Linux, no host): the control list against `check/golden/layout-0.1.0.txt`, saved
   projects of every version, the presets, the pattern and its buttons, MIDI, repeat bounces, the panel at every zoom, text fit and overlaps, drawing cost, heavy automation. The
   run uploads **panel-pictures**.
3. **macOS build**: AU and VST3, universal, macOS 11 or newer, ad-hoc signed; Apple's **auval** and **pluginval** are
   hard gates. Then the package with the shared installer (checked byte-identical) and INSTALL.txt.

## Reused code and credits

- From **TZULATOR** (particledots): repo layout, workflow, down-filter, panel drawing method and controls, installer.
- From **Anamnesis** (particledots): the panel's colours, fonts and lamps (`Style.h`).
- **Tally** by Tim Cox (github.com/timncox/tally-alchemy, MIT) was read as reference. The idea of one set of amounts per
  Morph position, blended round the ring, comes from there. No Tally code is used.
- Fonts: Space Grotesk and Marcellus, SIL Open Font License (`plugin/Fonts`).

## Folders

| Folder | What it is |
|---|---|
| `engine/` | The audio engine. Plain C++, no plugin code. |
| `plugin/` | What Logic sees, the list of controls (`Parameters`), and the panel. |
| `check/` | `KayakCheck` and its stored references (`golden/`). |
| `docs/` | The approved plan and draft panel. |
| `prototype/` | The throwaway program behind the approval samples, with the milestone 2 and 3 experiments. |
| `tools/install/` | The same installer as the other particledots plugins (unchanged). |

## Notes

- Fixed identifiers (never to be changed): name Kayak Ummulator, bundle id `com.particledots.kayakummulator`,
  manufacturer code `Pdot`, plugin code `Kyak`, AU type instrument (`aumu`).
- The 56 controls are fixed from 0.1.0; new ones can only be added at the end.
- The presets are in `engine/include/kayak/Presets.h`. New ones only at the end of the list: projects save the number.
- Double-click a knob to return it to its default (the Morph knob: to the nearest position); hold Shift for finer moves.

## Test results

**0.2.0 (milestone 2), 2026-12-30: works.** Tested in Logic on the Intel Mac: all eight test steps as described (a
milestone 1 project, the pattern screen, a pattern as a tune, New All and Undo, Chance and Smooth, Damped / Pulsar,
Stretch, saving and reopening).

**0.1.0 (milestone 1), 2026-12-30: works.** Tested in Logic on both Macs (M4 Mac mini, macOS Tahoe, Logic Pro 11.2.2, and
an Intel Mac, macOS 12.7.8, Logic Pro 10.7.8), build of commit 9889a92 (Actions run 52857046681). Reported: all fine on
both. The test list was: install and first sound; Depth, Shift and Shape; the three Morph positions; the UFG moving
Shape; Freq on a scale; Drone; save and reopen.
