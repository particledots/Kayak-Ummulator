# Changelog

## 0.3.0: milestone 3 (tested in Logic on the Intel Mac 2026-12-30: works)

- The whole Morph ring: FMNT, FBPM2, 2OP2, XPM2 and Asym, and everything between them. The ring has no end: FBPM goes over
  FMNT to FBPM2. **Asym Side** works.
- 20 presets, each with its own pattern, as loud as Init. Choosing the preset that is already shown brings it back as it was.
- From XPM over 2OP to FBPM every sample is the same as in 0.2.0 (the build checks this).
- Known change: where a **Morph Amount** pushed past XPM or FBPM, 0.2.0 stopped there; now the sound goes on round the ring.
  The same for a Morph value outside XPM to FBPM that was set in Logic instead of on the panel (0.2.0 played the nearest end).

## 0.2.0: milestone 2 (tested in Logic on the Intel Mac 2026-12-30: works)

- The delta-sigma pattern generator: 32 steps made from running totals of the Mod, clocked by the UFG. Length, Smooth,
  Chance, New Step, New All, Undo (1024 edits), the pattern's screen. The pattern is saved with the project.
- **D-S** works as a source everywhere: pitch, Morph, Shift, Depth, Shape, the Mod.
- Skew Mod (the pattern tilts the UFG) and Q-Trig (each new note of the scale starts the UFG again).
- Stretch: spreads the harmonics of Shift and Shape, 1x to 6x, as in fig. 5.2 of the manual.
- Damped / Pulsar: the UFG pulls the oscillator into step, from a soft glide to hard sync, and gates it.
- With these controls at their defaults every sample is the same as in 0.1.0 (the build checks this).
- Known change: a 0.1.0 project that has an Amount turned up with its source on D-S (which did nothing then) now moves.

## 0.1.0: milestone 1 (tested in Logic on both Macs 2026-12-30: works)

- The oscillator (sine and cosine) with Shift, Depth and Shape at the FBPM, 2OP and XPM Morph positions and between them.
- The Mod (Harmonic, seven Orders, Detune, follows Root, OSC or UFG).
- The UFG (Time, Walk, Skew, four Shapes, Loop / One-shot, four trigger types) as a modulation source and as a sound.
- Root, Fine, Send and the 21 + 21 scales of the manual.
- One voice with Glide, Attack, Release, Velocity and Drone; three levels, Volume, Quality, safety limiter.
- The panel in the gold sections look, 900 x 806 units, Zoom 75 to 200%.
- The complete control list (56) is fixed from this version.
