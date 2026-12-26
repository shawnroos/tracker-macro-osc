# TRASH: fourteenth per-model pass

**Five models improved.** On the reserved performances, Inharm String
saved 3.31%, Waveshaper 2.35%, Chiptune 1.55%, Swarm 1.46% and Snare
Drum 1.24%. The busiest eight-note block remained Clavinet at 646,798
instructions including callbacks.

**15 of 72** presets improved and 57 stayed the same. The mean reduction
was **0.41%**, weighting each preset equally. Of 10,648 blocks, 1,718 improved,
8,930 stayed the same and none got slower.

These figures count ARM instructions in emulation. They do not measure
CPU use, hardware cycles or playback reliability on a Tracker.

## Results against the thirteenth pass

The independent replay compared [v087](trash-models-round-13.md)
(DSP `31c3ce5`, report `922b55a`) with v093 (`8bd23ee`).
Each model had to save at least 1% on its selection performance and
separately on its two reserved performances combined. No block could get
slower. The 3% target was advisory.

| Model | Selection before → after | Saved | Confirmation before → after | Saved |
|---|---:|---:|---:|---:|
| Waveshaper | 14,486,039 → 14,145,047 | 340,992 (2.35%) | 29,000,825 → 28,318,841 | 681,984 (2.35%) |
| Swarm | 18,021,403 → 17,754,781 | 266,622 (1.48%) | 36,074,624 → 35,548,876 | 525,748 (1.46%) |
| Inharm String | 18,602,543 → 18,047,315 | 555,228 (2.98%) | 36,893,057 → 35,672,747 | 1,220,310 (3.31%) |
| Snare Drum | 18,170,196 → 17,941,461 | 228,735 (1.26%) | 36,173,420 → 35,725,774 | 447,646 (1.24%) |
| Chiptune | 9,153,227 → 9,011,723 | 141,504 (1.55%) | 18,273,915 → 17,990,650 | 283,265 (1.55%) |

## What changed

The v087 profile reproduced the totals, peaks and peak positions for
24 selection presets and the matrix. The Snare Drum forecast came from
v081. March Roll still matched on v087, apart from resources. The
other forecasts use v087. Each trial ran against the most recent
retained image. Traffic shows bytes per sampled warm block. The render
peak and stack figures use the named selection preset.

| Trial | Forecast | Measured | Render peak | Switch with callbacks | Read / write change | Stack bytes |
|---|---:|---:|---:|---:|---:|---:|
| v089 vs v087, March Roll | 1.1–1.65% | 1.26% | 197,559 → 195,306 | 195,121 → 192,874 | −4,092 / −8,116 | 672 → 684 |
| v090 vs v089, Folded Lead | 1.5–2.8% | 2.35% | 157,858 → 154,195 | 154,963 → 151,300 | −396 / −396 | 608 → 596 |
| v091 vs v090, Hammer On | 1.5–3% | 2.98% | 230,636 → 224,633 | 251,484 → 243,465 | −13,068 / −3,960 | 664 → 684 |
| v092 vs v091, Saw Rip | 1.2–2% | 1.48% | 196,794 → 194,085 | 195,984 → 193,353 | −468 / −132 | 604 → 596 |
| v093 vs v092, Chip Bass | 1.05–1.5% | 1.55% | 100,929 → 99,411 | 133,838 | −1,452 / −1,460 | 664 |

**Snare Drum, v089 (`2119984`).** The earlier analog change alone
saved 0.65%. This version keeps the analog pulse and envelope histories
local and also carries both synthetic phases and the
hold counter through the block. It keeps the fused second phase advance
and the rounding of the noise filter and final gain.

**Waveshaper, v090 (`90604f3`).** Both fold tables use the same fractional
position. The old loop used 13 instructions to compute eight addresses.
The new loop forms two base addresses and reads the same four offsets
from each. It keeps the guard sample, interpolation order and polarity
of the second fold.

**Inharm String, v091 (`02c9201`).** Each string now keeps its
damping coefficients and both filter histories local to the delay loop.
Both bridge and dispersion modes preserve the packed feedback rounding
and the rounded gain product. When low notes skip a delay update, both
histories stay unchanged. This cut the most work on the reserved pair (3.31%), at the
cost of 20 additional stack bytes on Hammer On.

**Swarm, v092 (`1d59b27`).** Full blocks run all twelve saw updates
in order, keeping every phase wrap test and correction. Other lengths
still use a sample loop. This added 540 bytes to the packed image and
cut eight stack bytes on Saw Rip.

