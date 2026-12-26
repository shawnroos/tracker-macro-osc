# TRASH: sixth pass, five models

The worst eight-voice block across the standard suite and seven extra
performances fell from **668,672 to 646,798 instructions** including
callbacks (3.27%). Clavinet now costs more at its peak than switching to
String Machine. With three voices, render work at the peak fell 1.56%,
but the maximum including callbacks did not change.

This pass improved **15 of 72** presets, all three tested performances of
each changed model. The other 57 were unchanged. The mean reduction was
**0.52%**, weighting all presets equally. Of 10,648 standard blocks, 1,504
took fewer instructions, 9,144 were unchanged and none took more.

These are emulated ARM instruction counts from packed images, not CPU
percentages, cycles or a prediction of playback on the device. The comparison
starts at the [fifth pass](trash-models-round-5.md) (`03fd645`, DSP `3f41fd0`)
and ends at `88984a5`.

## Where the peaks moved

These are maxima across the 89 standard cases. The last column uses the
render and callback counts from the **same block**. Percentages are
reductions. The two matrix tests are separate performances.

| Workload | Render before → after | Including callbacks before → after |
|---|---:|---:|
| Three voices, all cases | 248,796 → 244,908 (1.56%) | 250,536 → 250,536 (0.00%) |
| Three voices, presets | 248,796 → 244,908 | 249,429 → 245,541 |
| Three voices, matrix (selection) | 230,044 → 230,044 | 250,501 → 250,501 |
| Three voices, matrix (regression) | 229,623 → 229,623 | 250,536 → 250,536 |
| Three voices, switch to String Machine | 244,689 → 232,603 | 247,986 → 235,900 |
| Eight voices, switch to String Machine | 659,880 → 631,185 (4.35%) | 668,672 → 639,977 (4.29%) |
| Eight voices, other switch | 573,272 → 573,272 | 581,483 → 581,483 |

Palm Mute still sets the three-voice render maximum. In block 52 of the
regression matrix, 227,511 render instructions plus 23,025 callback
instructions still set the combined maximum. More work on Palm Mute
alone would not lower it.

### Eight independent voices

We replayed the five changed selection presets plus Crackle Pad and
Clavinet against the previous build's eight-note recordings. These checks
did not select implementations. Of **672** additional blocks, **480**
improved, 192 were unchanged and none slowed down.

| Preset | Render before → after | Including callbacks before → after |
|---|---:|---:|
| Drawbar Pulse | 656,360 → 642,984 | 657,972 → 644,596 |
| Crackle Pad | 643,845 → 643,845 | 646,473 → 646,473 |
| Hammer On | 650,161 → 634,427 | 652,789 → 637,055 |
| March Roll | 553,577 → 546,185 | 553,601 → 546,209 |
| Polar Crossing | 580,328 → 567,656 | 581,940 → 569,268 |
| Swell Strings | 645,532 → 616,019 | 648,160 → 618,647 |
| Clavinet | 645,186 → 645,186 | 646,798 → 646,798 |

Clavinet and Crackle Pad are now only 325 instructions apart including
callbacks. The standard switch improved by 28,695 instructions, but the
highest combined count across both suites fell by 21,874. Neither result
covers every possible patch or sequence.

## Whole performances

Each model had to save at least 1% on its selection performance and again
on the sum of its two reserved performances. No peak exceptions. These
are before/after totals for the integrated images. The same totals held
for each individual commit against its immediate predecessor.

| Model | Selection before → after | Saved | Confirmation before → after | Saved |
|---|---:|---:|---:|---:|
| Additive | 22,730,424 → 22,263,480 | 466,944 (2.05%) | 45,447,562 → 44,513,674 | 933,888 (2.05%) |
| Inharm String | 20,148,817 → 19,761,725 | 387,092 (1.92%) | 40,399,995 → 39,665,122 | 734,873 (1.82%) |
| Snare Drum | 19,094,942 → 18,836,894 | 258,048 (1.35%) | 38,037,722 → 37,521,626 | 516,096 (1.36%) |
| Wave Terrain | 19,942,569 → 19,500,201 | 442,368 (2.22%) | 41,474,376 → 40,589,640 | 884,736 (2.13%) |
| String Machine | 21,702,917 → 20,584,656 | 1,118,261 (5.15%) | 43,545,213 → 41,301,203 | 2,244,010 (5.15%) |

The original selection profiles covered 24 presets and the modulation
matrix. Each instruction trace matched the archived total and peak block
after counting the whole block rather than a single voice. Traffic below
is the change in bytes in the second measured block of each selection
performance.

- **String Machine** (`ba800e9`, forecast 3–7%, within range). In Swell
  Strings, 138,163 of 147,456 oscillator samples did not cross a segment.
  Reuse the three saw origins until the next crossing. Chords keeps its
  old calculation. Reads rose by 528 bytes, writes were unchanged.
- **Inharm String** (`4f5ca15`, 1.3–4%, within range). Carry the DC blocker
  and the active bridge or dispersion history through the delay loop.
  Reads fell by 10,296 bytes and writes by 7,128. Hammer On used eight
  more stack bytes, from 656 to 664.
