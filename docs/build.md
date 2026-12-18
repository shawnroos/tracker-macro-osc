# Build Macro Osc

[Back to Macro Osc](../README.md)

## Build on macOS

Install Git, Make, Python 3 and the Xcode command line tools (Clang with C++20 support).
Download and extract the [GNU Arm Embedded Toolchain 10.3-2021.10](https://developer.arm.com/downloads/-/gnu-rm/10-3-2021-10).
The CE SDK’s C++ bridge does not compile with GCC 15.

From the root of this repository, run these commands once. Replace the example path with
the directory that contains `bin/arm-none-eabi-g++`.

```sh
mkdir -p vendor
git clone --depth 1 --branch v1.1.1 https://github.com/polyend/tracker-ce.git vendor/tracker-ce
ln -s /absolute/path/to/gcc-arm-none-eabi-10.3-2021.10 vendor/agt-10.3
```

Build the plugin and its matching patch bank:

```sh
make
make presets
```

[Copy both to the SD card](../README.md#install-on-your-tracker). The preset ZIP contains
the `MACRO/` patch folder only. It does not include the plugin.

> **Warning:** `make install` replaces the factory folder with `rsync --delete`.
> It removes personal patches from that folder and overwrites files with matching names.
> Back up the card first. Prefer the manual copy if you have edited patches.

## Audition the bank

Open `build/presets/index.html` in a browser. Select **0%**, **50%** or **100%**
beside a patch. Each button starts a new performance of the same phrase at a fixed M6 value.
You can run `make presets` without an ARM compiler or a connected Tracker.

The generator uses the firmware’s patch decoder and the host build of the synth.
It sets the level at the preview pitch and checks peaks one octave above and below.
See [how to check M6 across registers](solutions/workflow-issues/check-m6-across-registers.md)
when changing a patch. Keep any previews you want to compare outside `build/presets/`.
The next run replaces that directory.

## Checks

| Command | What it checks |
|---|---|
| `make check` | Runs the host tests, tuning probe and wavetable comparison. |
| `make host-test` | Exercises the plugin through the firmware C ABI, including all 56 modulation routes, envelopes, retriggering, voice sleep and editor layout. Writes WAVs to `build/host/models/`. |
| `make probe` | Measures tuning for all 24 models at 44.1 kHz. |
| `make parity` | Compares 32,768 wavetable entries and 5,817,600 evaluation points with CE. |
| `make mutate` | Introduces 23 faults one at a time and checks that each fails the expected test. |

The host uses stmlib’s portable C paths. Check the ARM build on the Tracker for live
automation, polyphony and processor load.

## Patch compatibility

Keep instrument type ID **700**. The firmware assigns IDs to type-zero plugins in
filename order. Adding another plugin can change those IDs and break saved projects.

Keep the model menu order and the 52 parameter positions in
[`macro_params.h`](../engines/macro_params.h). Append new parameters only.
The firmware adds Voice Sleep after the last parameter. Earlier development patches
with a different layout need regeneration.

## Source map

| Path | Contents |
|---|---|
| [engines](../engines/) | Parameter table, voice, amp, envelopes and LFOs |
| [tools/presets.py](../tools/presets.py) | Core patches, encoder, level checks and audition page |
| [tools/showcase.py](../tools/showcase.py) | Ten Showcase patches per model |
| [tools/performance.py](../tools/performance.py) | M6 labels and targets |
| [host-test](../host-test/) | Firmware test host, audio tests and tuning probe |
| [third_party/mi](../third_party/mi/PATCHES.md) | Local changes to Plaits and stmlib |
| [third_party/polyend](../third_party/polyend/) | Wavetable shapes and CE license |

## Wavetable tile icons

Macro Osc uses the standard CE icons. The separate [Tracker+ icon experiment](../firmware/)
changes the firmware, not the plugin. Neither `make` nor `make presets` builds it.
The custom firmware has not been verified on hardware. Use the standard CE release for normal use.
