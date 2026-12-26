# TRASH: tenth pass, Wavetable, Inharm String, VA + Filter and Chiptune

**Wavetable saved 4.52% on Pixel Crush and 4.51% on the two reserved
performances.** At eight voices, the busiest Pixel Crush block cost
24,464 fewer instructions. Clavinet still set the highest eight-voice
cost in the test set: 646,798 instructions including callbacks.

All 12 performances of the four changed models improved. Across the
standard suite, **12 of 72** presets improved and 60 stayed the same.
The mean reduction was **0.40%**, weighting each preset equally.
Of 10,648 blocks, 1,407 improved, 9,241 were unchanged and none got slower.

These are executed instructions from packed ARM images in the emulator.
They do not measure hardware cycles, CPU percentage or glitch-free playback.

## Results against the ninth pass

The independent replay compared the [ninth build](trash-models-round-9.md)
(v062, DSP `165d8e2`, documentation `ccf13e9`) with the complete v069
build (`ac094c5`). Selection used one performance per model. Confirmation
used the combined work of two reserved performances per model. Each change
had to save at least 1% on both totals against that model's previous best.
No model could offset a loss on another.

| Model | Selection before → after | Saved | Confirmation before → after | Saved |
|---|---:|---:|---:|---:|
| Wavetable | 18,879,381 → 18,025,365 | 854,016 (4.52%) | 37,891,293 → 36,183,261 | 1,708,032 (4.51%) |
| Inharm String | 18,934,319 → 18,602,543 | 331,776 (1.75%) | 37,556,609 → 36,893,057 | 663,552 (1.77%) |
| VA + Filter | 16,043,862 → 15,798,741 | 245,121 (1.53%) | 32,159,669 → 31,669,149 | 490,520 (1.53%) |
| Chiptune | 9,318,805 → 9,153,227 | 165,578 (1.78%) | 18,607,957 → 18,273,915 | 334,042 (1.80%) |

## What changed

The Hammer On selection costs matched the earlier v058 profile. After
v063, a new profile of all 24 selection presets and the matrix reproduced
each total, peak and peak block. The four individual comparisons below
also matched the integrated totals above. Traffic changes are bytes per
sampled warm block. Stack figures are bytes for the selection preset.

| Trial and reference | Selection forecast | Measured | Render peak | Read / write change | Stack |
|---|---:|---:|---:|---:|---:|
| v063 vs v062, Hammer On | 1.1–1.8% | 1.75% | 234,200 → 230,636 | 0 / 0 | 664 → 664 |
| v065 vs v063, Acid Bass | 1.1–2% | 1.53% | 175,044 → 172,345 | −128 / +4 | 620 → 628 |
| v068 vs v065, Chip Bass | 1.3–1.9% | 1.78% | 102,829 → 100,929 | −1,483 / −1,452 | 664 → 664 |
| v069 vs v068, Pixel Crush | 1.1–2.3% | 4.52% | 208,347 → 199,173 | −1,848 / −3,300 | 632 → 624 |

**Wavetable, v069 (`ac094c5`), exceeded the forecast.** Instead of adding
the layer index to eight corner addresses per sample, the engine finds
two plane bases at the current x/y position. Each uses offsets 0, 1, 8
and 9. Layer reflection, Hermite interpolation, gain and mix order stay
the same. The separate model-switch test fell from 209,889 to 200,715
instructions including callbacks.

**Inharm String, v063 (`1a9f5c0`), met the forecast.** Three ordered
groups of four additions mix a full filtered excitation block. Other
lengths keep the original loop. This removed three loop instructions
per addition without changing the filter or the order of the strings.
The separate switch test fell from 255,048 to 251,484 including callbacks.

**VA + Filter, v065 (`d6db019`), met the forecast.** Only the sub
oscillator starts and stays at half width. Its slopes are constant, but
the rising edge still needs the rounded sum of frequency and previous
width before subtracting the current width. The main oscillator retains
variable width. The separate switch test fell from 172,838 to 170,118
including callbacks.

**Chiptune, v068 (`eb0312e`), met the forecast.** The triangle carries
phase locally. Both oscillators count down to zero. Removing the square
oscillator's extra test saved 396 instructions on the opening block
compared with v066, without moving its sync state. The chip control peak
fell from 100,457 to 100,076 compared with v065. The separate switch
test stayed at 141,839 including callbacks.

## What failed

- **v064, inconclusive** (forecast 1.2–2.2%): marking the string scratch
  buffer as non-aliasing left both the packed file and disassembly
  byte-identical to v063. Hammer On stayed at 18,602,543 (0.00%).
