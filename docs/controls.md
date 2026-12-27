# TRASH controls

[Back to TRASH](../README.md)

Start with **Saw Pad**. Open **Timb** and change **^2 Env 2** from +10% to +50%.
To repeat the sweep, open **Env**, scroll to **2 Loop**, select **On**, then set
**2 Sync (steps)** to **8**. Hold a note. At 120 BPM the sweep repeats once a second.

## Patch editor

| First tile | Second | Third | Fourth |
|---|---|---|---|
| Model | Harm | Timb | Morph |
| Pitch | Amp | Env | Lfo |
| Voice | M1 | M2 | M3 |
| M4 | M5 | M6 | M7 |

In the macro list, `^` marks an envelope and `~` marks an Lfo. The number identifies the source.
For example, **Timb ^2 Env 2** is the Env 2 depth on Timbre. **Timb Hit** is the Hit amount on the same page.

Choose what you want to change, then set an amount for **Env 1**, **Env 2**, **Lfo 1** or
**Lfo 2**. Zero disconnects the source. Negative amounts reverse its effect. Each source
can reach all seven destinations at once. A new patch starts with Env 2 moving Timbre by +30%.

* **Model → Type** selects the oscillator. Modulation takes effect at the next strike.
* **Harm**, **Timb** and **Morph → Amount** set its three main controls.
* **Pitch** sets Tune and Fine. Full modulation depth is 24 semitones in either direction.
* **Amp** sets the low-pass gate, **Level** and **Trigger**. The sequencer starts the note.
  A rising signal at Trigger strikes the voice again. Try **Dungeon Run** with ~1Trigger < Lfo 1 at zero, then restore it to hear the arpeggio.
* **Voice** sets Output (Main, Aux, Mix or Main left/Aux right), Volume and Voice Sleep.

## Hit

Use **Hit** for a quick change at the start of each note. A Trigger also restarts it.
Turn **Pitch → Hit**, **Timb → Hit** or **Morph → Hit** up to start above the base value,
or down to start below it. The sound returns to the base value as Hit fades.

**Env → Hit Time** is the last control after Env 2. **Tail** links Hit to the
**Amp → Tail** knob. Choose a time in milliseconds to set the sweep separately. The time
is how long the sweep takes to fall to 10% of its initial depth. Pitch takes half that time.

Try **Wavefold Pluck**. Set **Tail** to 68% and **Timb → Hit** to +60%. Switch **Hit Time**
from **Tail** to about 25 ms. The tone settles quickly while the note rings on.

Two models use these controls differently:

* **Chiptune:** **Timb → Hit** sets the length of each arpeggio note. The centre sustains.
  Turn either way for shorter notes. On the positive side (**+Bass**), the bass fades too.
  On the negative side (**Lead**), only the lead fades. Below +5%, some bass sustains.
  In Pluck mode, TRASH fades out these sustained notes after key-up and any pending strikes.
  Hit Time still sets pitch and morph sweeps.
* **Speech:** above one third of the Harmonics range, **Pitch → Hit** controls **Inflection**
  and **Morph → Hit** controls **Speed**. **Timb → Hit** still follows Hit Time.

## Envelopes and LFOs

**Env** lists Env 1, Env 2 and Hit Time. **Lfo** lists Lfo 1 then Lfo 2.
**Parentheses** mark a stored setting that the current patch doesn't use. For example,
choose Sine and the Frame value appears in parentheses. Switch back to a wavetable
and the same frame works again. You can edit the value in either case.

Stock CE keeps all rows visible. It refreshes a value when you select its row and the
whole list when you reopen the section. The labels reflect the patch settings, not
live modulation or macro movements.

Both envelopes offer **ADSR**, **AD** and **AR** as well as every LFO wave.
**Loop** is a separate switch for each envelope. It repeats the shape while you hold the note.

