# TRASH: seventh pass, harmonic banks, strings and drums

Four changes reduced work on **12 of 72** presets. The other 60 held
steady. The largest reduction was Additive: 3.68% on Drawbar Pulse and
3.69% across the two reserved performances. Of 10,648 standard blocks,
1,049 improved, 9,599 stayed the same and none got slower. The mean
reduction across all 72 presets was **0.50%**, with each preset weighted
equally.

The three-voice render peak fell 0.53%. The maximum including callbacks
did not change at three or eight voices. These are executed instructions
in emulated ARM images, not cycles, CPU percentages or a device playback
guarantee. The reference is the [sixth pass](trash-models-round-6.md)
(`36ac5af`, DSP `88984a5`); the final DSP is `16d6a40`.

## Full performances

Each model had to save at least 1% on its selection preset and separately
on the sum of its two reserved performances. The table compares the
integrated images. The individual comparisons against the previous best
gave the same counts for each changed model.

| Model | Selection before → after | Saved | Confirmation before → after | Saved |
|---|---:|---:|---:|---:|
| Additive | 22,263,480 → 21,443,256 | 820,224 (3.68%) | 44,513,674 → 42,873,226 | 1,640,448 (3.69%) |
| Inharm String | 19,761,725 → 19,339,931 | 421,794 (2.13%) | 39,665,122 → 38,367,781 | 1,297,341 (3.27%) |
| Bass Drum | 17,585,731 → 17,018,768 | 566,963 (3.22%) | 35,245,465 → 34,165,868 | 1,079,597 (3.06%) |
| Hi-Hat | 19,867,736 → 19,394,673 | 473,063 (2.38%) | 39,779,816 → 38,833,578 | 946,238 (2.38%) |

The starting profiles matched full totals and peak blocks for all 24
selection presets and the matrix test. Forecasts refer to selection.
Transfer counts below refer to the second block of each selection preset.

- **Additive** (`c4e8327`): 3.68%, within the 2–5% forecast. All three
  banks start together and follow the same frequency ramp. The first
  stores twice the fundamental in the auxiliary buffer. The other two
  reuse it, and the organ replaces each sample with its own output.
  All phase and gain histories still advance. Reads fell by 6,996 bytes;
  writes rose by 1,452.
- **Inharm String** (`16d6a40`): 2.13%, within 1.1–3%. Two magnitude
  instructions replace two calls per curved-bridge update. Hammer On
  used this path 31,536 times. Its sampled traffic and peak did not
  change, but Palm Mute's render peak fell from 244,908 to 232,299.
- **Bass Drum** (`244aa81`): 3.22%, slightly above 1.2–3%. The analog
  diode already knows when its input is negative. Using that sign removes
  66,665 calls in Click Kick. The pitch calculation rounds self modulation,
  fuses the attack into it, then adds one. The earlier version that changed
  this order changed the audio. Reads fell by 6,244 bytes and writes by 792.
- **Hi-Hat** (`49dc336`): 2.38%, within 1.1–2.5%. The square and saw
  pair already have positive frequencies. Use them directly for the pulse
  width bounds and inline the swing VCA magnitude. The VCA alone previously
  saved only 0.73%. Reads rose by 132 bytes and writes fell by 1,716.
  Shaker's stack use fell from 720 to 680 bytes.

## Why the two fastest trials were rejected

Both Phase Distortion variants passed all 89 standard cases, including
counter-free replays. Neither passed the direct oscillator checks.

- **v045** reduced PD Brass work by 10.99%. With oscillator state kept
  local, the first mismatch appeared in block 151 in the synchronized
  scratch buffer and left output. In an extended 8,192-block diagnostic,
  the left output differed in 89 blocks and the right in 135. Testing
  only the first failing channel would have missed the second problem.
- **v047** saved 11.38%. The packed reference rounded a reciprocal before
  multiplication at wrap and added frequency to the previous pulse width
  before subtracting the current width. Restoring those two steps delayed
  the first mismatch to block 1,002, byte 132 of the scratch buffer.
  The cause of that remaining difference is unknown. This was the second
  miss, so Phase Distortion stays at its previous implementation.

## Peaks

Each entry in the last column combines a render and its callbacks in
the same block. Dust Bells now sets the three-voice render maximum,
replacing Palm Mute. The regression matrix still sets the combined maximum.

| Standard workload | Render before → after | Including callbacks before → after |
|---|---:|---:|
| Three voices, all cases | 244,908 → 243,615 (0.53%) | 250,536 → 250,536 (0.00%) |
| Three voices, presets | 244,908 → 243,615 | 245,541 → 244,248 |
| Three voices, selection matrix | 230,044 → 230,044 | 250,501 → 250,501 |
| Three voices, switch to String Machine | 232,603 → 232,603 | 235,900 → 235,900 |
| Eight voices, switch to String Machine | 631,185 → 631,185 (0.00%) | 639,977 → 639,977 (0.00%) |
| Eight voices, other switch | 573,272 → 559,733 | 581,483 → 567,948 |

