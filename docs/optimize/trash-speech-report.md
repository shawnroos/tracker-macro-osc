# TRASH: removing the Speech word-bank attack spike

Speak Sequence's first three-voice block went from **753,603 to 142,269 emulated ARM instructions** (−81.1%). With the other audio callbacks included, it went from 754,266 to 142,932. The second block stayed at 139,503. The comparison is against the [modulation optimization](trash-mod-report.md), not the older card image.

The largest peak across all 16 Speech presets fell from **755,158 to 217,884**. Synth Choir, which does not load words in this test, now sets that peak. These are counts for 128 samples, not cycles, CPU percentages or a guarantee of hardware playback.

| Three-voice preset | First block, before → after | Peak over 96 blocks, before → after |
| --- | ---: | ---: |
| Air Traffic | 755,158 → 143,821 | 755,158 → 144,820 |
| Speak Sequence | 753,603 → 142,269 | 753,603 → 145,443 |
| Numbers Game | 359,730 → 140,172 | 359,730 → 143,872 |
| Code Reader | 298,895 → 142,814 | 298,895 → 148,545 |
| Word Bank | 259,815 → 139,569 | 259,815 → 145,812 |

These five presets loaded word banks. The other eleven had unchanged peaks. Across the 1,536 Speech blocks, 131 improved and 1,405 tied.

## What changed

The first Speak Sequence block decoded the same 4,802 bytes three times. Loading bank 4 took 611,424 instructions across the three voices. The C++ compiler now decodes all five original compressed arrays into read-only frame and boundary tables. Each table includes one extra frame because `PlayFrame` reads both sides of the interpolation even for a discrete frame. No generated assets or extra build tools are required.

Each voice still selects its own bank and runs its own word position, timing, pitch, filters, noise and envelope. A change of bank, not a repeated note in the same bank, restarts the controller. The measured bank 3 → 4 switch during playback fell from 756,478 to 145,246 instructions. Switching away from Speech and back, explicit reset, staggered attacks, simultaneous different banks and sleep/wake were also checked.

**Why a bank change still copies 48 bytes.** Plaits engines reuse the same scratch space within a voice. On entry, the six-operator FM engine reads 12 floats at byte offset 384 before it writes its first accumulation block. Previously, those bytes came from Speech's decoded frames. Removing that write changed all three Speech-to-FM transitions even though all preset tests passed. In the emulator, substituting just those bytes in either direction restored or reproduced the difference on all three models. The final code copies only that slice on a bank change. It does not change FM or share writable memory between voices.

A second candidate restored the transitions but grew the voice object and raised both Hi-Hat peaks by 231 instructions. The final version uses 16-bit bank count and selection fields to keep the original ARM object layout. Both Hi-Hat traces now have identical costs to the reference.

## Verification

- A forced rebuild reproduced the packed image. The relocated read-only tables matched the original runtime decoder byte for byte: 2,512 frames, 92 words, 97 boundary indices. The packed image contains no runtime bank decoder. Native tests compare against original decoder hashes and check lookahead, independent selection, last-word access, reset and the FM handoff. Flipping one energy bit in each bank in a separate test build failed all five hash checks.
- All 59 original benchmark cases (48 presets across 24 models and 11 guards, 7,600 blocks) matched per-lane and mixed stereo, graph, activity, event history, patch data and reset behavior. Four blocks improved, the rest tied. Graph, reset and other callback costs were unchanged. Replays without instruction counting agreed for all 59 cases and all 16 Speech presets. The 16-preset survey overlaps the two Speech cases in that benchmark.
- Switching from Speech to each of the other 23 models and back matched across 736 blocks. Eleven additional control schedules covered 969 blocks with one to eight voices. No case increased its total render work, peak render work or peak with callbacks. In four live-control schedules, 214 individual blocks cost more, by **at most 44** instructions per block. In the four-voice sequence, peak render work still fell from 1,008,530 to 194,704. The eight-voice cold peak fell from 2,009,905 to 379,681.
- `make check` passed, including 28 modulation routes, Hit timing, clock, lifecycle, tuning and wavetable checks. All 384 patches round-tripped with unchanged parameters and macros. ID 700, 82 parameters, stereo, four voices by default and eight maximum are unchanged. No new real-time allocation or file access was observed. The emulator allowed only the original 230 optional-file probes during setup.

## Cost and limits

| Resource | Before | After |
| --- | ---: | ---: |
| Packed file | 252,732 B | 275,428 B |
| Loaded image including BSS | 314,160 B | 336,888 B |
| Arena, three voices | 403,008 B | 425,728 B |
| Arena, eight voices | 548,768 B | 571,488 B |
| Maximum stack in the 59 cases | 700 B | 700 B |

The extra 22,696 file bytes buy a fixed cost per loaded image, not per voice. Removing the per-voice decoder buffers does not free the 16 KiB scratch space that other models reuse. The image fits CE's 1 MiB aggregate preload budget on its own, and the eight-voice run fits the 1,920 KiB shared arena. Other loaded engines compete for both budgets.

For Speak Sequence's first block, measured reads fell from 364,549 to 108,109 bytes and writes from 184,769 to 68,045. Modeled instruction/data cache fills fell from 468/404 to 300/234. Second-block reads changed from 107,621 to 107,687 bytes and writes from 67,249 to 67,117. These estimates do not model actual SDRAM latency. No installation or device test was performed.

## Reproduction

- Base commit: `722820db4d4a2dbe19a639c71428f5bbf9d1ecfd`. Base packed SHA-256: `7a48b3096105c1a8d69ea1508de42db437e28319edddd4a743e6aa3843cfa629`.
- Final `build/TRASH.psyn` SHA-256: `d758317339fc6d087ca7940f9067a804a516c12ae03d34c0ecacffe9f3b5204f`.
- GNU Arm Embedded 10.3-2021.10, CE `24e7d401c815c6336936ddaae8dbd4f7a5e30388`, Tracker profiler `ff6f17174eb1fe97855d588757cdf5ad810055ae`. Use `make -B all` and `make check` with the pinned toolchain and SDK.
- Local evidence in the Tracker profiler worktree: `build/perf/trash-speech/` for attribution and `build/perf/trash-banks/` for the frozen references, rejected versions, `diagnostic.json`, `v3.log` and `v3-*.json`. The comparison used the prior benchmark's frozen inputs and capture functions, with a separate image-size allowance for the decoded tables. It did not rerun or rescore the completed modulation experiment.
