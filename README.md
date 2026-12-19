# TRASH

TRASH is a native synthesizer for **Polyend Tracker+ and Tracker Mini**. It brings all 24 models from Emilie Gillet’s **Plaits** to [Tracker Community Edition v1.1.1](https://github.com/polyend/tracker-ce/releases/tag/v1.1.1).

Play a chord with one note, bow a virtual string, or turn a kick into a bass line. The Tracker generates each sound in real time. Start with **384 factory patches**, 16 per model. No sample pack or custom firmware build required.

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

## Play your first patch

Load **24 Chiptune → Dungeon Run** and hold one note. You hear a minor seventh arpeggio. Turn **M6 (Fill)** from 0% to 100%. The same eight notes now fit into four pattern steps instead of eight.

Open **Voice → Output**. **Main** plays the arpeggio, **Aux** plays the bass, and **Main/Aux** puts one on each stereo channel.

## Shape the sound

Every model has three main controls: **Harmonics**, **Timbre** and **Morph**. Their jobs change with the model. On Chords, Harmonics selects the chord. On Wavetable, Timbre and Morph move across a grid of waves. On Bass Drum, Morph sets the decay.

To change what moves a control, open that control. **Timbre**, for example, shows its base value and the depth of each envelope and LFO. Set a depth to zero to disconnect it or use a negative value to reverse it.

| Try this patch | What to change |
|---|---|
| **01 Virtual Analog → Saw Pad** | Under **Timbre**, raise **Env 2 > Timbre** from +10% to +50%. Then [loop the sweep](docs/controls.md#trash-controls). |
| **02 Waveshaper → Wavefold Pluck** | Set **Amp → Tail** to 68%. Change **ENVs → Hit Time** from **Follow Tail** to about 25 ms. The tone settles while the note rings on. |
| **22 Wave Terrain → Terrain Pad** | Hold a note and listen to **Morph**. At 120 BPM, its 512-step LFO cycle takes 64 seconds. |

**Amp** controls how the note rings out. Choose **Follow Env 1** for a sustained sound or **Pluck** for a single strike. **Hit** adds a pitch bend or a change of tone at the start of each strike.

Both envelopes and both LFOs support classic waves and wavetables. Each envelope also offers ADSR, AD and AR shapes. [Explore the controls](docs/controls.md) or [hear five performance macros](docs/controls.md#m6-performance-control).

## Install on your Tracker

This repository contains the source. [Build the plugin and presets](docs/build.md), then back up your SD card, including any patches you edited.

> **Upgrading from Macro Osc?** Remove `MACRO.psyn` from the card before you install TRASH. Both use instrument ID 700. A saved project that uses ID 700 now loads TRASH. Projects with the earlier parameter layout are incompatible. To play those projects, restore the matching MACRO plugin and bank together on a separate card.

Copy both items from the same build. The preset ZIP contains only the patches.

| From your computer | To the SD card |
|---|---|
| `build/TRASH.psyn` | `/System/Synths/TRASH.psyn` |
| `build/presets/TRASH/` | `/System/Synths/Patches/TRASH/` |

Eject the card, insert it into the Tracker and select **TRASH** on a synth track. The standard CE firmware has everything you need.

[Controls and modulation](docs/controls.md) · [Build and audition the bank](docs/build.md) · [Credits and licenses](third_party/mi/NOTICE.md)
