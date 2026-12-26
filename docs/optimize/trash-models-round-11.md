# TRASH: eleventh pass, five models

**Snare Drum saved 3.54% on March Roll and 3.59% on the two reserved
performances.** Switching eight voices to String Machine saved 9,680
instructions on the busiest block, including callbacks. Clavinet still
set the highest eight-voice cost at 646,798 instructions.

**15 of 72** presets improved and 57 stayed the same. The mean reduction
was **0.42%**, weighting each preset equally. Of 10,648 blocks, 1,472 improved,
9,176 stayed the same and none got slower.

These are instructions executed by the packed ARM images in the emulator.
They do not measure hardware cycles, CPU percentage or glitch-free playback.

## Results against the tenth pass

The independent replay compared the [tenth build](trash-models-round-10.md)
(v069, DSP `ac094c5`, documentation `d47f646`) with v077 (`bf1bd07`).
Each model had to save at least 1% on its selection performance and
separately on the total of its two reserved performances. Chords and
String Machine share code, but each had to pass on its own.

| Model | Selection before → after | Saved | Confirmation before → after | Saved |
|---|---:|---:|---:|---:|
| Formant | 18,780,399 → 18,473,199 | 307,200 (1.64%) | 36,450,883 → 35,836,483 | 614,400 (1.69%) |
| Chords | 19,848,644 → 19,584,284 | 264,360 (1.33%) | 38,437,075 → 37,897,843 | 539,232 (1.40%) |
| Swarm | 18,361,249 → 18,021,403 | 339,846 (1.85%) | 36,755,116 → 36,074,624 | 680,492 (1.85%) |
| Snare Drum | 18,836,894 → 18,170,196 | 666,698 (3.54%) | 37,521,626 → 36,173,420 | 1,348,206 (3.59%) |
| String Machine | 20,034,597 → 19,696,677 | 337,920 (1.69%) | 40,198,964 → 39,523,124 | 675,840 (1.68%) |

## What changed

The v069 profile reproduced the totals, peaks and peak positions for the
24 selection presets and the matrix. Each measured gain below compares
one trial with the previous retained build. All five gains also matched
the integrated replay. Traffic is bytes per sampled warm block. Stack is
bytes for the selection preset and did not change for these trials.

| Trial and reference | Selection forecast | Measured | Render peak | Read / write change | Stack |
|---|---:|---:|---:|---:|---:|
| v074 vs v069, Water Mouth | 1.2–1.6% | 1.64% | 209,961 → 206,661 | −8,712 / −2,904 | 652 |
| v075 vs v074, March Roll | 2–3.8% | 3.54% | 204,914 → 197,559 | −9,108 / −924 | 672 |
| v076 vs v075, Stab Chords | 1–1.4% | 1.33% | 232,193 → 228,992 | −396 / 0 | 768 |
| v076 vs v075, Swell Strings | 1.1–1.6% | 1.69% | 221,727 → 218,097 | −1,452 / 0 | 760 |
| v077 vs v076, Saw Rip | 1.2–2.5% | 1.85% | 200,420 → 196,794 | +204 / −132 | 604 |

**Formant, v074 (`9511450`), slightly exceeded the forecast.** The two
high-pass filters share tuning but carry independent histories through
the block. The Grainlet and Z loops count down to zero. The separate
model-switch test fell from 192,600 to 189,300 including callbacks.

**Snare Drum, v075 (`99f8c1b`), met the forecast.** Both triangle
magnitudes now compile to inline instructions. The local noise filter
rounds its gain product before applying the error. That alone was not
enough in v073. The final build rounds the enveloped noise before
multiplying by the level, then combines it with the drum. The switch
test fell from 202,576 to 195,121 including callbacks.

**Chords and String Machine, v076 (`b45fbc7`).** Chords met the forecast
and String Machine exceeded it. Both count down the shared oscillator
loop. Chords also counts down the wavetable loop and mixes full blocks
in groups of four. String Machine clears both full buffers at the fixed
block length. Other lengths retain the general paths. The switch tests
fell from 200,991 to 198,186 and 224,561 to 220,931, respectively.

**Swarm, v077 (`bf1bd07`), met the forecast.** Only 1,679 of 294,912 saw
samples wrapped in the profile. The grouped loop now favors the common
path. Full buffers use fixed-length clears. The switch test fell from
199,697 to 195,984 including callbacks. The packed image grew 660 bytes
in this trial, and reads increased slightly as shown above.

## What failed

- **v070, Bass Drum, rejected** (forecast 1.2–2.5%). Restoring the fused
  diode input saved 2.60% on Click Kick. The graph matched, but the
  stereo mix and individual voices still differed. This was the second
  consecutive miss for Bass Drum. The previous implementation stays.
