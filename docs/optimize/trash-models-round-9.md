# TRASH: ninth pass, Swarm, String Machine and Chiptune

The eight-voice switch to String Machine cost **14,776 fewer instructions**
at its busiest block, including callbacks. Clavinet still set the highest
eight-voice cost across all tests at 646,798. The highest three-voice cost
also stayed the same.

All nine performances of the three changed models improved. That made
**9 of 72** presets faster. The other 63 were unchanged. The mean
reduction was **0.35%**, weighting each preset equally. Of 10,648 standard
blocks, 1,133 improved, 9,515 were unchanged and none got slower.

These are executed instructions from packed ARM images in the emulator.
They do not measure hardware cycles, CPU percentage or glitch-free playback.

## Results against the eighth pass

The [starting image](trash-models-round-8.md) was v057 (DSP `6cfc8da`,
documentation `acc2a0e`). The independent comparison used the complete
v062 build (`165d8e2`). Selection used one performance per model.
Confirmation used the combined work of two reserved performances per
model. Each change had to reduce both totals by at least 1% against
the previous best for that model. A gain on one model could not offset
a loss on another.

| Model | Selection before → after | Saved | Confirmation before → after | Saved |
|---|---:|---:|---:|---:|
| Swarm | 19,006,277 → 18,361,249 | 645,028 (3.39%) | 38,044,390 → 36,755,116 | 1,289,274 (3.39%) |
| String Machine | 20,584,656 → 20,034,597 | 550,059 (2.67%) | 41,301,203 → 40,198,964 | 1,102,239 (2.67%) |
| Chiptune | 9,530,773 → 9,318,805 | 211,968 (2.22%) | 19,031,893 → 18,607,957 | 423,936 (2.23%) |

## Decisions

The starting Swarm performance matched the previous profile block for
block. After the first change, a fresh instruction profile of v058 covered
all 24 selection presets and the matrix. Each total, peak and peak block
matched the original replay. The forecasts below refer to selection.
Traffic changes are bytes per measured warm block, not whole performances.

**Swarm.** Saw Rip's render peak fell from 207,423 to 204,024 and then
200,420. Both changes qualified independently. The final 3.39% in the
table comes from replaying v057 and v062, not adding the two percentages.

| Change | Forecast | Selection | Confirmation | Warm read / write reduction |
|---|---:|---:|---:|---:|
| Saw countdown, v058 `7df59b3` | 1–1.6% | 19,006,277 → 18,689,861 (1.66%) | 38,044,390 → 37,411,558 (1.66%) | 1,056 / 132 |
| Sine block, v059 `ae10601` | 1.1–1.9% | 18,689,861 → 18,361,249 (1.76%) | 37,411,558 → 36,755,116 (1.75%) | 600 / 132 |

The saw loop counts down to zero, removing a comparison against −1.
The additive sine path runs three groups of four ordered samples for
12-frame blocks. It keeps the generic loop for other lengths and modes.
All eight oscillators retain their own recurrence and gain ramps.

**String Machine.** Three saw centers change only at segment crossings.
The original loop subtracted each segment base and then a fixed offset.
For a nonzero base, the phase is between that base and twice the base,
so the first subtraction is exact. The centers are integers or half-integers.
Caching the centers avoids three repeated subtractions per sample.

- **Rejected v060** (forecast 1.2–2%): Swell Strings saved 2.67%, but
  introducing intermediate saw values in the shared oscillator changed
  the generated Chords loop. Ten Stab Chords blocks cost 4,490 more
  instructions in total. Its render peak rose from 232,193 to 232,575.
- **Kept v061** (`f908675`, forecast 1.2–2.7%): folding the offsets into
  the cached path preserved the original Chords expression. Every block
  cost matched on all three Chords performances. Swell Strings kept the
  2.67% gain. Its render peak fell from 227,658 to 221,727. Measured
  traffic and the 760-byte stack were unchanged.

**Chiptune.** v062 (`165d8e2`, forecast 1.4–2.2%) carries the two
envelope values locally through the block. Each sample still updates
both. The enabled path now loads and stores each state once per block.
Chip Bass saved 2.22%, with a render peak of 105,106 → 102,829. Warm
reads fell by 6,072 bytes and writes by 2,904. Stack stayed at 664 bytes.