- **v066, rejected** (forecast 1–1.6%): the triangle change alone saved
  1.38% on Chip Bass but added nine instructions to its first block.
  The chip control peak rose from 100,457 to 100,472.
- **v067, rejected** (forecast 1.3–2.3%): carrying five analog kick
  histories locally saved 2.56% and reduced the Click Kick peak from
  183,661 to 178,973. The individual lanes, stereo mix and graph changed.
  The final build retains the previous Bass Drum implementation.

## Peak costs

Each combined peak uses render and callbacks from the **same block**.
The following standard maxima did not change (0.00%). Dust Bells sets
the three-voice render peak. The regression matrix sets the combined
peak. The separate model-switch tests above are not part of this suite.

| Standard test | Render | Including callbacks |
|---|---:|---:|
| Three voices, all cases | 243,615 | 250,536 |
| Three voices, presets | 243,615 | 244,248 |
| Three voices, selection matrix | 230,044 | 250,501 |
| Three voices, switch to String Machine | 226,687 | 229,984 |
| Eight voices, switch to String Machine | 616,409 | 625,201 |
| Eight voices, other switch | 559,733 | 567,948 |

Eight additional performances used eight independent notes. Of 768
blocks, 384 improved and 384 stayed the same. None regressed.

| Eight-note preset | Render before → after | Including callbacks before → after |
|---|---:|---:|
| Pixel Crush | 555,592 → 531,128 | 558,220 → 533,756 |
| Hammer On | 624,023 → 614,519 | 626,651 → 617,147 |
| Acid Bass | 466,814 → 459,698 | 468,161 → 461,083 |
| Chip Bass | 276,901 → 272,713 | 278,415 → 275,341 |
| Drawbar Pulse | 611,480 → 611,480 | 613,092 → 613,092 |
| Swell Strings | 601,018 → 601,018 | 603,646 → 603,646 |
| Crackle Pad | 643,845 → 643,845 | 646,473 → 646,473 |
| Clavinet | 645,186 → 645,186 | 646,798 → 646,798 |

## Ten passes combined

Against the original per-model baseline (`b71b8a7`), **59 of 72** presets
improved and 13 stayed the same. The equal-weight mean reduction was
**5.14%**. Of 10,648 blocks, 6,466 improved, 4,182 stayed the same and
none regressed. Across 69 trials, 37 changes qualified across 20 models.
The table compares the archived baseline with the final replay. It
excludes earlier shared voice work and does not sum pass percentages.

| Model | Selection saved | Confirmation saved | Selection original → final (saved) | Confirmation original → final (saved) |
|---|---:|---:|---:|---:|
| Waveshaper | 1.22% | 1.22% | 14,825,473 → 14,644,021 (181,452) | 29,692,608 → 29,329,732 (362,876) |
| 2-Op FM | 1.35% | 1.34% | 17,932,497 → 17,689,809 (242,688) | 36,267,312 → 35,781,936 (485,376) |
| Formant | 2.09% | 2.31% | 19,180,540 → 18,780,399 (400,141) | 37,312,685 → 36,450,883 (861,802) |
| Additive | 10.36% | 10.36% | 23,609,016 → 21,163,704 (2,445,312) | 47,204,746 → 42,314,122 (4,890,624) |
| Wavetable | 4.52% | 4.51% | 18,879,381 → 18,025,365 (854,016) | 37,891,293 → 36,183,261 (1,708,032) |
| Chords | 7.52% | 9.28% | 21,463,766 → 19,848,644 (1,615,122) | 42,370,891 → 38,437,075 (3,933,816) |
| Speech | 14.29% | 5.47% | 10,957,968 → 9,391,830 (1,566,138) | 28,626,645 → 27,061,227 (1,565,418) |
| Swarm | 5.60% | 5.59% | 19,450,565 → 18,361,249 (1,089,316) | 38,932,546 → 36,755,116 (2,177,430) |
| Inharm String | 9.82% | 10.80% | 20,628,481 → 18,602,543 (2,025,938) | 41,359,323 → 36,893,057 (4,466,266) |
| Bass Drum | 7.60% | 7.43% | 18,417,945 → 17,018,768 (1,399,177) | 36,909,722 → 34,165,868 (2,743,854) |
| Snare Drum | 1.35% | 1.36% | 19,094,942 → 18,836,894 (258,048) | 38,037,722 → 37,521,626 (516,096) |
| Hi-Hat | 2.38% | 2.38% | 19,867,736 → 19,394,673 (473,063) | 39,779,816 → 38,833,578 (946,238) |
| VA + Filter | 3.29% | 3.28% | 16,335,702 → 15,798,741 (536,961) | 32,743,349 → 31,669,149 (1,074,200) |
| Phase Distortion | 1.69% | 1.69% | 21,652,533 → 21,286,773 (365,760) | 43,161,779 → 42,430,269 (731,510) |
| 6-Op FM 1 | 10.59% | 9.66% | 21,829,283 → 19,517,393 (2,311,890) | 42,915,573 → 38,771,922 (4,143,651) |
| 6-Op FM 2 | 9.41% | 11.04% | 21,401,111 → 19,388,222 (2,012,889) | 44,008,644 → 39,149,664 (4,858,980) |
| 6-Op FM 3 | 9.97% | 10.06% | 21,376,530 → 19,245,768 (2,130,762) | 142,344,632 → 128,020,013 (14,324,619) |
| Wave Terrain | 2.22% | 2.13% | 19,942,569 → 19,500,201 (442,368) | 41,474,376 → 40,589,640 (884,736) |
| String Machine | 16.50% | 16.47% | 23,994,053 → 20,034,597 (3,959,456) | 48,127,485 → 40,198,964 (7,928,521) |
| Chiptune | 3.96% | 3.98% | 9,530,773 → 9,153,227 (377,546) | 19,031,893 → 18,273,915 (757,978) |

