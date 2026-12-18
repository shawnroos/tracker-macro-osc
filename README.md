# Macro Osc for Polyend Tracker CE

A `.psyn` synth engine for Tracker+ and Tracker Mini running Community Edition firmware
(built and tested against CE v1.1.1). It ports the open-source Plaits macro-oscillator DSP
by Emilie Gillet (MIT). It has 24 models: virtual analog, waveshaper, FM, formant, additive,
wavetable, chords, speech, swarm, noise, particle, inharmonic string, modal, three drums,
VA with filter, phase distortion, three 6-op FM banks, wave terrain, string machine and chiptune.

"Mutable Instruments" and the module's name are trademarks. Following the upstream guidance,
this port uses neither name in the UI (see `third_party/mi/NOTICE.md`).

## Install

1. `make` builds `build/MACRO.psyn`.
2. With the Tracker's SD card mounted at `/Volumes/TRACKER_P`, run `make install`. It copies
   the file to `/System/Synths/MACRO.psyn` and verifies the copy.
3. On the Tracker, select a synth track. **Macro Osc** appears in the synth engine list.

## Controls

| Page | Controls |
|---|---|
| Osc | Model, Harmonics, Timbre, Morph, Tune, Fine; Output (Main / Aux / Mix / Main-L Aux-R), Volume |
| Mod | Env > Pitch, Env > Timbre, Env > Morph (Plaits' internal decay envelope, bipolar) |
| LPG | Amp Mode, LPG Decay, LPG Colour |
| Env | Attack, Decay, Sustain, Release (used in LPG Gate mode) |

**Amp Mode**
* **LPG Gate** (default): an ADSR drives Plaits' LEVEL input, so notes sustain and the
  low-pass gate brightens and darkens with the envelope. Release is exact. A release-only
  fade cuts the vactrol tail.
* **LPG Ping**: the module's classic plucked strike. Note length is ignored. LPG Decay and
  Colour shape the sound.

Macros 1 to 6: Harmonics, Timbre, Morph, LPG Decay, LPG Colour, Env > Timbre. Velocity
scales Volume. Shift + Init Patch randomizes the patch.

## Build requirements

* Arm GNU Toolchain **10.3-2021.10** at `vendor/agt-10.3/` (a symlink). GCC 15 fails to
  compile the SDK's C++ bridge.
* A `polyend/tracker-ce` checkout at tag `v1.1.1` in `vendor/tracker-ce/`.

## Tests

* `make probe`: tuning of all 24 Plaits models at 44.1 kHz (raw DSP).
* `make host-test`: runs the engine on macOS through the same C plugin ABI the firmware uses.
  It checks metadata, sound and tuning for every model, voice sleep in both amp modes,
  retriggering, randomizer ranges and relative CPU. It writes one WAV per model to
  `build/host/models/` plus `build/host/demo.wav`.