## Peak costs

Render and combined peaks can occur on different blocks. Each combined
peak is the maximum of render plus callbacks **on the same block**.
Dust Bells still sets the three-voice render peak. The regression matrix
sets the three-voice combined peak.

| Standard test | Render before → after | Including callbacks before → after |
|---|---:|---:|
| Three voices, all cases | 243,615 → 243,615 (0.00%) | 250,536 → 250,536 (0.00%) |
| Three voices, presets | 243,615 → 243,615 | 244,248 → 244,248 |
| Three voices, selection matrix | 230,044 → 230,044 | 250,501 → 250,501 |
| Three voices, switch to String Machine | 232,603 → 226,687 (2.54%) | 235,900 → 229,984 (2.51%) |
| Eight voices, switch to String Machine | 631,185 → 616,409 (2.34%) | 639,977 → 625,201 (2.31%) |
| Eight voices, other switch | 559,733 → 559,733 | 567,948 → 567,948 |

Seven additional performances used eight independent notes on each
image after integration. Of 672 blocks, 288 improved and 384 stayed
the same. None regressed.

| Eight-note preset | Render before → after | Including callbacks before → after |
|---|---:|---:|
| Saw Rip | 554,693 → 535,989 | 558,479 → 539,696 |
| Swell Strings | 616,019 → 601,018 | 618,647 → 603,646 |
| Chip Bass | 282,973 → 276,901 | 284,487 → 278,415 |
| Drawbar Pulse | 611,480 → 611,480 | 613,092 → 613,092 |
| Hammer On | 624,023 → 624,023 | 626,651 → 626,651 |
| Crackle Pad | 643,845 → 643,845 | 646,473 → 646,473 |
| Clavinet | 645,186 → 645,186 | 646,798 → 646,798 |

## Nine passes combined

Against the original per-model baseline (`b71b8a7`), **56 of 72** presets
improved and 16 stayed the same. The equal-weight mean reduction was
**4.75%**. Of 10,648 blocks, 6,178 improved, 4,470 stayed the same and
none regressed. These comparisons use the archived starting measurements
and the final replay. They exclude earlier shared voice work. Across 62
trials, 33 changes qualified across 19 models.

| Model | Selection saved | Confirmation saved | Selection original → final (saved) | Confirmation original → final (saved) |
|---|---:|---:|---:|---:|
| Waveshaper | 1.22% | 1.22% | 14,825,473 → 14,644,021 (181,452) | 29,692,608 → 29,329,732 (362,876) |
| 2-Op FM | 1.35% | 1.34% | 17,932,497 → 17,689,809 (242,688) | 36,267,312 → 35,781,936 (485,376) |
| Formant | 2.09% | 2.31% | 19,180,540 → 18,780,399 (400,141) | 37,312,685 → 36,450,883 (861,802) |
| Additive | 10.36% | 10.36% | 23,609,016 → 21,163,704 (2,445,312) | 47,204,746 → 42,314,122 (4,890,624) |
| Chords | 7.52% | 9.28% | 21,463,766 → 19,848,644 (1,615,122) | 42,370,891 → 38,437,075 (3,933,816) |
| Speech | 14.29% | 5.47% | 10,957,968 → 9,391,830 (1,566,138) | 28,626,645 → 27,061,227 (1,565,418) |
| Swarm | 5.60% | 5.59% | 19,450,565 → 18,361,249 (1,089,316) | 38,932,546 → 36,755,116 (2,177,430) |
| Inharm String | 8.21% | 9.19% | 20,628,481 → 18,934,319 (1,694,162) | 41,359,323 → 37,556,609 (3,802,714) |
| Bass Drum | 7.60% | 7.43% | 18,417,945 → 17,018,768 (1,399,177) | 36,909,722 → 34,165,868 (2,743,854) |
| Snare Drum | 1.35% | 1.36% | 19,094,942 → 18,836,894 (258,048) | 38,037,722 → 37,521,626 (516,096) |
| Hi-Hat | 2.38% | 2.38% | 19,867,736 → 19,394,673 (473,063) | 39,779,816 → 38,833,578 (946,238) |
| VA + Filter | 1.79% | 1.78% | 16,335,702 → 16,043,862 (291,840) | 32,743,349 → 32,159,669 (583,680) |
| Phase Distortion | 1.69% | 1.69% | 21,652,533 → 21,286,773 (365,760) | 43,161,779 → 42,430,269 (731,510) |
| 6-Op FM 1 | 10.59% | 9.66% | 21,829,283 → 19,517,393 (2,311,890) | 42,915,573 → 38,771,922 (4,143,651) |
| 6-Op FM 2 | 9.41% | 11.04% | 21,401,111 → 19,388,222 (2,012,889) | 44,008,644 → 39,149,664 (4,858,980) |
| 6-Op FM 3 | 9.97% | 10.06% | 21,376,530 → 19,245,768 (2,130,762) | 142,344,632 → 128,020,013 (14,324,619) |
| Wave Terrain | 2.22% | 2.13% | 19,942,569 → 19,500,201 (442,368) | 41,474,376 → 40,589,640 (884,736) |
| String Machine | 16.50% | 16.47% | 23,994,053 → 20,034,597 (3,959,456) | 48,127,485 → 40,198,964 (7,928,521) |
| Chiptune | 2.22% | 2.23% | 9,530,773 → 9,318,805 (211,968) | 19,031,893 → 18,607,957 (423,936) |

