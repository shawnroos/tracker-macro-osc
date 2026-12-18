# Macro Osc

Macro Osc brings all 24 synthesis models from Emilie Gillet’s **Plaits** to the **Polyend Tracker+ and Tracker Mini**. It runs as a native synth plugin on [Tracker Community Edition v1.1.1](https://github.com/polyend/tracker-ce/releases/tag/v1.1.1). The Tracker generates the sound in real time, without samples.

Choose a model to change how the instrument makes sound. Start with detuned saw waves, pluck a virtual string, or play a whole chord with one note. There are **384 factory patches**, 16 for each model.

## Hear the synth

[**Listen to seven patches in 26 seconds** · Stereo MP3](docs/audio/macro-osc.mp3?raw=true)

| Time | Patch | What you hear |
|---|---|---|
| 0:00 | Saw Pad | Detuned virtual analog oscillators with a slow attack |
| 0:04 | Velvet Vibes | The bright strike and soft decay of six-operator FM |
| 0:07 | Banjo Roll | A simulated string picked in rhythm |
| 0:11 | Warehouse | A kick drum with a sharp pitch drop |
| 0:14 | Speak Sequence | A voice synthesizer stepping through syllables |
| 0:18 | Glass Orchard | A cloud of tiny, ringing impulses |
| 0:22 | Dungeon Run | A chiptune arpeggio built from a minor seventh chord |

## Shape the sound

Every model uses the same three controls: **Harmonics**, **Timbre** and **Morph**. What they do depends on the model. On **Chords**, Harmonics selects the chord. On **Wavetable**, Timbre and Morph move across a grid of waveforms. On **Bass Drum**, Morph sets the decay.

Each model has **Main** and **Aux** outputs. Listen to either, mix them, or send one to each stereo channel. On **Dungeon Run**, Main plays the arpeggio and Aux plays the bass.

Use the **low-pass gate** to shape each note. Choose **Gate** for a sustained pad or **Ping** for a short pluck.

Two envelopes and two tempo-synced wavetable LFOs give each patch eight modulation routes. Try routing an LFO to **Trigger** to repeat a pluck, then use the second LFO to change its pitch. Hold one note to hear the pattern.

## Install on your Tracker

[Build the plugin and presets](docs/build.md), then back up your SD card. Copy both items from the same build:

| From your computer | To the SD card |
|---|---|
| `build/MACRO.psyn` | `/System/Synths/MACRO.psyn` |
| `build/presets/MACRO/` | `/System/Synths/Patches/MACRO/` |

Eject the card, insert it into the Tracker and select **Macro Osc** on a synth track. The standard CE firmware has everything you need.

**Upgrading?** Back up your own patches and keep the previous bank for songs that use its [macro assignments](docs/controls.md#macros).

[Controls and modulation](docs/controls.md) · [Build and audition the bank](docs/build.md) · [Credits and licenses](third_party/mi/NOTICE.md)
