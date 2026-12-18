# Macro Osc

**24 synth models and 384 playable patches for the Polyend Tracker+ and Tracker Mini.**
Macro Osc runs on [Tracker Community Edition v1.1.1](https://github.com/polyend/tracker-ce/releases/tag/v1.1.1). It makes every sound on the Tracker, without samples.

## Hear one note turn into a fill

[**Listen to Dungeon Run** · 12 seconds, MP3](docs/audio/dungeon-run.mp3?raw=true)

[![Dungeon Run at 120 BPM. At 0:00, eight notes take eight steps. At 0:04 they take six steps. At 0:08 they take four.](docs/audio/dungeon-run.svg)](docs/audio/dungeon-run.mp3?raw=true)

Hold one note in **24 Chiptune → Dungeon Run**. Turn **M6 · Fill** up to double the speed of the arpeggio. The notes get shorter, but the chord stays the same. For a one-bar pattern, raise M6 over the last four steps and reset it to zero on the downbeat.

Every factory patch gives M6 a different job. Each clip plays the same phrase three times, at **0%, 50% and 100%**.

| Listen | Model | What M6 does |
|---|---|---|
| [Saw Pad](docs/audio/saw-pad.mp3?raw=true) | 01 Virtual Analog | **Bloom** opens up the pad and brings out the movement between the oscillators. |
| [Banjo Roll](docs/audio/banjo-roll.mp3?raw=true) | 12 Inharm String | **Flurry** speeds up the picking and the pitch changes together. |
| [Metal Hat](docs/audio/metal-hat.mp3?raw=true) | 16 Hi-Hat | **Rush** turns a single hit into a short roll above 50%. |
| [Velvet Vibes](docs/audio/velvet-vibes.mp3?raw=true) | 20 6-Op FM 2 | **Shimmer** brings out the high overtones and makes them pulse faster. |

## Install on your Tracker

[Build the plugin and presets](docs/build.md), then back up your SD card. Copy both items from the same build:

| From your computer | To the SD card |
|---|---|
| `build/MACRO.psyn` | `/System/Synths/MACRO.psyn` |
| `build/presets/MACRO/` | `/System/Synths/Patches/MACRO/` |

Eject the card, insert it into the Tracker and select **Macro Osc** on a synth track. The standard CE firmware has everything you need.

**Upgrading?** Keep a copy of your own patches and the old bank. If a pattern uses the old M6 mapping, loading a new preset will change what that automation does.

## Make your own patch

Pick a model under **Osc**. Try **Main** and **Aux** under **Voice** before you start editing. On Chiptune, for example, Aux gives you the bass part.

Choose **LPG Gate** for a pad or **LPG Ping** for a pluck. Use **Env 1** to shape the volume in Gate mode. Route a tempo-synced LFO to **Trigger** to play a repeating rhythm from a held note.

[Controls and modulation](docs/controls.md) · [Build, audition and test](docs/build.md) · [Factory macro mappings](tools/performance.py)

Macro Osc uses Emilie Gillet’s Plaits DSP and stmlib, plus Polyend’s wavetable envelope shapes. See the [credits and license notices](third_party/mi/NOTICE.md).