**Chiptune, v093 (`8bd23ee`).** The master clock now stays local while
the slave phase and edge flag keep their original updates. The envelope
loop applies four successive gains at a time on full blocks. The direct
test exercised 934 envelope updates and all three shape ranges. The
switch peak stayed flat. The 1.55% selection saving narrowly exceeded
the forecast. The packed image grew by 608 bytes.

## Rejected: String Machine

**v094** saved 2.62% on Swell Strings (forecast 1–1.55%), and its
render peak fell from 218,097 to 212,553. The stereo mix and individual
voices changed. I reverted it without running the reserved performances.

The two delay lines sit 512 samples apart in a 1,024-sample ring. Sharing
their address calculations also changed the generated floating-point
instructions. In v093 the fast modulation product rounded first. The
slow contribution used a fused multiply-add, then the loop added 192.
In v094 the loop used 192 as the initial value of the first fused
multiply-add. That changes a rounding point. The test did not isolate
whether this alone explains the mismatch.

## Peak costs

A combined peak uses only callbacks and rendering in the same block.
Dust Bells still sets the three-voice render maximum. The regression
matrix sets the three-voice combined maximum.

| Standard test | Render before → after | Including callbacks before → after |
|---|---:|---:|
| Three voices, all cases | 243,615 → 243,615 (0.00%) | 250,536 → 250,536 (0.00%) |
| Three voices, presets | 243,615 → 243,615 (0.00%) | 244,248 → 244,248 (0.00%) |
| Three voices, selection matrix | 230,044 → 230,044 (0.00%) | 250,501 → 250,501 (0.00%) |
| Three voices, switch to String Machine | 223,057 → 223,057 (0.00%) | 226,354 → 226,354 (0.00%) |
| Eight voices, switch to String Machine | 606,729 → 606,729 (0.00%) | 615,521 → 615,521 (0.00%) |
| Eight voices, other switch | 557,080 → 557,080 (0.00%) | 565,318 → 565,318 (0.00%) |

Each of the nine additional performances used eight independent voices. Of
864 blocks, 480 improved and 384 stayed the same. None regressed.

| Eight-note preset | Render before → after | Including callbacks before → after |
|---|---:|---:|
| Folded Lead | 421,233 → 411,465 (2.32%) | 422,663 → 412,895 (2.31%) |
| Drawbar Pulse | 611,480 → 611,480 (0.00%) | 613,092 → 613,092 (0.00%) |
| Saw Rip | 526,072 → 519,010 (1.34%) | 529,605 → 522,635 (1.32%) |
| Crackle Pad | 643,845 → 643,845 (0.00%) | 646,473 → 646,473 (0.00%) |
| Hammer On | 614,519 → 598,511 (2.60%) | 617,147 → 601,139 (2.59%) |
| March Roll | 526,560 → 520,524 (1.15%) | 526,584 → 520,548 (1.15%) |
| Swell Strings | 591,338 → 591,338 (0.00%) | 593,966 → 593,966 (0.00%) |
| Chip Bass | 272,713 → 268,657 (1.49%) | 275,341 → 271,285 (1.47%) |
| Clavinet | 645,186 → 645,186 (0.00%) | 646,798 → 646,798 (0.00%) |

## Fourteen passes combined

Against the original per-model baseline (`b71b8a7`), 52 changes qualified
across 20 models in 94 trials. This excludes the earlier shared voice work.

**59 of 72** presets improved and 13 stayed the same. The mean reduction
was **6.49%**, weighting each preset equally. Of 10,648 blocks, 6,466 improved,
4,182 stayed the same and none got slower.

