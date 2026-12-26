# TRASH: fifth pass, FM and String Machine peaks

The heaviest block including callbacks fell **3.13% with three voices** and
**4.07% with eight**. All 12 performances of the four targeted models took
less work. None of the 10,648 standard blocks got slower.

These are executed ARM instructions from packed images, not cycles, CPU
percentages or a playback guarantee. The reference is the [fourth pass](trash-models-round-4.md)
(`510a989`, DSP at `8cc7ed2`). The final DSP is `3f41fd0`.

## What sets the peak now?

Each maximum below covers the applicable cases in the standard 89-case suite.
The last column includes callbacks in the same block, not the sum of two
separately measured maxima.

| Workload | Render before → after | Including callbacks before → after |
|---|---:|---:|
| Three voices, all cases | 258,255 → 248,796 (−3.66%) | 258,636 → 250,536 (−3.13%) |
| Three voices, presets only | 258,255 → 248,796 | 258,582 → 249,429 |
| Three voices, Clavinet | 258,255 → 241,953 | 258,582 → 242,280 |
| Three voices, switch to String Machine | 255,339 → 244,689 | 258,636 → 247,986 |
| Eight voices, switch to String Machine | 688,280 → 659,880 (−4.13%) | 697,072 → 668,672 (−4.07%) |
| Eight voices, other switch test | 573,272 → 573,272 | 581,483 → 581,483 |

Clavinet and the three-voice switch used to be just 54 instructions apart
including callbacks. Lowering only one would have left the other at the top.
Now Palm Mute (Inharm String) sets the three-voice render maximum, and the
modulation matrix test sets the maximum with callbacks. At eight voices
the switch to String Machine still sets both maxima in the standard suite.

### Eight independent notes

We also played all 24 selection presets with eight notes, repeated the six
FM event-omission controls and played Clavinet at eight voices. These are
measured diagnostic cases outside the 89-case suite, not estimates from
three voices. Of 3,360 blocks, 1,056 improved and none got slower.

| Preset | Render before → after | Including callbacks before → after |
|---|---:|---:|
| Ring Receiver | 675,402 → 640,290 | 677,014 → 641,902 |
| Wood Samba | 661,334 → 636,606 | 662,355 → 637,627 |
| Drawbar Organ | 665,373 → 636,509 | 666,985 → 638,121 |
| Swell Strings | 673,932 → 645,532 | 676,560 → 648,160 |
| Clavinet | 688,658 → 645,186 | 690,270 → 646,798 |

Clavinet previously exceeded the eight-voice switch on render work alone.
Across both suites the highest eight-voice render fell **4.18%**, from
688,658 to 659,880. Including callbacks, the switch was highest both times.
Drawbar Pulse (Additive) now leads the eight-note preset tests at 656,360
render and 657,972 with callbacks. Profile the new peaks before choosing
another optimization. The old instruction addresses no longer describe
this build.

## Work over full performances

Each model had to save at least 1% independently on one selection performance
and on the sum of two reserved performances. The table compares whole builds.
Only the one-time delay clear used a separate peak threshold.

| Model | Selection before → after | Saved | Confirmation before → after | Saved |
|---|---:|---:|---:|---:|
| 6-Op FM 1 | 20,518,085 → 19,517,393 | 1,000,692 (4.88%) | 40,299,294 → 38,771,922 | 1,527,372 (3.79%) |
| 6-Op FM 2 | 20,092,970 → 19,388,222 | 704,748 (3.51%) | 41,389,308 → 39,149,664 | 2,239,644 (5.41%) |
| 6-Op FM 3 | 20,068,392 → 19,245,768 | 822,624 (4.10%) | 134,509,013 → 128,020,013 | 6,489,000 (4.82%) |
| String Machine | 22,181,573 → 21,702,917 | 478,656 (2.16%) | 44,502,525 → 43,545,213 | 957,312 (2.15%) |

**Six-operator FM** (`722cc2c`). One sample index addresses modulation
and output. All three banks beat the 1–3% forecast. The packed loop no
longer reloads moving pointers from the stack. In the second block, bank 1
read 9,504 fewer bytes and wrote 9,936 fewer. Banks 2 and 3 each read
6,336 fewer and wrote 6,624 fewer. Both histories, feedback, in-place
modulation, additive writes, release tails and CV retriggers remain active.

**Stereo filter** (`3f41fd0`). Each low-pass filter keeps its state local
until the end of the block. Against the build with the reset already in
place, the filter alone saved 2.13% on selection (22,176,005 → 21,702,917)
and 2.13% on confirmation (44,491,389 → 43,545,213), within the revised
1–2.2% forecast. The warm block read 11,352 fewer bytes and wrote 5,676 fewer.

We rejected two filter variants. A non-aliasing function boundary retained
the state transfers, raised the peak and cost 0.03% more. The first local
version saved 2.08% on selection but changed Cello Fifths on confirmation.
With `std::min`, the compiler moved the cutoff scales into the thresholds.
The original conditional clamp restored the two ARM minima at 0.158. In a
512-block control sweep the rejected build changed the right coefficient
by one float step and 18 output bytes in the first block. The final build
matched throughout. Keep this low-cutoff check: Swell Strings alone missed it.

