# TRASH: sixteenth per-model pass

**Swarm used 6.36% fewer instructions on Saw Rip and 6.35% fewer on the
two reserved performances combined.** The Speech change saved only
0.47% on its reserved pair. I kept Swarm and reverted Speech.

Across all 100 trials, **57 changes qualified**. Against the original
per-model baseline, 59 of 72 presets improved. The mean saving across
all 72 was 7.16%. None of the 10,648 measured blocks got slower.

These are packed ARM instruction counts in emulation. They do not measure
cycles, CPU use or playback reliability on a Tracker.

## The last two trials

Both ran against [v098](trash-models-round-15.md) (DSP `ede639c`, report
`a19b838`). Each change had to save at least 1% on selection and separately
on the two reserved performances combined. The 3% target was advisory.
Forecasts refer to the selection preset.

| Trial | Forecast | Selection before → after | Saved | Confirmation before → after | Saved |
|---|---:|---:|---:|---:|---:|
| v099 Speech | 1.2–2.1% | 8,651,055 → 8,511,848 | 139,207 (1.61%) | 26,318,946 → 26,195,723 | 123,223 (0.47%) |
| v100 Swarm | 2.0–4.5% | 17,754,781 → 16,625,625 | 1,129,156 (6.36%) | 35,548,876 → 33,290,970 | 2,257,906 (6.35%) |

**Speech, v099: inconclusive, reverted.** The forecast used v093. Code
Reader had the same block counts on v098, but the baseline images differ.
The v098 profile counted 8,634 calls to render one LPC sample. Computing
pitch once per block and returning both outputs together saved 139,207
instructions on Code Reader. Speak Sequence saved 123,223, but Lip Pop
did not change. Audio and individual voices matched. Testing stopped
before the direct state probe because the pair missed the threshold.

**Swarm, v100 (`0729f2b`): kept.** Saw Rip exceeded its v098
forecast. The independent replay reproduced both Swarm results above.
The v098 profile matched 24 selection presets and the matrix on total,
peak and peak position. Swarm made 294,912 saw wrap checks on Saw Rip
but crossed the end of a cycle only 1,679 times.

For a full 12-sample block, the saw now checks whether the starting
phase plus 12 times the higher frequency endpoint is below 0.999 cycles.
The linear ramp stays between those endpoints apart from rounding.
The margin leaves 0.001 cycles for that rounding. Near the limit, the
saw still checks each sample and applies the original edge corrections.
Both paths advance frequency, phase and gain in order and use the carry
from the last sample. Other block lengths keep the per-sample checks.

| Swarm preset | Render peak | Peak including callbacks |
|---|---:|---:|
| Saw Rip | 194,085 → 183,535 (5.44%) | 194,852 → 184,378 (5.38%) |
| Super Swarm Lead | 193,210 → 181,112 (6.26%) | 193,863 → 181,664 (6.29%) |
| Bee Sting | 195,434 → 183,278 (6.22%) | 195,761 → 183,605 (6.21%) |

The switch to Swarm peaked at 182,705 including callbacks, down
from 193,353. The trade-off was more memory traffic: 1,320 additional
bytes read and 264 written in the sampled warm block. Saw Rip used
604 stack bytes instead of 596. The packed image grew by 448 bytes.
The results do not imply a saving at every pitch: blocks near a wrap
pay for the new check as well as the original checks.

## Change since v098

**3 of 72** presets improved and 69 stayed the same. The mean reduction
was **0.26%**, weighting each preset equally. Of 10,648 blocks, 288 improved,
10,360 stayed the same and none got slower.

| Presets | Instructions before → after | Saved | Mean per preset |
|---|---:|---:|---:|
| Selection (24) | 490,268,394 → 489,139,238 | 1,129,156 | 0.26% |
| Holdout (24) | 500,470,767 → 499,332,331 | 1,138,436 | 0.27% |
| Regression (24) | 512,669,366 → 511,549,896 | 1,119,470 | 0.26% |
| All (72) | 1,503,408,527 → 1,500,021,465 | 3,387,062 | 0.26% |

## Peak costs

A combined peak uses only callbacks and rendering in the same block.
Dust Bells still sets the three-voice render maximum. The regression
matrix sets the three-voice combined maximum.