- **v071, Swarm, inconclusive** (forecast 1.3–2.4%). Grouping four saw
  updates added jumps on the common path. It saved just 25,974
  instructions (0.14%) and added 596 bytes to the image.
- **v072, Formant, inconclusive** (forecast 1.1–1.6%). Local filter states
  alone saved 187,392 of 18,780,399 instructions (0.99781%). That was
  412 instructions short of 1%. Rounding to two decimals would display
  1.00%, but the unrounded result did not qualify.
- **v073, Snare Drum, rejected** (forecast 2–4%). The first inline version
  saved 4.32% and reduced the March Roll peak from 204,914 to 195,975,
  but changed individual voices and the stereo mix. The packed code
  multiplied envelope and level together before applying the noise.

## Peak costs

Each combined peak includes only callbacks from the same block as the
render work. Dust Bells sets the three-voice render maximum. The regression
matrix sets the three-voice combined maximum. Both stayed unchanged.

| Standard test | Render before → after | Including callbacks before → after |
|---|---:|---:|
| Three voices, all cases | 243,615 → 243,615 (0.00%) | 250,536 → 250,536 (0.00%) |
| Three voices, presets | 243,615 → 243,615 (0.00%) | 244,248 → 244,248 (0.00%) |
| Three voices, selection matrix | 230,044 → 230,044 (0.00%) | 250,501 → 250,501 (0.00%) |
| Three voices, switch to String Machine | 226,687 → 223,057 (1.60%) | 229,984 → 226,354 (1.58%) |
| Eight voices, switch to String Machine | 616,409 → 606,729 (1.57%) | 625,201 → 615,521 (1.55%) |
| Eight voices, other switch | 559,733 → 559,733 (0.00%) | 567,948 → 567,948 (0.00%) |

Nine additional eight-note performances used independent voices. Of
864 blocks, 480 improved and 384 stayed the same. None regressed.

| Eight-note preset | Render before → after | Including callbacks before → after |
|---|---:|---:|
| Water Mouth | 564,338 → 555,538 (1.56%) | 564,362 → 555,562 (1.56%) |
| Drawbar Pulse | 611,480 → 611,480 (0.00%) | 613,092 → 613,092 (0.00%) |
| Stab Chords | 620,489 → 611,953 (1.38%) | 620,513 → 611,977 (1.38%) |
| Saw Rip | 535,989 → 526,072 (1.85%) | 539,696 → 529,605 (1.87%) |
| Crackle Pad | 643,845 → 643,845 (0.00%) | 646,473 → 646,473 (0.00%) |
| Hammer On | 614,519 → 614,519 (0.00%) | 617,147 → 617,147 (0.00%) |
| March Roll | 546,185 → 526,560 (3.59%) | 546,209 → 526,584 (3.59%) |
| Swell Strings | 601,018 → 591,338 (1.61%) | 603,646 → 593,966 (1.60%) |
| Clavinet | 645,186 → 645,186 (0.00%) | 646,798 → 646,798 (0.00%) |

## Eleven passes combined

Against the original per-model baseline (`b71b8a7`), 41 changes qualified
across 20 models in 77 trials. This comparison excludes earlier shared
voice work and does not add percentages from separate passes.

**59 of 72** presets improved and 13 stayed the same. The mean reduction
was **5.54%**, weighting each preset equally. Of 10,648 blocks, 6,466 improved,
4,182 stayed the same and none got slower.

