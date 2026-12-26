# TRASH: eighth pass, Chords, Inharm String and Additive

**All nine performances of the three changed models used fewer instructions.**
The biggest drop was on Stab Chords. At eight voices its busiest block
went from 641,105 to 620,513 instructions including callbacks. Clavinet
still set the eight-voice maximum at 646,798.

Across the standard suite, **9 of 72** presets improved, 63 stayed the same
and the equal-weight mean reduction was **0.23%**. Of 10,648 blocks, 864
improved, 9,784 were unchanged and none got slower. These are packed ARM
instruction counts in the emulator. They do not measure hardware cycles,
CPU percentage or glitch-free playback.

## What qualified

The starting image was the [seventh pass](trash-models-round-7.md)
(`3387864`, DSP `16d6a40`). The final DSP is `6cfc8da`. Each change
had to save at least 1% on its selection performance and separately on
the combined work of two reserved performances of that model. No other
model could get slower. The independent comparison of both complete
images reproduced each change's individual results against the previous
best. The selection profiles covered all 24 presets and the matrix test,
with each total, peak and peak position checked against the original replay.

| Model | Selection before → after | Saved | Confirmation before → after | Saved |
|---|---:|---:|---:|---:|
| Chords | 20,562,941 → 19,848,644 | 714,297 (3.47%) | 39,076,015 → 38,437,075 | 638,940 (1.64%) |
| Inharm String | 19,339,931 → 18,934,319 | 405,612 (2.10%) | 38,367,781 → 37,556,609 | 811,172 (2.11%) |
| Additive | 21,443,256 → 21,163,704 | 279,552 (1.30%) | 42,873,226 → 42,314,122 | 559,104 (1.30%) |

Forecasts refer to the selection performance. Read and write counts
refer to the second measured block of that performance.

- **Chords** (`1dbcfed`): 3.47% against a 3.2–3.6% forecast. A single ARM
  minimum clamps the wavetable cutoff. A known length of 12 frames lets
  the compiler clear both mixes without a loop branch per sample. The
  Stab Chords render peak fell from 239,915 to 232,193. Reads fell by
  1,056 bytes and writes by 132. Stack stayed at 768 bytes.
- **Inharm String** (`f9d4690`): 2.10%, slightly above the 1.1–2% forecast.
  Hammer On had 109,224 excitation clears and 73,728 mix clears measured
  in floats. Each previously required a compare and branch. The new code
  clears every full buffer immediately with straight stores. It retains
  variable lengths, partial noise tails and the original filter history.
  The peak fell from 238,043 to 234,200. Traffic and the 664-byte stack
  were unchanged.
- **Additive** (`6cfc8da`): 1.30%, within the 1.1–2% forecast. The organ
  already reads the cached fundamental. Instead of repeating 36,864 phase
  updates on Drawbar Pulse, it copies the first bank's exact phase and
  frequency at the end of each ramp. The high bank still computes every
  intermediate phase. All three retain independent amplitude histories.
  The peak fell from 232,308 to 229,305. Reads fell by 2,772 bytes and
  writes by 1,716. Stack stayed at 852 bytes.

## What failed

Two changes matched the ordinary audio checks but fell short on independent
workloads. The first Wave Terrain magnitude alone (v050) saved **1.13%**
on Polar Crossing but only **0.28%** on confirmation. The Chords minimum
alone (v054) saved **2.74%** and **0.86%**. Neither qualified on its own.

Three other changes failed exactness:

- **v051, FM pairs:** The three banks used 1.59%, 0.75% and 2.48% fewer
  instructions respectively. Ring Receiver, Wood Samba and the three-voice
  switch changed audio. The paired loop changed how the compiler calculated
  single-operator amplitude increments. The reference divided the difference
  by the length. The candidate multiplied it by a rounded reciprocal.
- **v053, FM groups of four:** Restoring direct division for single operators
  gave matching output on the three selection presets and reductions of
  3.77%, 2.22% and 4.53%. The eight-voice switch still changed lane, mix
  and graph hashes. The remaining cause is unknown. Neither FM change
  was kept.
- **v056, inline terrain lookups:** Eliminating 147,456 calls saved 6.92%
  on Polar Crossing, but the three-voice switch changed lane, mix and graph
  hashes. Keeping the two terrain returns rounded was insufficient.

The separate FM diagnostic compared 3,072 real operator calls between
the reference and v051. It checked feedback and aliased buffers, not
just the audio sum. The two rounding rules predicted their respective
end amplitudes in all 2,304 single-operator calls. Of the 576 that used
24 samples, 20 had different end amplitudes. All 768 multi-operator
calls matched. This identifies one cause of drift, not an explanation
for every failure.

## Peaks and eight-voice checks

Both maxima include only the work in a single block. The last column
adds callbacks to that block's render cost before finding the maximum.
Neither overall maximum fell. Dust Bells sets the three-voice preset
peak. The regression matrix sets the combined three-voice peak.

| Standard workload | Render before → after | Including callbacks before → after |
|---|---:|---:|
| Three voices, all cases | 243,615 → 243,615 (0.00%) | 250,536 → 250,536 (0.00%) |
| Three voices, presets | 243,615 → 243,615 | 244,248 → 244,248 |
| Three voices, selection matrix | 230,044 → 230,044 | 250,501 → 250,501 |
| Three voices, switch to String Machine | 232,603 → 232,603 | 235,900 → 235,900 |
| Eight voices, switch to String Machine | 631,185 → 631,185 | 639,977 → 639,977 |
| Eight voices, other switch | 559,733 → 559,733 | 567,948 → 567,948 |

