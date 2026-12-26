# TRASH: fourth per-model pass

All four remaining models cleared the 1% threshold on selection and on
independent confirmation. Every block of their 12 preset performances used
fewer instructions. The highest three-voice and eight-voice peaks did not
change this pass. The packed file grew by 132 bytes.

## Four changes

The table compares the [third pass](trash-models-round-3.md) build
(`464f16e`, code at `b930357`) with `8cc7ed2` after the four changes.
Selection measures one full performance. Confirmation sums two different,
reserved performances of that model. Counts are emulated ARM instructions
from packed images, not cycles, CPU percentages or device playback tests.

| Model | Selection before → after | Saved | Confirmation before → after | Saved |
|---|---:|---:|---:|---:|
| Waveshaper | 14,825,473 → 14,644,021 | 181,452 (1.22%) | 29,692,608 → 29,329,732 | 362,876 (1.22%) |
| 2-Op FM | 17,932,497 → 17,689,809 | 242,688 (1.35%) | 36,267,312 → 35,781,936 | 485,376 (1.34%) |
| Swarm | 19,450,565 → 19,006,277 | 444,288 (2.28%) | 38,932,546 → 38,044,390 | 888,156 (2.28%) |
| VA + Filter | 16,335,702 → 16,043,862 | 291,840 (1.79%) | 32,743,349 → 32,159,669 | 583,680 (1.78%) |

- **Swarm** (`a1b46e1`, forecast 2–4%): group four samples per loop for
  the eight additive sines. Each sample still depends on the previous one.
  Saw Rip's peak fell from 212,231 to 207,423. The warm block read 988 more
  bytes and wrote 104 fewer. This change added 212 packed bytes.
- **2-Op FM** (`f89e67b`, forecast about 1%): hold the feedback sample
  locally, with one read and one write per render instead of stores at
  every oversampling step. Both four-step filter paths remain active.
  Metal Pad's peak fell from 195,117 to 192,510. The warm block read 2,904
  fewer bytes and wrote 7,788 fewer.
- **Waveshaper** (`c7bc0c4`, forecast 1.05–1.3%): the auxiliary oscillator
  always uses half width. Use the triangle path and skip the unused width
  clamp. The variable slope and external FM paths still clamp as before.
  Folded Lead's peak fell from 161,606 to 159,657. Traffic was unchanged.
- **VA + Filter** (`8cc7ed2`, forecast 1–3%): keep each filter's five
  values local and write them back once. The first stage also outputs
  high-pass, so the original ARM code multiplied the error by h first.
  Only the second stage multiplied g by h first. Both retain that order
  and the two separate feedback operations. Acid Bass's peak fell from
  178,179 to 175,044. The warm block read 3,036 fewer bytes and wrote
  14,652 fewer. Stack use on this preset fell from 628 to 620 bytes.

Three trials stayed out. Computing the positive FM depth once per sample
changed Metal Pad's audio, cost 0.17% more and raised its peak. Marking VA
filter buffers as non-aliasing produced identical packed bytes (0.00%).
The fixed Waveshaper triangle alone saved 0.79%, below threshold. None of
the three went to confirmation.

## Combined results

This pass improved **12 of 72 presets**. Across 10,648 measured blocks,
1,211 used fewer instructions, 9,437 were unchanged and none used more.
The equally weighted mean reduction across the 72 presets was 0.28%.

Across all four passes, **44 of 72 presets** improved. Of 10,648 blocks,
4,739 were faster, 5,909 were unchanged and none were slower. The mean
reduction was **2.62%**. Fourteen of 31 trials qualified, covering 15
models. The table compares the [original per-model baseline](trash-models-report.md)
(`b71b8a7`) directly with the final replay. It excludes earlier shared voice
savings and does not add percentages from successive passes.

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
| 6-Op FM 1 | 6.01% | 6.10% |
| 6-Op FM 2 | 6.11% | 5.95% |
| 6-Op FM 3 | 6.12% | 5.50% |
| String Machine | 7.55% | 7.53% |

The highest three-voice preset peak fell 5.27% across all passes, from
272,610 to 258,255. Clavinet (6-Op FM 2) still sets that peak. The higher
eight-voice peak fell 7.01%, from 740,200 to 688,280.

| Measurement | Before this pass | After |
|---|---:|---:|
| Three-voice peak including callbacks | 258,582 | 258,582 |
| Higher eight-voice peak including callbacks | 697,072 | 697,072 |
| Other eight-voice peak | 573,272 | 573,272 |
| Other eight-voice peak including callbacks | 581,483 | 581,483 |
| Packed bytes | 274,772 | 274,904 |
| Three-voice arena bytes | 425,248 | 425,376 |
| Eight-voice arena bytes | 571,008 | 571,136 |
| Maximum stack bytes (limit 1,024) | 860 | 860 |

## Verification and stopping point

Two original baseline runs had zero spread. All reported model gains
cleared that spread and the 1% threshold in measured comparisons with
one run per image per set. The combined build reproduced each individual
gain. The GNU Arm Embedded 10.3 rebuild matched the retained ELF and packed
image byte for byte. Both starting and final replays reproduced their
archived counts and outputs.

- All 89 cases (33 selection, 27 holdout, 29 regression) matched the
  individual stereo lanes, mix, activity, graphs and events. No regression
  or higher render or callback-inclusive peak. Each retained build passed
  89 counter-free replays, model switches and native checks including 28/28
  modulation routes.
- All 56 short comparisons (14 non-reserved presets per model, 34 blocks
  each) matched the archived audio without higher peaks.
- A separate packed sweep compared 2,048 blocks each for 2-Op FM,
  Waveshaper and VA + Filter. Both raw outputs and every byte of engine
  state matched after each call, including control boundaries and resets.
- Native checks matched 2,400 sine blocks across three modes and lengths
  1–25, 2,400 FM blocks crossing feedback zero and 4,096 triangle blocks
  including frequency limits.
- Voice creation stayed at 86,221 instructions per voice. No real-time
  allocation or new file access. Only the 230 expected setup probes ran.
  ID 700, 82 parameters, 384 presets and four default/eight maximum voices
  remain unchanged.

Packed SHA-256:

- Before: `e6a602ff019889303d71847b20c604fda24dec6e81150efd921b9db0be8ed78b`
- After: `a6a3cb294b2c7a57f58685945437369484eeed9431ab79d991c9bac9b4915e65`

Seven trials: four kept, one rejected, two inconclusive. Not selected: 0.
No deferred, censored, timed-out or errored trials. Active time was 48m 14s
including the final replay. Elapsed time was 91m 27s including waits. No
paid services or judges ($0 direct experiment cost). Nothing pushed or
installed.

The original list of leads is exhausted. Further savings are unknown.
For a new peak-focused investigation, profile the current Clavinet and
eight-voice peaks first. Confirm playback on the Tracker+ before drawing
conclusions about hardware headroom.

In the Tracker profiler checkout at `ff6f171`, see
`.context/compound-engineering/ce-optimize/trash-models/window-4/experiment-log.yaml`
and `build/perf/trash-models/fourth/` for `window4.json`, `cumulative4.json`,
`direct.json` and `FINAL.sha256`.