| Model | Selection saved | Confirmation saved | Selection original → final (saved) | Confirmation original → final (saved) |
|---|---:|---:|---:|---:|
| Waveshaper | 4.59% | 4.63% | 14,825,473 → 14,145,047 (680,426) | 29,692,608 → 28,318,841 (1,373,767) |
| 2-Op FM | 1.35% | 1.34% | 17,932,497 → 17,689,809 (242,688) | 36,267,312 → 35,781,936 (485,376) |
| Formant | 5.81% | 6.15% | 19,180,540 → 18,065,390 (1,115,150) | 37,312,685 → 35,018,815 (2,293,870) |
| Additive | 10.36% | 10.36% | 23,609,016 → 21,163,704 (2,445,312) | 47,204,746 → 42,314,122 (4,890,624) |
| Wavetable | 5.70% | 5.68% | 18,879,381 → 17,804,181 (1,075,200) | 37,891,293 → 35,740,893 (2,150,400) |
| Chords | 8.76% | 10.56% | 21,463,766 → 19,584,284 (1,879,482) | 42,370,891 → 37,897,843 (4,473,048) |
| Speech | 21.05% | 8.06% | 10,957,968 → 8,651,055 (2,306,913) | 28,626,645 → 26,318,946 (2,307,699) |
| Swarm | 8.72% | 8.69% | 19,450,565 → 17,754,781 (1,695,784) | 38,932,546 → 35,548,876 (3,383,670) |
| Inharm String | 12.51% | 13.75% | 20,628,481 → 18,047,315 (2,581,166) | 41,359,323 → 35,672,747 (5,686,576) |
| Bass Drum | 7.60% | 7.43% | 18,417,945 → 17,018,768 (1,399,177) | 36,909,722 → 34,165,868 (2,743,854) |
| Snare Drum | 6.04% | 6.08% | 19,094,942 → 17,941,461 (1,153,481) | 38,037,722 → 35,725,774 (2,311,948) |
| Hi-Hat | 7.03% | 7.02% | 19,867,736 → 18,470,900 (1,396,836) | 39,779,816 → 36,985,930 (2,793,886) |
| VA + Filter | 3.29% | 3.28% | 16,335,702 → 15,798,741 (536,961) | 32,743,349 → 31,669,149 (1,074,200) |
| Phase Distortion | 1.69% | 1.69% | 21,652,533 → 21,286,773 (365,760) | 43,161,779 → 42,430,269 (731,510) |
| 6-Op FM 1 | 10.59% | 9.66% | 21,829,283 → 19,517,393 (2,311,890) | 42,915,573 → 38,771,922 (4,143,651) |
| 6-Op FM 2 | 9.41% | 11.04% | 21,401,111 → 19,388,222 (2,012,889) | 44,008,644 → 39,149,664 (4,858,980) |
| 6-Op FM 3 | 9.97% | 10.06% | 21,376,530 → 19,245,768 (2,130,762) | 142,344,632 → 128,020,013 (14,324,619) |
| Wave Terrain | 2.22% | 2.13% | 19,942,569 → 19,500,201 (442,368) | 41,474,376 → 40,589,640 (884,736) |
| String Machine | 17.91% | 17.88% | 23,994,053 → 19,696,677 (4,297,376) | 48,127,485 → 39,523,124 (8,604,361) |
| Chiptune | 5.45% | 5.47% | 9,530,773 → 9,011,723 (519,050) | 19,031,893 → 17,990,650 (1,041,243) |

## Verification

Two baseline runs showed zero spread. Each retained model cleared the
threshold on one measured run per image per set. A fresh GCC 10.3 build
matched the retained ELF and packed image byte for byte. Both builds
reproduced the 33 selection, 27 holdout and 29 regression cases.

- Stereo, individual voices, graph, events, activity and callback work
  matched. No render or combined peak increased. Each retained change
  passed replay without counters, memory tracing, model switches and
  native tests, including 28 modulation routes.
- All 70 short presets matched archived audio with no peak increases
  (14 per changed model, 34 blocks each). Final direct probes covered
  14,336 blocks and 56 resets. Speech and Hi-Hat were unscored controls.
  Both outputs, state, scratch and random sequences matched. The Speech
  probe verified all five ROM banks before comparing relocated pointers.
- Packed size: 276,512 → 277,740 bytes. Arena: 427,008 → 428,224 bytes at three voices and
  572,768 → 573,984 at eight. Standard maximum stack: 852 bytes (limit 1,024).
  Creation stayed at 86,221 instructions per voice. No new file access
  or audio allocations. Setup made the expected 230 optional file probes.
- ID 700, 82 parameters, macros, 384 presets, four default voices and
  eight maximum voices are unchanged.

Packed SHA-256:

- Before: `65a2f70bde04c7b51466cc7528c87f0911b0b8768106f159a9c69348a7e1cec4`
- After: `03e52d10b07cc84c087645cbef703433399b8151ae918f210e300874e310ec84`

## Stopping point

Of six trials, five qualified. One changed the sound and was rejected.
Active time including confirmation: 50m 13s.
Elapsed through replay: 103m 00s. Direct cost: $0. No paid workers,
services or judges. Nothing pushed or installed.

At the decision point, 1,335 active seconds remained. Another full trial
and independent verification required a reserve of 1,470 seconds. No
trial timed out. No measurement was censored. No dependency blocked a trial.

One hypothesis remains untested: `ensemble-fused` would enforce the
original modulation order before the delay offset while retaining the
shared indexing. The estimate is 1.4–2.2% on Swell Strings if the
generated code keeps both. This pass did not establish a plateau.

In the Tracker profiler checkout at `ff6f171`, see
`.context/compound-engineering/ce-optimize/trash-models/window-14/experiment-log.yaml`
and `build/perf/trash-models/fourteenth/` for the profile, direct checks,
`window14.json`, `cumulative14.json` and `end14-stack.json`.