## Verification

Two identical baseline runs had zero instruction spread. One measured
run per image per set cleared that spread and the 1% threshold for each
retained model. The independent GCC 10.3 rebuild matched the retained
ELF and packed file byte for byte. Both images reproduced all 89 archived
cases: 33 selection, 27 holdout and 29 regression.

- Regressions: none. Individual stereo lanes, mix, graph, activity,
  events and callback work matched. No render or combined peak increased.
  Retained builds passed counter-free, memory-instrumented, switch and
  native checks, including all 28 modulation routes.
- All 56 short preset checks (14 per changed model, 34 blocks each)
  matched archived audio with no higher peaks. Direct engine comparisons
  matched both outputs, state and scratch over 14,336 blocks and 56
  resets. VA + Filter covered four seeds and 8,192 blocks. Chiptune
  covered all three envelope modes and 934 envelope updates.
- The Wavetable probe called the packed factory loader. It checked all
  256 addresses against each image's table base and compared the table
  contents before comparing relative offsets. A control with two
  differently located tables matched. Corrupting entries 0, 64 and 255
  separately failed as expected. The existing allocator advances 256
  bytes, but the four-bank map uses 1,024 bytes. It fits the dedicated
  16,384-byte engine buffer, which the allocator resets between engines.
  This pass left that layout unchanged. Do not assume the next 768
  bytes are free while this map is live.
- Packed size: 274,876 → 275,036 bytes. Arena: 425,376 → 425,536 at three
  voices and 571,136 → 571,296 at eight. Maximum stack stayed at 852
  bytes (limit 1,024). Creation stayed at 86,221 instructions per voice.
  No audio allocations or new file access. Only the expected 230 optional
  file probes ran during setup.
- ID 700, 82 parameters, macros, 384 presets and four default/eight maximum
  voices are unchanged.

Packed SHA-256:

- Before: `394a20c8bb5f9caa87a31e1358a13de4b2b3b10209ebcc4e211b1b07b1d337cf`
- After: `33316274e819fd34ed7174585e00265a75997bd6655cc15d9a757e14e233c4b6`

## Stopping point

Seven trials: four kept, two rejected and one inconclusive. Not selected: 0.
No censored, dependency-deferred, errored or timed-out trials.
Active budget charged: 48m 56s including confirmation. Elapsed to the end
of replay: 56m 55s. No paid workers, services or judges ($0 direct
experiment cost). Nothing pushed or installed.

One more full trial would have risked the time reserved for independent
confirmation. The next candidate, `kick-drive`, would restore the fused
multiply-subtract at the input to the analog kick diode. In v067 the
compiler separated those operations and simplified the positive branch.
That is a possible cause of drift, not a diagnosis. The projected
1.2–2.5% selection saving remains untested.

In the Tracker profiler checkout at `ff6f171`, see
`.context/compound-engineering/ce-optimize/trash-models/window-10/experiment-log.yaml`
and `build/perf/trash-models/tenth/` for the profile, direct checks,
`window10.json`, `cumulative10.json` and `end10-stack.json`.