- **Additive** (`47f898b`, 1–2%, slightly above range). Skip the identity
  table and normalize four consecutive harmonics at a time. Keep the
  sparse organ mapping and smoothing order. Reads fell by 7,260 bytes;
  writes rose by 264.
- **Wave Terrain** (`145d448`, 1–2.5%, within range). Compute one width
  per oversampled pair. Keep the terrain functions and interpolation
  unchanged. Traffic did not change.
- **Snare Drum** (`88984a5`). The 1–4% forecast assumed removing both
  magnitude calls. The measured 1.35% came from removing only the first.
  Removing both in an earlier trial changed the packed filter arithmetic
  and audio. The retained version rounds the product of the two filter
  coefficients before applying it to the error. Reads fell by 1,584 bytes,
  writes were unchanged.

### Two rejected versions

**String Machine v037** saved 6.82% on selection and passed the ordinary
comparisons and direct sweep. Both replays with memory hooks changed the
stereo, voice and graph hashes and counted 78 fewer instructions in the
first block. The reference repeated exactly. The cause of the discrepancy
is unresolved. We rejected it and kept the version that updates origins
inside the existing crossing branch. Ordinary replay alone missed this.

**Filtered Noise v041** added stack spills. Surf used 30,720 more
instructions (0.04%) and all 480 blocks slowed down. Its render peak rose
from 184,474 to 184,540. That was the second consecutive miss for this
model, so testing stopped there.

## Six passes combined

Against the original per-model baseline (`b71b8a7`), **50 of 72** presets
improved, 22 were unchanged and the mean reduction was **3.72%**. Of 10,648
blocks, 5,347 improved, 5,301 were unchanged and none regressed. This is a
direct comparison, not a sum of percentages. It excludes earlier shared
voice optimizations. Of 43 trials, 22 qualified across 17 models.

| Model | Selection saved | Confirmation saved |
|---|---:|---:|
| Waveshaper | 1.22% | 1.22% |
| 2-Op FM | 1.35% | 1.34% |
| Formant | 2.09% | 2.31% |
| Additive | 5.70% | 5.70% |
| Chords | 4.20% | 7.78% |
| Speech | 14.29% | 5.47% |
| Swarm | 2.28% | 2.28% |
| Inharm String | 4.20% | 4.10% |
| Bass Drum | 4.52% | 4.51% |
| Snare Drum | 1.35% | 1.36% |
| VA + Filter | 1.79% | 1.78% |
| Phase Distortion | 1.69% | 1.69% |
| 6-Op FM 1 | 10.59% | 9.66% |
| 6-Op FM 2 | 9.41% | 11.04% |
| 6-Op FM 3 | 9.97% | 10.06% |
| Wave Terrain | 2.22% | 2.13% |
| String Machine | 14.21% | 14.18% |

## Checks and limits

Two identical baseline runs showed zero spread. One measured run per
image per set cleared that spread and the 1% gate for each retained
change. The independent GCC 10.3 rebuild matched the retained ELF and
packed file byte for byte. Both images reproduced all archived results.

- All 89 cases (33 selection, 27 holdout, 29 regression) matched individual
  stereo lanes, mix, graph, events and activity. No regressions or higher
  peaks. Each retained build passed all 89 cases without instruction
  counters, plus switch, traffic and native tests including 28 modulation routes.
- All 70 short preset checks (14 per model, 34 blocks each) matched the
  archived audio without higher peaks. Direct packed calls matched 10,240
  blocks of audio, state and scratch, including 19 String Machine resets
  with dirty memory and eight resets for each of the other four models.
- Packed size rose from 274,888 to 274,960 bytes. Arena use rose from
  425,376 to 425,440 bytes for three voices and from 571,136 to 571,200
  for eight. Maximum stack fell from 860 to 856 bytes (limit 1,024).
  Creation stayed at 86,221 instructions per voice. No new file access or
  render allocations. Only the expected 230 optional-file setup probes ran.
- ID 700, 82 parameters, macros, 384 presets and four default/eight maximum
  voices remain unchanged.

Packed SHA-256:

- Before: `fcd8f1ccb2a15a2ca752a738cb628a220daba15b76a240adcfa6869e3a7363b7`
- After: `03e3cbaa4f95806b3ec5a81a3130d98099e3c3b1eecb30e33e94c31938571577`

All six leads from this profile were tested. Seven trials: five kept,
two rejected. Not selected: 0. No inconclusive, censored, deferred,
timed-out or errored trials. The failed traffic check above was reproduced
and counted as a rejection. Active time was 57m 18s including confirmation;
elapsed time was 68m 25s including waits. No paid workers, services or
judges ($0 direct experiment cost). Nothing pushed or installed.

Further changes need fresh evidence. The three-voice callback peak and
the close eight-voice preset peaks are measured limits of these tests,
not evidence that a particular change will lower them.

In the Tracker profiler checkout at `ff6f171`, see
`.context/compound-engineering/ce-optimize/trash-models/window-6/experiment-log.yaml`
and `build/perf/trash-models/sixth/` for `window6.json`, `cumulative6.json`,
`end6-stack.json`, `profile.json` and the per-model checks.