| Standard test | Render before → after | Including callbacks before → after |
|---|---:|---:|
| Three voices, all cases | 243,615 → 243,615 (0.00%) | 250,536 → 250,536 (0.00%) |
| Three voices, presets | 243,615 → 243,615 (0.00%) | 244,248 → 244,248 (0.00%) |
| Three voices, selection matrix | 230,044 → 230,044 (0.00%) | 250,501 → 250,501 (0.00%) |
| Three voices, switch to String Machine | 217,909 → 217,909 (0.00%) | 221,206 → 221,206 (0.00%) |
| Eight voices, switch to String Machine | 593,001 → 593,001 (0.00%) | 601,793 → 601,793 (0.00%) |
| Eight voices, other switch | 557,080 → 557,080 (0.00%) | 565,318 → 565,318 (0.00%) |

Six additional performances used eight independent voices each. All
96 Saw Rip blocks improved. The other 480 stayed the same.

| Eight-note preset | Render before → after | Including callbacks before → after |
|---|---:|---:|
| Drawbar Pulse | 596,080 → 596,080 (0.00%) | 597,692 → 597,692 (0.00%) |
| Saw Rip | 519,010 → 496,441 (4.35%) | 522,635 → 500,369 (4.26%) |
| Crackle Pad | 643,845 → 643,845 (0.00%) | 646,473 → 646,473 (0.00%) |
| Hammer On | 584,041 → 584,041 (0.00%) | 586,669 → 586,669 (0.00%) |
| Swell Strings | 577,610 → 577,610 (0.00%) | 580,238 → 580,238 (0.00%) |
| Clavinet | 645,186 → 645,186 (0.00%) | 646,798 → 646,798 (0.00%) |

## Sixteen passes combined

The original per-model baseline is `b71b8a7`. These results exclude
the earlier shared voice work. Of 100 trials, 57 qualified across
20 models, 30 failed a gate and 13 were inconclusive.

**59 of 72** presets improved and 13 stayed the same. The mean reduction
was **7.16%**, weighting each preset equally. Of 10,648 blocks, 6,466 improved,
4,182 stayed the same and none got slower.

| Presets | Instructions before → after | Saved | Mean per preset |
|---|---:|---:|---:|
| Selection (24) | 523,075,426 → 489,139,238 | 33,936,188 | 7.34% |
| Holdout (24) | 531,930,499 → 499,332,331 | 32,598,168 | 6.66% |
| Regression (24) | 556,204,999 → 511,549,896 | 44,655,103 | 7.48% |
| All (72) | 1,611,210,924 → 1,500,021,465 | 111,189,459 | 7.16% |

The mean gives each preset equal weight. The totals give longer
performances more weight. Neither number determined which changes
qualified. Each model below cleared the threshold on both sets.

| Model | Selection saved | Confirmation saved | Selection original → final (saved) | Confirmation original → final (saved) |
|---|---:|---:|---:|---:|
| Waveshaper | 4.59% | 4.63% | 14,825,473 → 14,145,047 (680,426) | 29,692,608 → 28,318,841 (1,373,767) |
| 2-Op FM | 1.35% | 1.34% | 17,932,497 → 17,689,809 (242,688) | 36,267,312 → 35,781,936 (485,376) |
| Formant | 5.81% | 6.15% | 19,180,540 → 18,065,390 (1,115,150) | 37,312,685 → 35,018,815 (2,293,870) |
| Additive | 12.63% | 12.64% | 23,609,016 → 20,626,104 (2,982,912) | 47,204,746 → 41,238,922 (5,965,824) |
| Wavetable | 5.70% | 5.68% | 18,879,381 → 17,804,181 (1,075,200) | 37,891,293 → 35,740,893 (2,150,400) |
| Chords | 8.76% | 10.56% | 21,463,766 → 19,584,284 (1,879,482) | 42,370,891 → 37,897,843 (4,473,048) |
| Speech | 21.05% | 8.06% | 10,957,968 → 8,651,055 (2,306,913) | 28,626,645 → 26,318,946 (2,307,699) |
| Swarm | 14.52% | 14.49% | 19,450,565 → 16,625,625 (2,824,940) | 38,932,546 → 33,290,970 (5,641,576) |
| Inharm String | 14.97% | 16.20% | 20,628,481 → 17,540,549 (3,087,932) | 41,359,323 → 34,659,217 (6,700,106) |
| Bass Drum | 7.60% | 7.43% | 18,417,945 → 17,018,768 (1,399,177) | 36,909,722 → 34,165,868 (2,743,854) |
| Snare Drum | 6.04% | 6.08% | 19,094,942 → 17,941,461 (1,153,481) | 38,037,722 → 35,725,774 (2,311,948) |
| Hi-Hat | 10.53% | 10.52% | 19,867,736 → 17,776,137 (2,091,599) | 39,779,816 → 35,595,777 (4,184,039) |
| VA + Filter | 3.29% | 3.28% | 16,335,702 → 15,798,741 (536,961) | 32,743,349 → 31,669,149 (1,074,200) |
| Phase Distortion | 1.69% | 1.69% | 21,652,533 → 21,286,773 (365,760) | 43,161,779 → 42,430,269 (731,510) |
| 6-Op FM 1 | 10.59% | 9.66% | 21,829,283 → 19,517,393 (2,311,890) | 42,915,573 → 38,771,922 (4,143,651) |
| 6-Op FM 2 | 9.41% | 11.04% | 21,401,111 → 19,388,222 (2,012,889) | 44,008,644 → 39,149,664 (4,858,980) |
| 6-Op FM 3 | 9.97% | 10.06% | 21,376,530 → 19,245,768 (2,130,762) | 142,344,632 → 128,020,013 (14,324,619) |
| Wave Terrain | 2.22% | 2.13% | 19,942,569 → 19,500,201 (442,368) | 41,474,376 → 40,589,640 (884,736) |
| String Machine | 19.91% | 19.87% | 23,994,053 → 19,217,445 (4,776,608) | 48,127,485 → 38,564,660 (9,562,825) |
| Chiptune | 5.45% | 5.47% | 9,530,773 → 9,011,723 (519,050) | 19,031,893 → 17,990,650 (1,041,243) |

