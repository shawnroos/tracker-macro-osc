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
That code is MIT licensed under Part 1 of `third_party/polyend/LICENSE.tracker-ce`, subject to
the Part 2 conditions in the same file. Part 2 expressly permits reusing individual components
and selling custom .psyn plugins.