Seven additional performances used eight independent voices on both
images. Of **672** blocks, **329** improved, 343 were unchanged and none
slowed down. Clavinet still had the highest combined peak across these
and the standard tests. These extra cases did not select implementations.

| Eight-note preset | Render before → after | Including callbacks before → after |
|---|---:|---:|
| Drawbar Pulse | 642,984 → 619,488 | 644,596 → 621,100 |
| Crackle Pad | 643,845 → 643,845 | 646,473 → 646,473 |
| Hammer On | 634,427 → 634,427 | 637,055 → 637,055 |
| Click Kick | 507,443 → 490,292 | 512,554 → 494,778 |
| Shaker | 574,488 → 561,014 | 578,282 → 564,767 |
| Swell Strings | 616,019 → 616,019 | 618,647 → 618,647 |
| Clavinet | 645,186 → 645,186 | 646,798 → 646,798 |

## Seven passes combined

Against the original per-model baseline (`b71b8a7`), **53 of 72** presets
improved, 19 were unchanged and the mean reduction was **4.21%**. Of
10,648 blocks, 5,653 improved and 4,995 stayed the same. None regressed.
These direct comparisons exclude earlier shared voice work. Across 49
trials, 26 changes qualified across 18 models.

| Model | Selection saved | Confirmation saved | Selection, original → final (saved) | Confirmation, original → final (saved) |
|---|---:|---:|---:|---:|
| Waveshaper | 1.22% | 1.22% | 14,825,473 → 14,644,021 (181,452) | 29,692,608 → 29,329,732 (362,876) |
| 2-Op FM | 1.35% | 1.34% | 17,932,497 → 17,689,809 (242,688) | 36,267,312 → 35,781,936 (485,376) |
| Formant | 2.09% | 2.31% | 19,180,540 → 18,780,399 (400,141) | 37,312,685 → 36,450,883 (861,802) |
| Additive | 9.17% | 9.18% | 23,609,016 → 21,443,256 (2,165,760) | 47,204,746 → 42,873,226 (4,331,520) |
| Chords | 4.20% | 7.78% | 21,463,766 → 20,562,941 (900,825) | 42,370,891 → 39,076,015 (3,294,876) |
| Speech | 14.29% | 5.47% | 10,957,968 → 9,391,830 (1,566,138) | 28,626,645 → 27,061,227 (1,565,418) |
| Swarm | 2.28% | 2.28% | 19,450,565 → 19,006,277 (444,288) | 38,932,546 → 38,044,390 (888,156) |
| Inharm String | 6.25% | 7.23% | 20,628,481 → 19,339,931 (1,288,550) | 41,359,323 → 38,367,781 (2,991,542) |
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

## Verification and remaining work

The two baseline runs produced identical instruction counts (zero spread).
Each change we kept cleared 1% in one measured run per image per set. An
independent GCC 10.3 rebuild matched both retained ELF and packed files
byte for byte. Both images reproduced all 89 archived results.

- All 33 selection, 27 holdout and 29 regression cases matched individual
  stereo lanes, mix, graph, activity and events. No regressions or higher
  peaks. Retained builds passed switch, traffic, counter-free and native
  checks, including all 28 modulation routes.
- The 56 short preset comparisons (14 per changed model, 34 blocks each)
  matched the archived audio without higher peaks. Direct tests matched
  both channels, state, scratch and random state across 8,192 blocks
  and 32 resets of the four retained models.
- Packed size fell from 274,960 to 274,640 bytes. Arena use fell from
  425,440 to 425,120 bytes for three voices and from 571,200 to 570,880
  for eight. Maximum stack fell from 856 to 852 bytes (limit 1,024).
  Creation stayed at 86,221 instructions per voice. No new file access
  or audio allocations. Only the expected 230 optional setup probes ran.
- ID 700, 82 parameters, macros, 384 presets and four default/eight maximum
  voices remain unchanged.

Packed SHA-256:

- Before: `03e3cbaa4f95806b3ec5a81a3130d98099e3c3b1eecb30e33e94c31938571577`
- After: `4f25a56fa9deac6350448a19e4c34cebfb413d9606e2d8447de7a6bda8af2289`

Six trials: four kept, two rejected. Not selected: 0. No inconclusive,
censored, dependency-deferred, errored or timed-out trials. Active time
was 56m 00s including confirmation. Elapsed time was 65m 40s including
waits. No paid workers, services or judges ($0 direct experiment cost).
Nothing pushed or installed.

One idea remains untested: `terrain-squash`. Polar Crossing made 73,728
magnitude calls in the first terrain. An earlier broad change failed a
switch test. Isolating that one site may save work on Polar Crossing,
but the gain on other performances is unknown. Another full trial would
have risked the time reserved for confirmation.

In the Tracker profiler checkout at `ff6f171`, see
`.context/compound-engineering/ce-optimize/trash-models/window-7/experiment-log.yaml`
and `build/perf/trash-models/seventh/` for `window7.json`, `cumulative7.json`,
`end7-stack.json`, `profile.json` and the direct checks. The rejected builds
and their comparison logs are under `build/perf/trash-models/` (v045 and v047).