| Model | Selection saved | Confirmation saved | Selection original → final (saved) | Confirmation original → final (saved) |
|---|---:|---:|---:|---:|
| Waveshaper | 1.22% | 1.22% | 14,825,473 → 14,644,021 (181,452) | 29,692,608 → 29,329,732 (362,876) |
| 2-Op FM | 1.35% | 1.34% | 17,932,497 → 17,689,809 (242,688) | 36,267,312 → 35,781,936 (485,376) |
| Formant | 3.69% | 3.96% | 19,180,540 → 18,473,199 (707,341) | 37,312,685 → 35,836,483 (1,476,202) |
| Additive | 10.36% | 10.36% | 23,609,016 → 21,163,704 (2,445,312) | 47,204,746 → 42,314,122 (4,890,624) |
| Wavetable | 4.52% | 4.51% | 18,879,381 → 18,025,365 (854,016) | 37,891,293 → 36,183,261 (1,708,032) |
| Chords | 8.76% | 10.56% | 21,463,766 → 19,584,284 (1,879,482) | 42,370,891 → 37,897,843 (4,473,048) |
| Speech | 14.29% | 5.47% | 10,957,968 → 9,391,830 (1,566,138) | 28,626,645 → 27,061,227 (1,565,418) |
| Swarm | 7.35% | 7.34% | 19,450,565 → 18,021,403 (1,429,162) | 38,932,546 → 36,074,624 (2,857,922) |
| Inharm String | 9.82% | 10.80% | 20,628,481 → 18,602,543 (2,025,938) | 41,359,323 → 36,893,057 (4,466,266) |
| Bass Drum | 7.60% | 7.43% | 18,417,945 → 17,018,768 (1,399,177) | 36,909,722 → 34,165,868 (2,743,854) |
| Snare Drum | 4.84% | 4.90% | 19,094,942 → 18,170,196 (924,746) | 38,037,722 → 36,173,420 (1,864,302) |
| Hi-Hat | 2.38% | 2.38% | 19,867,736 → 19,394,673 (473,063) | 39,779,816 → 38,833,578 (946,238) |
| VA + Filter | 3.29% | 3.28% | 16,335,702 → 15,798,741 (536,961) | 32,743,349 → 31,669,149 (1,074,200) |
| Phase Distortion | 1.69% | 1.69% | 21,652,533 → 21,286,773 (365,760) | 43,161,779 → 42,430,269 (731,510) |
| 6-Op FM 1 | 10.59% | 9.66% | 21,829,283 → 19,517,393 (2,311,890) | 42,915,573 → 38,771,922 (4,143,651) |
| 6-Op FM 2 | 9.41% | 11.04% | 21,401,111 → 19,388,222 (2,012,889) | 44,008,644 → 39,149,664 (4,858,980) |
| 6-Op FM 3 | 9.97% | 10.06% | 21,376,530 → 19,245,768 (2,130,762) | 142,344,632 → 128,020,013 (14,324,619) |
| Wave Terrain | 2.22% | 2.13% | 19,942,569 → 19,500,201 (442,368) | 41,474,376 → 40,589,640 (884,736) |
| String Machine | 17.91% | 17.88% | 23,994,053 → 19,696,677 (4,297,376) | 48,127,485 → 39,523,124 (8,604,361) |
| Chiptune | 3.96% | 3.98% | 9,530,773 → 9,153,227 (377,546) | 19,031,893 → 18,273,915 (757,978) |

## Verification

Two identical baseline runs had zero instruction spread. One measured run
per image per set cleared that spread and the 1% threshold for each kept
model. A fresh GCC 10.3 build matched the retained ELF and packed file
byte for byte. Both images reproduced all 89 archived cases: 33 selection,
27 holdout and 29 regression.

- Individual stereo lanes, mix, graph, activity, events and callback work
  matched. No render or combined peak increased. Retained builds passed
  counter-free, memory-instrumented, switch and native checks, including
  all 28 modulation routes.
- All 70 short preset checks (14 per changed model, 34 blocks each)
  matched archived audio with no higher peaks. Direct engine checks
  matched over 10,240 blocks, with eight resets each for Formant, Chords,
  Swarm and Snare Drum and 19 dirty clears for String Machine.
- Packed size: 275,036 → 276,064 bytes. Arena: 425,536 → 426,560 at three
  voices and 571,296 → 572,320 at eight. Maximum stack stayed at 852 bytes
  (limit 1,024). Creation stayed at 86,221 instructions per voice. No
  audio allocations or new file access. Only the expected 230 optional
  file probes ran during setup.
- ID 700, 82 parameters, macros, 384 presets and four default/eight maximum
  voices are unchanged.

Packed SHA-256:

- Before: `33316274e819fd34ed7174585e00265a75997bd6655cc15d9a757e14e233c4b6`
- After: `422bd6c3a79bf293159a961d5e52db01550a020c9ecaea36de95a315266c1376`

## Stopping point

Eight trials: four kept, two rejected and two inconclusive. Not selected: 0.
No censored, dependency-deferred, errored or timed-out trials. Active budget charged:
56m 01s including confirmation. This conservatively includes the idle
interval between v077's slot release and recording its result. Elapsed
through replay: 72m 09s. No paid workers, services or judges ($0 direct
experiment cost). Nothing pushed or installed.

One approved idea remains untested. `add-clock` would carry both advancing
Additive phases locally and count down the three banks. The selection
forecast is 1–1.3% if the compiler removes the extra transfers and tests
without introducing spills. Another full trial would have risked the
independent confirmation budget. This is not a global plateau.

In the Tracker profiler checkout at `ff6f171`, see
`.context/compound-engineering/ce-optimize/trash-models/window-11/experiment-log.yaml`
and `build/perf/trash-models/eleventh/` for the profile, direct checks,
`window11.json`, `cumulative11.json` and `end11-stack.json`.