## Verification

Two unchanged baseline runs showed zero spread. The Swarm change and
all 20 cumulative model results cleared that spread and the 1% floor
on each set. Each comparison used one measured run per image per set.
The final GCC 10.3 build matched the retained ELF and packed image
byte for byte. Replays of v098 and v100 reproduced all 33 selection,
27 holdout and 29 regression cases.

- Regressions: none. Stereo, individual voices, graph, events, activity
  and callback work matched. No measured render or combined peak rose.
  Swarm passed counter-free replay, memory tracing, model switching
  and native tests, including 28 modulation routes.
- The short checks covered 14 presets each for Swarm and Speech, 34 blocks
  per preset. All matched archived audio without higher peaks. The final
  direct comparisons covered 4,096 blocks and 16 resets. Stereo, scratch,
  persistent state and random state matched. Speech served as a control;
  the test verified all five ROM banks before normalizing pointers.
- A separate Swarm test placed the eight saw phases on either side of
  the guard and actual wrap boundaries across 64 notes and eight ramp
  ratios. The first run failed its coverage check: the test had set
  timbre instead of harmonics to zero. The corrected test checked equal
  pitch across lanes and required crossings and non-crossings in every
  wrap group. The same images matched on 1,216 blocks, including
  1,024 prepared blocks with 2,028 wraps and 6,164 non-wraps. The
  final replay repeated those counts and the state and audio digest.
- Packed size: 277,436 → 277,884 bytes. Arena: 427,936 → 428,384 bytes at three voices
  and 573,696 → 574,144 at eight. Maximum standard stack: 832 bytes (limit
  1,024). Creation stayed at 86,221 instructions per voice. No new
  audio allocations or file access. Setup made 230 optional file probes.
- ID 700, 82 parameters, macros, 384 presets, four default voices and
  eight maximum voices remain unchanged.

Packed SHA-256:

- v098: `1447d4d2ba8589759decbf5bbc102d40280065a50cf30f1f5df97e013caf1629`
- v100: `2a822f7ea4f1630cd72154b925dc843bc588e76e0e640104a9d54b51db8b7cd0`

## Stopping point

The run stopped at the approved 100-trial limit. Clavinet remains the
most expensive measured eight-note performance at 646,798 instructions
including callbacks, just above Crackle Pad at 646,473. Both models
already reached the two-miss stop. Further gains are unknown.

Pass 16: two trials, one kept, one inconclusive, none rejected.
Not selected: 0. No deferred dependencies, censored measurements,
measurement errors or timeouts. One supplemental test needed the
coverage correction described above. The original failure and the
successful retry are both archived.

- Active time including confirmation: 25m 27s.
  Elapsed through replay: 31m 57s.
- Across 16 windows: 12h 37m 48s charged active time,
  20h 16m 55s elapsed within windows. The charge
  includes time between the last trial and its diagnostic retry.
- Recorded direct spend: $0. No paid workers, services or judges.
  Local machine costs are not metered. Nothing pushed or installed.

In the Tracker profiler checkout at `ff6f171`, see
`.context/compound-engineering/ce-optimize/trash-models/window-16/experiment-log.yaml`
and `build/perf/trash-models/sixteenth/` for the profile, comparisons,
`window16.json`, `cumulative16.json`, `end16-stack.json` and direct checks.
