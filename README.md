# Macro Osc for Polyend Tracker CE

A `.psyn` synth engine for Tracker+ and Tracker Mini running Community Edition firmware,
built against the CE v1.1.1 SDK. It ports the open-source Plaits macro-oscillator DSP by
Emilie Gillet (MIT) and adds two envelopes, two wavetable LFOs and CV-style modulation routing.
It has 24 models: virtual analog, waveshaper, FM, formant, additive, wavetable, chords, speech,
swarm, noise, particle, inharmonic string, modal, three drums, VA with filter, phase distortion,
three 6-op FM banks, wave terrain, string machine and chiptune.

"Mutable Instruments" and the module's name are trademarks. Following the upstream guidance,
this port uses neither name in the UI (see `third_party/mi/NOTICE.md`).

> **Status: verified on the Mac, through the same C plugin ABI the firmware uses.** Nothing in
> this repository records a run on a Tracker: loading, CPU load with several voices, the
> pages and the first-load scan for user wavetables are all unconfirmed on hardware.

## Install

1. `make` builds `build/MACRO.psyn`. `make presets` builds the 120 factory presets.
2. With the Tracker's SD card mounted at `/Volumes/TRACKER_P`, run `make install`. It does a
   clean build, copies the plugin to `/System/Synths/MACRO.psyn` and the presets to
   `/System/Synths/Patches/MACRO/`, compares every file, and removes the `._` files macOS
   leaves on the card (the Tracker would list them as patches).
3. On the Tracker, select a synth track and choose **Macro Osc**.

The plugin and its presets must be installed together: presets store parameters by position.

## Controls

The patch editor shows 8 tiles, then macros M1-M7:

| Tile | Controls |
|---|---|
| Osc | Model, Harmonics, Timbre, Morph, Tune, Fine |
| Voice | Output (Main / Aux / Mix / Main-L Aux-R), Volume, and the firmware's own Voice Sleep switch |
| Filter | The low-pass gate: Amp Mode, LPG Decay, LPG Colour |
| Mod | Plaits Env > Pitch/Timbre/Morph (the module's internal decay envelope); then for Env 1, Env 2, LFO 1 and LFO 2: Dest A, Amount A, Dest B, Amount B |
| Env 1 | The regular envelope: Type (ADSR, AD, AR, AD Loop), Attack, Decay, Sustain, Release. Drives the amp in LPG Gate mode |
| Env 2 | The wavetable envelope: WT Wave, WT Duration, WT Warp X, WT Warp Y, WT Sustain. Routed to Timbre at +30% by default |
| LFO 1 | A wavetable LFO: Wave (F 001-F 128, U 001-U 128), Rate (the Tracker's 29 tempo-synced rates, 128 steps to 1/64 step), Warp X, Warp Y, Polarity (Uni/Bi), Retrig (Free/Note) |
| LFO 2 | The same controls |

The firmware chooses each tile's icon and label from words in the section name; a plugin
cannot ship its own. The wavetable sections are named "WT Envelope", "WT LFO 1" and "WT LFO 2",
which stock firmware shows as Env 2, LFO 1 and LFO 2 with the standard icons.

**Envelopes**
* Env 1 **ADSR**: attack, decay to sustain while held, release.
* Env 1 **AD**: one-shot attack and decay; note length is ignored. When it drives the amp, the
  note fades out (over Release) once the envelope has finished, even with the key held.
* Env 1 **AR**: attack to full, hold while held, release (Sustain is ignored).
* Env 1 **AD Loop**: attack and decay repeat while the key is held, then release.
* Env 2 is the Tracker's WT Env: the chosen shape over WT Duration, shaped by WT Warp X/Y.
  WT Sustain Off is one-shot; 1-99% holds at that point while the key is held and continues
  on release. After the shape ends it holds its final point.

**Modulation.** Every input the hardware module takes as CV is a destination for both
envelopes and both LFOs, through two routes each (A and B, with bipolar amounts): **Pitch**
(V/OCT and FM, +/-24 semitones at full amount), **Harmonics**, **Timbre**, **Morph**, **Model**
(latched at each strike, as on the module), **Level** (opens the low-pass gate; in Ping mode,
routing Level replaces the strike, as patching LEVEL does on the module) and **Trigger** (a
rising edge strikes the voice). Every parameter can also be a Tracker macro target.

The LFO and Env 2 waves are the Tracker's wavetable envelope shapes. A plugin cannot read the
firmware's copy, so this one rebuilds them with Polyend's generator; `make parity` checks the
two banks match exactly. Your `/System/Envelopes/*.wav` files load into U 001-U 128 with the
firmware's rules, once, when the patch metadata is built (if the first Macro Osc patch is
slow to load, this is why). LFO rates follow the Tracker tempo (one step = 15 / BPM seconds).
Unlike the Tracker's own WT LFO, a plugin cannot see the song position: Retrig = Note restarts
the LFO on each note, Free runs on, and a Free LFO pauses while its voice sleeps.

**Amp Mode**
* **LPG Gate** (default): Env 1 drives Plaits' LEVEL input, so notes sustain and the low-pass
  gate brightens and darkens with the envelope. A fade follows Env 1 Release, so the LPG's
  vactrol tail (over 1.5 s at LPG Decay 50%) does not outlast it. Level modulation also goes
  through the vactrol: for deep tremolo, set LPG Decay low.
* **LPG Ping**: the module's classic plucked strike. Note length is ignored. LPG Decay and
  Colour shape the sound. Long decays are long: at LPG Decay 80% the gate takes about 9 s
  to close.

Default macros: Harmonics, Timbre, Morph, LPG Decay, LPG Colour, Plaits Env > Timbre. Velocity
scales Volume. Shift + Init Patch randomizes the patch.

## Presets

`tools/presets.py` defines 5 presets per model (120), each starting from what that oscillator
does, then adding the envelopes, LFOs, routes and six macros. `make presets` encodes them,
decodes every file with the firmware's own patch decoder, renders the decoded values through
the engine, levels them, and writes audition WAVs with an index page to `build/presets/`.

## Compatibility rules

* **Instrument type ID 700** (`TYPE_ID` in the Makefile). Saved patches and projects store it.
  With the SDK default of 0, the firmware numbers plugins in filename order, so installing or
  removing any `.psyn` that sorts earlier would renumber this engine; in the loader source of
  the v1.1.1 SDK, `MACRO.psyn` would also push Polyend's OXIDE from 100 to 101. (That assumes
  the shipped firmware matches that source; unchecked on a device.) Never change the ID.
