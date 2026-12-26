# TRASH: third per-model pass

Formant and String Machine used fewer instructions in all six of their
full preset performances. The larger eight-voice peak fell **1.35%**, from
697,696 to 688,280 instructions. The worst three-voice preset block stayed
at 258,255 (Clavinet, 6-Op FM 2). These are emulated ARM instruction counts
from packed images, not cycles, CPU percentages or hardware playback tests.

## What changed

The table compares the [second pass](trash-models-round-2.md) build
(`91d12e6`, code at `c4c51f2`) with `b930357`. Selection measures one full
performance. Confirmation sums two different, reserved performances per
model. Each change had to save at least 1% on both comparisons. Both
standalone gains held when the changes ran together.

| Model | Selection before → after | Saved | Confirmation before → after | Saved |
|---|---:|---:|---:|---:|
| Formant | 19,180,540 → 18,780,399 | 400,141 (2.09%) | 37,312,685 → 36,450,883 | 861,802 (2.31%) |
| String Machine | 22,510,277 → 22,181,573 | 328,704 (1.46%) | 45,159,933 → 44,502,525 | 657,408 (1.46%) |

- **Formant** (`307c547`, forecast 1–3%): the Grainlet and Z oscillators
  keep their own phases in local variables and write them back once per
  render. The reset comparisons and subsample interpolation are unchanged.
  Water Mouth's peak fell from 214,259 to 209,961. The next block after
  attack read 10,164 fewer bytes and wrote 10,204 fewer.
- **String Machine** (`b930357`, forecast about 1%): the ensemble reads
  amount and depth once per block. It still updates both oscillators and
  interpolates all six stereo delay taps every sample. Swell Strings' peak
  fell from 253,990 to 250,459. Both probed blocks read 5,808 fewer bytes
  with no change in writes.

This pass improved **6 of 72 presets**. Across 10,648 blocks, 608 were
faster, 10,040 were unchanged and none were slower. The mean reduction
across equally weighted presets was 0.15%. Ring Receiver now sets the
selection peak at 253,284, down from Swell Strings' 253,990.

## Across all three passes

Compared directly with the [original per-model baseline](trash-models-report.md)
(`b71b8a7`), **32 of 72 presets** improved. Of 10,648 blocks, 3,528 were
faster, 7,120 were unchanged and none were slower. The mean reduction was
**2.34%**. The higher eight-voice peak fell 7.01%, from 740,200 to 688,280.
String Machine's three presets had already improved in the first pass, so
only Formant adds new presets to the count this time.

The cumulative comparisons below use the sealed original traces and the
new final replay. They do not add percentages from successive trials.

| Model | Selection saved | Confirmation saved |
|---|---:|---:|
| Formant | 2.09% | 2.31% |
| Additive | 3.72% | 3.72% |
| Chords | 4.20% | 7.78% |
| Speech | 14.29% | 5.47% |
| Inharm String | 2.33% | 2.32% |
| Bass Drum | 4.52% | 4.51% |
| Phase Distortion | 1.69% | 1.69% |
| 6-Op FM 1 | 6.01% | 6.10% |
| 6-Op FM 2 | 6.11% | 5.95% |
| 6-Op FM 3 | 6.12% | 5.50% |
| String Machine | 7.55% | 7.53% |

## What stayed out

| Trial | Selection | Reason |
|---|---:|---|
| Modal, v014 / v015 | 1.53% / 1.50% less | Both changed Stone Block. Separating a fused product still left the additions in a different order. |
| Particle, v016 / v017 | 0.90% / 1.81% less | Reusing taps missed the threshold. The shared cursor change passed Crackle Pad but changed Swell Strings. |
| Filtered Noise, v018 | 0.00% | The gate buffer annotations produced the same packed bytes. |
| Wavetable, v019 | 7.13% more | Pixel Crush's peak rose from 208,347 to 222,801. Stack use grew by 100 bytes. |
| Virtual Analog, v021 / v022 | 10.26% / 0.46% less | The first changed Broken VHS, Acid Bass and seven controls. The second matched audio but raised Acid Bass's peak from 178,179 to 178,311. |
| Chiptune, v024 | 2.52% less | Chip Bass and the chip control changed. |

None of these nine trials went to confirmation. Modal, Particle and
Virtual Analog each reached the two-miss stop.

## Verification

Two identical original baseline runs had zero spread. One measured run per
image per set cleared that spread for each retained gain. Fresh replays of
this pass's starting and final images reproduced their archived counts and
outputs exactly. The forced GNU Arm Embedded 10.3 rebuild reproduced the
retained ELF and packed file byte for byte.

All 89 cases (33 selection, 27 holdout, 29 regression) matched individual
stereo lanes, mix, activity, graph and event data. No render or
callback-inclusive peak increased. No regressions. Each retained build
passed 89 counter-free checks, model switching and native tests, including
28/28 modulation routes. An additional 34-block check of 14 non-reserved
presets per changed model matched archived audio with no higher peaks on
all 28. Short checks supplement the full performances.

ID 700, 82 parameters, 384 presets and four default/eight maximum voices
are unchanged. The only file probes were the 230 optional setup probes.
No real-time allocation occurred. Voice creation stayed at 86,221
instructions per voice.

| Measurement | Before | After |
|---|---:|---:|
| Three-voice preset peak including callbacks | 258,582 | 258,582 |
| Higher eight-voice peak including callbacks | 706,488 | 697,072 |
| Other eight-voice peak | 573,272 | 573,272 |
| Other eight-voice peak including callbacks | 581,483 | 581,483 |
| Packed bytes | 274,788 | 274,772 |
| Three-voice arena bytes | 425,280 | 425,248 |
| Eight-voice arena bytes | 571,040 | 571,008 |
| Maximum stack bytes (limit 1,024) | 860 | 860 |

Packed SHA-256:

- Before: `09475fe8d53acb0176efcba6efedd9bc1482044d880fb9645e7082fcea283a6e`
- After: `e6a602ff019889303d71847b20c604fda24dec6e81150efd921b9db0be8ed78b`

## Stop and remaining work

Eleven trials: two kept, seven rejected (five audio failures and two peak
regressions), two inconclusive. Not selected: 0. No deferred, censored,
timed-out or errored trials. Active time was 48m 38s, including the final
9m 55s replay. Elapsed time was 58m 43s. The remaining active budget could
not cover a full trial plus final replay. No paid services or judges were
used ($0 direct experiment cost). Nothing was pushed or installed.

Four untried leads remain: Swarm, 2-Op FM, VA + Filter and Waveshaper.
Swarm has the highest selection peak of these four (Saw Rip, 212,231).
The potential saving is unknown. If the goal is the absolute three-voice
peak, none of the four currently sets it.

In the Tracker profiler checkout at `ff6f171`, the ledger snapshot is
`.context/compound-engineering/ce-optimize/trash-models/window-3/experiment-log.yaml`.
The paired results and manifest are in `build/perf/trash-models/third/`:
`window3.json`, `cumulative3.json` and `FINAL.sha256`.
