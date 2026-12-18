# Macro Osc for Polyend Tracker CE

A `.psyn` synth engine for Tracker+ and Tracker Mini running Community Edition firmware.
It is built against the CE v1.1.1 SDK.

> **Status: host-verified, not yet tested on a device.** The ARM build packages cleanly, and the
> engine passes the macOS harness (below) through the same C plugin ABI the firmware uses.
> Not yet confirmed on real hardware: that it loads and appears in the engine list, CPU
> load with several voices, and how the stereo output and pages look on the Tracker. It ports the open-source Plaits macro-oscillator DSP
by Emilie Gillet (MIT). It has 24 models: virtual analog, waveshaper, FM, formant, additive,
wavetable, chords, speech, swarm, noise, particle, inharmonic string, modal, three drums,
VA with filter, phase distortion, three 6-op FM banks, wave terrain, string machine and chiptune.

"Mutable Instruments" and the module's name are trademarks. Following the upstream guidance,
this port uses neither name in the UI (see `third_party/mi/NOTICE.md`).

## Install

1. `make` builds `build/MACRO.psyn`.
2. With the Tracker's SD card mounted at `/Volumes/TRACKER_P`, run `make install`. It does a
   clean build, copies the file to `/System/Synths/MACRO.psyn` and byte-compares the copy. The SDK docs give
   that folder as the plugin location for Tracker CE.
3. On the Tracker, select a synth track. According to the SDK docs, **Macro Osc** should
   appear in the synth engine list. This is untested on hardware.

### Instrument type ID

`MACRO.psyn` is built with a fixed instrument type ID of **700** (`TYPE_ID` in the Makefile).
Saved patches and projects store this ID. With the SDK default of 0, the firmware numbers
plugins in filename order: adding or removing any `.psyn` that sorts earlier would renumber
this engine. In the loader source of the v1.1.1 SDK, `MACRO.psyn` would also push Polyend's
OXIDE from 100 to 101. That assumes the shipped firmware matches that source; it has not
been checked on a device. **Never change
the ID after you have saved patches.** The same applies to the parameter order (IDs 0-17)
and the Model menu order: only ever append.

## Controls

| Tile (icon) | Controls |
|---|---|
| Osc (oscillator) | Model, Harmonics, Timbre, Morph, Tune, Fine |
| Mod (mod) | Env > Pitch, Env > Timbre, Env > Morph (Plaits' internal decay envelope, bipolar) |
| Filter (filter) | LPG section: Amp Mode, LPG Decay, LPG Colour |
| Env 1 (envelope) | Envelope section: Attack, Decay, Sustain, Release (used in LPG Gate mode) |
| Voice (gear) | Output (Main / Aux / Mix / Main-L Aux-R), Volume, and the firmware's own Voice Sleep switch |

The firmware chooses tile icons and labels from words in each section name; plugins cannot
ship their own icons.

**Amp Mode**
* **LPG Gate** (default): an ADSR drives Plaits' LEVEL input, so notes sustain and the
  low-pass gate brightens and darkens with the envelope. A release-only fade follows the
  Release time, so the LPG's vactrol tail (over 1.5 s at LPG Decay 50%) does not outlast it.
* **LPG Ping**: the module's classic plucked strike. Note length is ignored. LPG Decay and
  Colour shape the sound. Long decays are long: at LPG Decay 80% the gate takes about 9 s
  to close.

Macros 1 to 6: Harmonics, Timbre, Morph, LPG Decay, LPG Colour, Env > Timbre. Velocity
scales Volume. Shift + Init Patch randomizes the patch.

## Build requirements

* Arm GNU Toolchain **10.3-2021.10** at `vendor/agt-10.3/` (a symlink). GCC 15 fails to
  compile the SDK's C++ bridge.
* A `polyend/tracker-ce` checkout at tag `v1.1.1` in `vendor/tracker-ce/`.

## Tests

* `make probe`: tuning of all 24 Plaits models at 44.1 kHz (raw DSP).
* `make host-test`: runs the engine on macOS through the same C plugin ABI the firmware uses.
  It checks metadata, sound and tuning for every model, tuning across notes and Tune/Fine,
  voice sleep in both amp modes (including sparse models and slow Speech words),
  retriggering (also during release), waking from sleep from silence, `reset()` on patch
  load, the ADSR's Sustain level and Attack time, randomizer ranges and relative CPU. Each
  behaviour check was proven able to fail by mutating the engine (wrong sample rate, no
  retrigger re-arm, no release fade, silence-only sleep, no LPG reset on wake, no
  `reset()`, no word check, wrong LEVEL curve). Note: the host build uses stmlib's portable C paths (`-DTEST`). The
  ARM build uses inline `ssat`/`vsqrt` instead, which the host tests do not run. It writes one WAV per model to
  `build/host/models/` plus `build/host/demo.wav`.
