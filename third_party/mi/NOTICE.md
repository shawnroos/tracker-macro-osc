# Third-party code: Mutable Instruments Plaits and stmlib

The code in this folder is by Emilie Gillet and was released under the MIT License.
The original copyright and permission notices remain in every source file.

| Component | Upstream | Commit | Licence |
|---|---|---|---|
| `plaits/` (DSP + resources) | https://github.com/pichenettes/eurorack | `f4cfa76` (2026-10-12) | MIT. The README says "Code (STM32F projects): MIT license". Plaits is an STM32F project. |
| `stmlib/` (dsp + utils) | https://github.com/pichenettes/stmlib | `e3bd7c9` (2023-05-30) | MIT (`stmlib/LICENSE`) |

Local changes are listed in `PATCHES.md`.

## Trademark guidance from the upstream README

> **Mutable Instruments is a registered trademark.**
> The name "Mutable Instruments" should not be used on any of the derivative works you create from these files.
> We do not recommend you to keep the original name of the Mutable Instruments module for your derivative works.

So this engine ships as **"Macro Osc"** (code name `MACRO`). The upstream module name is not used in any user-facing text.

# Third-party code: Polyend Tracker CE wavetable envelope shapes

`third_party/polyend/wt_envelopes.h` ports the shape generator, Warp X/Y evaluation and user
.wav rules from polyend/tracker-ce v1.1.1 `core/source/mtWavetableEnvelopes.cpp`,
Copyright (c) 2020-2026 Polyend Sp. z o.o. and Polyend Tracker Community Edition Contributors.
That code is MIT licensed under Part 1 of `third_party/polyend/LICENSE.tracker-ce`, and the
copyright notice, that permission notice and the Part 2 conditions are kept in that file. Part 2,
section 1 of the licence says, verbatim:

> (b) Selling Custom `.ptfx` & `.psyn` Plugins:
>     Building, distributing, and selling custom `.ptfx` Sample Editor plugins
>     built with `editor-fx-sdk/` or custom `.psyn` synthesizer plugins built
>     with `synth-plugin-sdk/` (commercially or non-commercially, excluding the
>     proprietary factory `.psyn` binaries in `synth/prebuilt/`) is EXPRESSLY
>     PERMITTED under the pure MIT License in Part 1.
> (c) Reusing Code, Drivers, DSP, and Open Synth Engines in Other Projects:
>     Reusing, modifying, or incorporating individual components, drivers,
>     DSP algorithms, UI helpers, SDKs, or open-source C++ synth engines
>     (such as `synth-plugin-sdk/engines/`) into your own open-source or commercial
>     software [...] is EXPRESSLY PERMITTED [...]

`make parity` checks the port against the firmware's own code: it extracts the firmware's
generator and evaluation functions from `vendor/tracker-ce`, builds an independent bank, and
compares every table entry and the evaluated output over every shape, 101 phases and all 225
Warp X/Y pairs.