## Verification and stopping point

Two identical baseline runs had zero instruction spread. One measured
run per image per set cleared both the spread and the 1% threshold for
each retained model. The independent GCC 10.3 rebuild matched the retained
ELF and packed file byte for byte. Both images reproduced all 89 archived
cases: 33 selection, 27 holdout and 29 regression.

- No regressions. Individual stereo lanes, mix, graph, activity, events
  and callback work matched. No render or combined peak increased.
  Retained builds passed memory-instrumented, counter-free, switch and
  native checks, including all 28 modulation routes.
- All 42 short preset comparisons (14 per changed model, 34 blocks each)
  matched archived audio with no higher peaks. Direct comparisons of
  the three engines matched both outputs, state and scratch over 6,144
  blocks. They included 19 String Machine resets with dirty memory and
  eight resets each of Swarm and Chiptune. Chiptune covered disabled,
  negative and nonnegative envelope shapes and 934 state updates.
- Packed size: 274,768 → 274,876 bytes. Arena: 425,248 → 425,376 at three
  voices and 571,008 → 571,136 at eight. Maximum stack stayed at 852
  bytes (limit 1,024). Creation stayed at 86,221 instructions per voice.
  No audio allocations or new file access. Only the expected 230 optional
  file probes ran during setup.
- ID 700, 82 parameters, macros, 384 presets and four default/eight maximum
  voices are unchanged.

Packed SHA-256:

- Before: `65e79b2a25c8772d2acc38305ef66b2fe416f8ebc722ba9b426473425ddd24dc`
- After: `394a20c8bb5f9caa87a31e1358a13de4b2b3b10209ebcc4e211b1b07b1d337cf`

Five trials: four kept, one rejected for a peak regression.
Not selected: 0. No inconclusive, censored, dependency-deferred, errored
or timed-out trials. A profiler preflight stopped before measurement
because the disassembly header named a different path. Repeating it with
the original relative filename verified the complete disassembly.
Active budget charged: 49m 48s including confirmation. Elapsed: 65m 33s.
No paid workers, services or judges ($0 direct experiment cost).
Nothing pushed or installed.

The next idea, `string-mix`, would group the filtered excitation mix in
Inharm String without changing the filter or summation order. The projected
1.1–1.8% saving is untested. A full trial would have risked the time
reserved for independent confirmation.

In the Tracker profiler checkout at `ff6f171`, see
`.context/compound-engineering/ce-optimize/trash-models/window-9/experiment-log.yaml`
and `build/perf/trash-models/ninth/` for the profile, direct checks,
`window9.json`, `cumulative9.json` and `end9-stack.json`.