* **Parameters are append-only.** Patches store parameters by position, and the firmware
  appends its Voice Sleep switch after the last one. `engines/macro_params.h` is the one table
  that defines them (52). Its layout was set on 18 Dec 2026, before any release; patches saved
  with earlier development builds do not load correctly. The Model menu order is part of the
  same contract.

## Source layout

| Path | What |
|---|---|
| `engines/macro_params.h` | The parameter table: IDs, ranges, defaults, formats, editor pages |
| `engines/macro_modulators.h` | Env 1, Env 2 (wavetable envelope), the wavetable LFOs |
| `engines/macro_osc.cpp` | The voice: notes, routing, the Plaits bridge, amp and sleep policy |
| `third_party/mi/` | Plaits and stmlib, with the local changes listed in `PATCHES.md` |
| `third_party/polyend/` | The Tracker's wavetable shapes, ported from the firmware source |
| `host-test/` | A fake firmware host (`harness.h`) and the tests that run the plugin through it |
| `tools/` | Preset builder, the plugin command-line tool it uses, patch decoder, parity and mutation checks |

## Build requirements

* Arm GNU Toolchain **10.3-2021.10** at `vendor/agt-10.3/` (a symlink). GCC 15 fails to
  compile the SDK's C++ bridge.
* A `polyend/tracker-ce` checkout at tag `v1.1.1` in `vendor/tracker-ce/`.

## Tests

* `make check` runs the three checks below.
  * `make host-test`: the plugin on macOS through the firmware's C ABI. Results are measured
    from the audio (level, pitch, strikes): every model's sound, tuning and sleep; tuning across
    notes and Tune/Fine; both amp modes; retriggering; waking from sleep; `reset()`; each
    envelope type; the wavetable envelope and LFOs at tempo; all 56 modulation routes; the
    values as displayed; page and tile layout; the randomizer. It writes one WAV per model
    to `build/host/models/`.
  * `make parity`: the ported Tracker wavetable shapes against the firmware's own code (all
    32,768 table entries and 5,817,600 evaluated points).
  * `make probe`: tuning of all 24 raw Plaits models at 44.1 kHz.
* `make mutate` breaks the engine 23 ways, one at a time, and confirms the tests fail each
  time with the expected message.

The host build uses stmlib's portable C paths (`-DTEST`); the ARM build uses inline
`ssat`/`vsqrt` instead, which these tests do not run.