## The one-time delay clear

**Ensemble reset** (`eaebc55`) still clears all 4,096 bytes per lane and resets
the write position immediately. Groups of 16 samples cut loop trips from
1,024 to 64. Memory traffic did not change. The clear saved only 5,568
instructions over the entire three-voice Swell Strings performance, but all
of them came out of its first block. With eight voices it saved 14,848.

The separate contract required at least 1% off both maxima **on each case**
against the preceding FM build, with no slower blocks. The reset alone saved
2.16–2.22%, within its 1.5–2.4% forecast. Each cell shows render / including
callbacks. The final column includes the subsequent filter change.

| Test | Before reset | Reset alone | Final |
|---|---:|---:|---:|
| Selection: Bright Coupler, 8 cold | 679,460 / 682,088 | 664,612 / 667,240 | 651,060 / 653,688 |
| Selection: Cinema Ninth, 3 switching | 250,834 / 251,665 | 245,266 / 246,097 | 240,184 / 241,015 |
| Confirmation: Vibrato Strings, 8 switching | 684,168 / 686,384 | 669,320 / 671,536 | 655,768 / 657,984 |
| Confirmation: Sustain Pedal, 3 cold | 251,161 / 251,794 | 245,593 / 246,226 | 240,511 / 241,144 |

## Five passes combined

This pass improved **12 of 72 presets**. Across 10,648 blocks, 1,596 used
fewer instructions and 9,052 were unchanged. The mean reduction, weighting
all presets equally, was 0.65%.

Against the [original per-model baseline](trash-models-report.md) (`b71b8a7`),
**44 of 72 presets** improved. Of 10,648 blocks, 4,739 used fewer instructions,
5,909 were unchanged and none used more. The mean reduction was **3.22%**.
This pass improved already-faster blocks, so the count did not increase.
These are direct comparisons, not sums of percentages. They exclude earlier
shared voice changes. Seventeen of 36 trials qualified across 15 models.

| Model | Selection saved | Confirmation saved |
|---|---:|---:|
| Waveshaper | 1.22% | 1.22% |
| 2-Op FM | 1.35% | 1.34% |
| Formant | 2.09% | 2.31% |
| Additive | 3.72% | 3.72% |
| Chords | 4.20% | 7.78% |
| Speech | 14.29% | 5.47% |
| Swarm | 2.28% | 2.28% |
| Inharm String | 2.33% | 2.32% |
| Bass Drum | 4.52% | 4.51% |
| VA + Filter | 1.79% | 1.78% |
| Phase Distortion | 1.69% | 1.69% |
| 6-Op FM 1 | 10.59% | 9.66% |
| 6-Op FM 2 | 9.41% | 11.04% |
| 6-Op FM 3 | 9.97% | 10.06% |
| String Machine | 9.55% | 9.52% |

## Checks and limits

Two identical baseline runs gave zero spread. Each retained change cleared
that spread and its 1% threshold with one measured run per image per set.
The GCC 10.3 rebuild matched both the retained ELF and packed file byte for
byte. Replays of the starting and final images reproduced the archived results.

- All 89 cases (33 selection, 27 holdout, 29 regression) matched stereo lanes,
  mix, activity, graphs and events. No regressions or higher peaks. Each
  retained build passed the 89 cases without counters, switch tests and
  native checks, including all 28 modulation routes.
- All 56 short preset comparisons (14 per model, 34 blocks each) matched
  the archived audio without higher peaks.
- Direct packed tests matched 3,072 FM calls across eight operator variants,
  including shared input/output buffers, and 2,048 String Machine blocks.
  Both channels, saved state and scratch matched, including 19 resets with
  deliberately dirty memory.
- Packed size fell from 274,904 to 274,888 bytes. Arena use stayed at
  425,376 bytes for three voices and 571,136 for eight. Maximum stack stayed
  at 860 bytes (limit 1,024). Creation stayed at 86,221 instructions per
  voice. No new file access or audio allocations. Only the expected 230
  optional-file setup probes ran.
- ID 700, 82 parameters, macros, 384 presets and four default/eight maximum
  voices remain unchanged.

Packed SHA-256:

- Before: `a6a3cb294b2c7a57f58685945437369484eeed9431ab79d991c9bac9b4915e65`
- After: `fcd8f1ccb2a15a2ca752a738cb628a220daba15b76a240adcfa6869e3a7363b7`

Five trials: three kept, two rejected. Not selected: 0. No inconclusive,
censored, deferred, timed-out or errored trials. Active time was 45m 06s,
including the final replay. Elapsed time was 58m 45s including waits.
No paid workers, services or judges ($0 direct experiment cost).
All three approved leads were measured. Nothing pushed or installed.

In the Tracker profiler checkout at `ff6f171`, see
`.context/compound-engineering/ce-optimize/trash-models/window-5/experiment-log.yaml`
and `build/perf/trash-models/fifth/` for `window5.json`, `cumulative5.json`,
`end5-stack.json`, direct tests and the peak contract. The preceding
attribution study is in `build/perf/trash-peaks/report.md`.
