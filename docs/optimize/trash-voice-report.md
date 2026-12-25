# TRASH shared voice: decode once and route buffered samples in groups

The packed three-voice render index fell from 100 to **88.412** on the selection
set and to **88.674** on the independent set. These are reductions of 11.59%
and 11.33%, above the 3% goal. Every one of the 8,064 preset blocks across
72 presets took fewer ARM instructions. Both stereo channels matched bit for
bit on each voice and in the mix. Instruction counts are not cycles, device
CPU percentages or a playback guarantee.

| Measured work | 7a2f34e | 9886e0f |
|---|---:|---:|
| Selection mean instructions/block | 219,483 | 194,597 |
| Selection p95 | 283,056 | 257,910 |
| Selection peak | 296,773 | 269,929 |
| Selection peak including callbacks | 297,406 | 270,562 |
| Selection peak after the first block | 292,242 | 267,375 |
| Independent peak | 299,454 | 272,610 |
| Independent peak including callbacks | 300,087 | 273,243 |
| Regression set peak | 297,078 | 270,201 |
| Eight-voice control peak (selection) | 643,273 | 573,272 |
| Selection work excluding first blocks | 584,496,168 | 518,238,945 |

The index weights each of the 24 models equally. For each model, divide the
performance's total render work by its own original total, then average those
ratios. The mean in the table weights blocks equally instead.

## Experiments

Each trial started from the last verified best. Only changes that saved at
least 1% on selection and independent confirmation with all checks passing
could stay. Two unchanged runs produced the same score and raw traces (zero
spread), so each candidate needed one counted run per set.

| Trial | Expected saving | Selection | Independent | Decision |
|---|---:|---:|---:|---|
| Force stepped parameter reads inline, from 7a2f34e | 3–6% | 0.88% | Not run | Inconclusive; discarded |
| Decode settings per callback, from 7a2f34e | 5–9% | 9.37% | 9.15% | Kept, 851226e |
| Route contiguous FIFO runs, from 851226e | 1–2.5% | 2.44% | 2.39% | Kept, 9886e0f |
| Specialize full-level fades, from 9886e0f | Up to 1.4% | 0.570% | Not run | Rejected: higher peaks |
| Set fixed Plaits patch fields once per callback, from 9886e0f | 0.4–0.9% | 0.571% | Not run | Below 1%; discarded |

Inlining left the envelope builder and LFO accessor out of line. Instead,
the voice now reads fixed settings once per 128-sample callback. Broken VHS
and Swell Strings each went from 86,016 stepped reads to 8,064 in the second
trial. Both still ran 3,072 Plaits blocks. Removing the repeated shape setup
as well as the reads put the saving just above the forecast. Modulators,
trigger decisions and fade ramps still advance every 12 samples.

The third trial moved routing and cursor updates out of the sample loop.
Four or eight buffered frames can carry into the next callback. They use that
callback's gain and routing. Mix rounds both scaled channels before adding
them, as in the original ARM image. The result was inside the predicted range.

## Checks and trade-offs

- 33 selection, 27 confirmation and 29 regression cases: 9,377 blocks faster,
  1,271 unchanged, none slower. No case failed. Render and callback-inclusive
  peaks never rose. Other callback costs, reset and graph work matched.
- The 24 confirmation presets were excluded from both earlier sets. Each
  preset set contained 2,688 blocks. Tests included M6, pitch bend, live
  replacements, all output modes, rounding boundaries, independent Hit timing,
  active masks, release, sleep, wake and partial FIFO carry. For the final
  comparison we replayed the original and retained images once each on
  selection and confirmation. Both reproduced their archived traces exactly.
  We also replayed the retained image on all 29 regression cases.
- All 384 patch round trips, labels, metadata, ID 700 and four/eight voice limits
  matched. No real-time allocation or file access; only the 230 known optional
  setup probes. Creation stayed at 92,521 instructions per voice. All 20 negative
  controls were rejected. Counter-free playback matched all 60 selection and
  confirmation cases. Native `make check` passed, including all 28 routes,
  clocks, LPC frames and the Particle impulse and reset checks.
- Maximum measured stack rose from 700 to 852 bytes. Three-voice arena use
  fell from 425,728 to 425,344 bytes; eight voices from 571,488 to 571,104.
  Packed size fell from 275,404 to 274,852 bytes. On Broken VHS block 1,
  bytes read fell from 107,539 to 92,098 and bytes written from 72,598 to
  68,455. Modeled instruction-cache fills went from 1,374 to 524 to 829;
  the second change gave back part of the first change's improvement.
  Swell Strings block 1 went from 172,492 to 157,051 bytes read and 84,132
  to 79,989 written. These are two traffic samples, not whole-bank estimates.

## Stopping point and reproducibility

Five completed trials: two kept, two below the threshold and one rejected
for higher peaks. None unselected, censored, deferred, errored or timed out
during measurement. The first window took 1 h 51 min 20 s, including 90 min
waiting for the shared machine slot. The first continuation took 1 h 56 min
52 s, including 1 h 52 min 17 s waiting. The final window took 12 min 39 s,
including 80 s waiting and the final replay. Estimated incremental cost: $0.
No paid scoring, workers or judges.

The fourth trial skipped the ramp at unity gain and stopped checking for
silence at the first audible frame. It matched the audio but saved only
0.57% against the verified best. Of 33 selection cases, 26 had a higher
render peak. A further case, the stepped-control test, had a lower render
peak but a higher peak including callbacks (241,077 → 242,409). The
eight-voice render peak rose from 573,272 to 592,472. No part of that
change was kept.

The fifth trial moved fixed patch settings and base pitch out of the
12-sample loop. All 33 selection cases passed. Each model used fewer
instructions, but the index fell only from 88.412 to 87.906. The 0.571%
saving matched the forecast and missed the 1% threshold. We discarded the
change without using the independent set to select it. This was the
**second consecutive miss** against 9886e0f, so the search stopped.
No remaining shared change has a measured saving above the threshold.

- Baseline: `7a2f34e64324fc5ca9850474a24354e064e261cc`
- Final code: `9886e0fd5d28a681a40437ab5fa1e105db2dbec2`
- Packed SHA-256: `ba11c054347c8501a3289475ca263848129a46def580c8d96d438987c705538d`
- GNU Arm Embedded 10.3-2021.10, CE `24e7d40`, profiler `ff6f171`.
- Local profiler checkout: `Tracker/.worktrees/optimize/b3k-triad/`.
  Latest log: `.context/compound-engineering/ce-optimize/trash-voice/continuation-2/experiment-log.yaml`.
  Raw traces, decisions, profiles and packed images: `build/perf/trash-voice/`.
  The final rebuild and replay are in `continuation-2/` under that directory.

A forced rebuild at 1ec2d1e reproduced the retained third trial's
packed image and ELF byte for byte. The native checks passed again.