| Wave | Loop off | Loop on |
|---|---|---|
| ADSR | Attack, decay to Sustain, hold, release | Attack, decay to Sustain, release and repeat without holding |
| AD | One attack and decay, even on a short note | Repeat attack and decay. Release on note-off |
| AR | Attack, hold at full level, release | Alternate attack and release |
| Classic or WT | Play once over Duration. Optional Hold pauses at 1–99% until note-off | Repeat over Duration (Sync = Free) or at the selected step division. Ignore Hold |

Stage envelopes use their own times, not Sync. In Env 1 mode, Env 1 also controls amplitude.
On a one-shot wave the amp fades at note-off or at the end of the wave, whichever comes first.
Env 2 can hold its final value as a modulation source. A looping wave stops on note-off.

### Wave and Frame

* **Classic**: Sine, Triangle, Saw Up, Saw Down, Square or Sample & Hold (eight random steps per cycle). Ignore Frame.
* **WT**: choose Decay, Hump & Bell, Bounce, Pulses, Skew Triangle, Damped, Chirp or Steps.
  Choose **Frame** 1–16 within the family. For example, WT Pulses frame 10 is F 058, eight narrow pulses.
* **User**: select a group of 16 slots, then its frame. User 017–032 frame 1 is U 017.
  CE-compatible WAVs load once from `/System/Envelopes/` when the plugin builds its metadata.
  Empty slots use generated shapes. `make parity` checks the generated bank against CE.

**X Warp** changes timing within a wave. **Y Warp** bends its level curve; −7 inverts it.
LFO **Polarity** selects unipolar (0 to 1) or bipolar (−1 to 1). **Retrig** = Note restarts
the LFO per note. Free continues between notes but pauses when the voice sleeps.
The plugin receives tempo, not song position.

**Sync (steps)** has 33 synced lengths, from 512 steps to 1/64 step. One step lasts 15 / BPM seconds.
At 120 BPM, 192, 256, 384 and 512 steps last 24, 32, 48 and 64 seconds respectively.

### Patches to try

* **Gate Runner** and **Tunnel Pulse** loop a WT shape on Env 1 at two and three steps respectively.
* **Glass Pad** uses a second AR envelope for a slower rise in Harmonics. **Wah Lead** uses AD to move Morph at the start of the note.
* **Swell Strings** repeats a four-second Env 2 sweep. **Tidal Lock** layers a 12-step sine envelope over two LFOs.
* **Stepped Table** and **Random Filter** use built-in Sample & Hold instead of relying on the contents of a user slot.
* **Ice Pad**, **Asym Drone**, **Drone Tunnel** and **Terrain Pad** use the four longest LFO rates.

## Amp

* **Env 1** (default): Env 1 opens the low-pass gate. **Level** modulation adds to
  Env 1. **Env 1 Release** controls the final fade, even for one-shot shapes.
* **Pluck**: the gate opens once per strike and closes on its own. Hold the key or tap it
  for the same decay. If you set any **Level** amount, the display reads **Pluck via Level**.
  The routed signal replaces the automatic strike. Set all four Level amounts to zero
  to restore it.

After key-up in Pluck mode, LFOs stop driving Level and Trigger. A one-shot envelope
can still play the rest of a burst. Its final value cannot hold Level open or start
another strike. Other destinations can still use that value.

**Tail** sets how long the gate rings. **Brightness** changes how much high end you hear
as it closes. For deep tremolo, use a short Tail.

Inharm String, Modal, the drums, the three 6-Op FM models and Chiptune shape their own
volume. They bypass the low-pass gate. On these models, **Hit only** means Tail still
sets the timing of a linked Hit. If you route modulation to Model, the gate controls
stay available because the next strike can switch oscillators.

## Macros

A new patch starts with Harmonics, Timbre, Morph, Tail, Bright and Hit Tone. Bright controls Brightness. Hit Tone controls Timb → Hit. Saved patches keep their own macro names. Velocity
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

See the [full list of mappings](../tools/performance.py).