Six additional performances used eight independent voices on each image.
Of 576 blocks, 288 improved, 288 were unchanged and none got slower.
These were checks after integration, not selection workloads.

| Eight-note preset | Render before → after | Including callbacks before → after |
|---|---:|---:|
| Stab Chords | 641,081 → 620,489 | 641,105 → 620,513 |
| Hammer On | 634,427 → 624,023 | 637,055 → 626,651 |
| Drawbar Pulse | 619,488 → 611,480 | 621,100 → 613,092 |
| Crackle Pad | 643,845 → 643,845 | 646,473 → 646,473 |
| Swell Strings | 616,019 → 616,019 | 618,647 → 618,647 |
| Clavinet | 645,186 → 645,186 | 646,798 → 646,798 |

## Eight passes combined

Against the original per-model baseline (`b71b8a7`), **53 of 72** presets
improved and 19 stayed the same. The equal-weight mean reduction was
**4.43%**. Of 10,648 blocks, 5,653 improved, 4,995 were unchanged and
none regressed. These are direct comparisons, not sums of percentages.
They exclude earlier shared voice work. Across 57 trials, 29 changes
qualified across 18 models.

| Model | Selection saved | Confirmation saved | Selection, original → final (saved) | Confirmation, original → final (saved) |
|---|---:|---:|---:|---:|
| Waveshaper | 1.22% | 1.22% | 14,825,473 → 14,644,021 (181,452) | 29,692,608 → 29,329,732 (362,876) |
| 2-Op FM | 1.35% | 1.34% | 17,932,497 → 17,689,809 (242,688) | 36,267,312 → 35,781,936 (485,376) |
| Formant | 2.09% | 2.31% | 19,180,540 → 18,780,399 (400,141) | 37,312,685 → 36,450,883 (861,802) |
| Additive | 10.36% | 10.36% | 23,609,016 → 21,163,704 (2,445,312) | 47,204,746 → 42,314,122 (4,890,624) |
| Chords | 7.52% | 9.28% | 21,463,766 → 19,848,644 (1,615,122) | 42,370,891 → 38,437,075 (3,933,816) |
| Speech | 14.29% | 5.47% | 10,957,968 → 9,391,830 (1,566,138) | 28,626,645 → 27,061,227 (1,565,418) |
| Swarm | 2.28% | 2.28% | 19,450,565 → 19,006,277 (444,288) | 38,932,546 → 38,044,390 (888,156) |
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
| String Machine | 14.21% | 14.18% | 23,994,053 → 20,584,656 (3,409,397) | 48,127,485 → 41,301,203 (6,826,282) |

## Verification and limits

Two identical baseline runs had zero spread. One measured run per image
per set cleared the spread and the 1% threshold for each retained model.
An independent GCC 10.3 rebuild reproduced the retained ELF and packed
file byte for byte. Both images reproduced all 89 archived results.

- All 33 selection, 27 holdout and 29 regression cases matched individual
  stereo lanes, mix, graph, activity and events. No case regressed or
  increased its peak. Retained builds passed switch, traffic, counter-free
  and native tests, including all 28 modulation routes.
- All 42 short preset comparisons (14 per changed model, 34 blocks each)
  matched archived audio without higher peaks. Direct calls matched both
  outputs, raw state, scratch and random state across 6,144 blocks and
  24 resets of the three retained models.
- The packed image grew from 274,640 to 274,768 bytes. Arena use rose from
  425,120 to 425,248 bytes at three voices and from 570,880 to 571,008
  at eight. Maximum stack remained 852 bytes (limit 1,024). Creation
  remained 86,221 instructions per voice. No new file access or audio
  allocations. Only the 230 expected optional-file setup probes ran.
- ID 700, 82 parameters, macros, 384 presets and four default/eight maximum
  voices remain unchanged.

Packed SHA-256:

- Before: `4f25a56fa9deac6350448a19e4c34cebfb413d9606e2d8447de7a6bda8af2289`
- After: `65e79b2a25c8772d2acc38305ef66b2fe416f8ebc722ba9b426473425ddd24dc`

Eight trials: three kept, three rejected for changed behavior, two
inconclusive below threshold. Not selected: 0. No censored, dependency-
deferred, errored or timed-out trials. Active time was 51m 54s including
confirmation. Elapsed time was 60m 26s including waits. No paid workers,
services or judges ($0 direct experiment cost). Nothing pushed or installed.

One remaining idea, `swarm-saw`, targets the extra comparison in 293,233
non-wrapping Swarm iterations. Its estimated 1–1.6% selection gain is
untested. Another trial would have put the confirmation reserve at risk.
The two-miss rule closed Wave Terrain and the three six-operator FM banks.

In the Tracker profiler checkout at `ff6f171`, see
`.context/compound-engineering/ce-optimize/trash-models/window-8/experiment-log.yaml`
and `build/perf/trash-models/eighth/` for `window8.json`, `cumulative8.json`,
`end8-stack.json`, `profile.json`, `fm-check.json` and the direct checks.
