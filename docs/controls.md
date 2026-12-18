# Macro Osc controls

[Back to Macro Osc](../README.md)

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

## Envelopes

* Env 1 **ADSR**: attack, decay to sustain while held, release.
* Env 1 **AD**: one-shot attack and decay; note length is ignored. When it drives the amp, the
  note fades out (over Release) once the envelope has finished, even with the key held.
* Env 1 **AR**: attack to full, hold while held, release (Sustain is ignored).
* Env 1 **AD Loop**: attack and decay repeat while the key is held, then release.
* Env 2 is the Tracker's WT Env: the chosen shape over WT Duration, shaped by WT Warp X/Y.
  WT Sustain Off is one-shot; 1-99% holds at that point while the key is held and continues
  on release. After the shape ends it holds its final point.

## Modulation

Every input the hardware module takes as CV is a destination for both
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

## Amp mode

* **LPG Gate** (default): Env 1 drives Plaits' LEVEL input, so notes sustain and the low-pass
  gate brightens and darkens with the envelope. A fade follows Env 1 Release, so the LPG's
  vactrol tail (over 1.5 s at LPG Decay 50%) does not outlast it. Level modulation also goes
  through the vactrol: for deep tremolo, set LPG Decay low.
* **LPG Ping**: the module's classic plucked strike. Note length is ignored. LPG Decay and
  Colour shape the sound. Long decays are long: at LPG Decay 80% the gate takes about 9 s
  to close.

## Macros

A new patch starts with these macros: Harmonics, Timbre, Morph, LPG Decay, LPG Colour, Plaits Env > Timbre. Velocity
scales Volume. Shift + Init Patch randomizes the patch.

Each model folder has six Core presets and ten Showcase presets. On Showcase patches,
M1–3 follow the oscillator controls, M4 adjusts motion and M5 changes the envelope duration or LFO rate.

### M6 performance control

Each factory patch gives M6 a musical gesture. It moves two to five controls together.
Start at zero to hear the original patch. The clips below play the same phrase at 0%, 50% and 100%.
Clock changes follow the Tracker’s step divisions. They do not slide continuously.

[**Listen to Dungeon Run** · 12 seconds, MP3](audio/dungeon-run.mp3?raw=true)

[![Dungeon Run at 120 BPM. At 0:00, eight notes take eight steps. At 0:04 they take six steps. At 0:08 they take four.](audio/dungeon-run.svg)](audio/dungeon-run.mp3?raw=true)

Hold one note in **24 Chiptune → Dungeon Run**. Raise M6 over the last four steps of a pattern
and reset it to zero on the downbeat. The arpeggio speeds up and the notes get shorter,
but the chord stays the same.

| Patch | M6 | What to try |
|---|---|---|
| Dungeon Run | Fill | Hold a note. The eight-pulse cycle goes from 8 to 6 to 4 steps as the notes shorten. |
| [Banjo Roll](audio/banjo-roll.mp3?raw=true) | Flurry | Speed up both the picking and the pitch pattern. |
| [Saw Pad](audio/saw-pad.mp3?raw=true) | Bloom | Hold through the attack to hear the growing detune and shape movement. |
| [Metal Hat](audio/metal-hat.mp3?raw=true) | Rush | Tap once. Above 50, a short burst of extra strikes kicks in. |
| [Velvet Vibes](audio/velvet-vibes.mp3?raw=true) | Shimmer | Bring out brighter FM overtones and accelerate their movement. |
| Rubber Octave | Growl | Push the bass into sync without changing the octave sweep. |
| Speak Sequence | Babble | Speed up the syllables and change the vocal tone. |
| Bowed Metal | Tension | Increase inharmonicity and bow movement. |

M6 replaces the previous Octave, LPG or Pitch Bend assignment. Keep the original patches
for songs that automate those controls. See the [full list of mappings](../tools/performance.py).
