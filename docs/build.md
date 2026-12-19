# Build TRASH

[Back to TRASH](../README.md)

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
the `TRASH/` patch folder only. The plugin is `build/TRASH.psyn`, separate from `build/presets/TRASH-384.zip`.

For a fresh card, `make install SD=/Volumes/TRACKER_P` rebuilds both files,
checks for conflicting instrument IDs, then stages and checks the bank before
activating the plugin. It refuses an existing TRASH bank or plugin. For an
upgrade, back up the matching plugin and bank off the card first. Move them
out of the synth folders, then install. Eject the card before you unplug it.

`make clean` keeps local archives in `build/banks/` and `build/firmware/`.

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
| `make host-test` | Exercises the plugin through the firmware C ABI, including all 28 modulation routes, envelopes, independent Hit timing, retriggering, voice sleep and context-sensitive editor values. Writes WAVs to `build/host/models/`. |
| `make probe` | Measures tuning for all 24 models at 44.1 kHz. |
| `make parity` | Compares 32,768 wavetable entries and 5,817,600 evaluation points with CE. |
| `make mutate` | Introduces faults one at a time and checks that each fails the expected test. |

The host uses stmlib’s portable C paths. Check the ARM build on the Tracker for live
automation, polyphony and processor load.

## Patch compatibility

Keep instrument type ID **700**. The firmware assigns IDs to type-zero plugins in
filename order. Adding another plugin can change those IDs and break saved projects.

The plugin defines 81 parameters in [macro_params.h](../engines/macro_params.h).
Hit Time is ID 80. The firmware adds Voice Sleep at ID 81. Patches and macro targets store parameter IDs,
not names. If you change their order, regenerate the bank and install it with the matching
plugin. Older development patches are incompatible with this layout.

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

TRASH uses the standard CE icons. The separate [Tracker+ icon experiment](../firmware/)
changes the firmware, not the plugin. Neither `make` nor `make presets` builds it.
The custom firmware has not been verified on hardware. Use the standard CE release for normal use.
