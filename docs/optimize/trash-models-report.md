# TRASH: per-model render work

This report covers the first pass. See [the second pass](trash-models-round-2.md)
for the next four changes, [the third pass](trash-models-round-3.md)
for Formant and String Machine, [the fourth pass](trash-models-round-4.md)
for four more models, and [the fifth pass](trash-models-round-5.md)
for six-operator FM and String Machine peaks. [The sixth pass](trash-models-round-6.md)
covers five further changes. [The seventh pass](trash-models-round-7.md)
covers Additive, Inharm String, Bass Drum and Hi-Hat. [The eighth pass](trash-models-round-8.md)
covers Chords, Inharm String and Additive. [The ninth pass](trash-models-round-9.md)
covers Swarm, String Machine and Chiptune. [The tenth pass](trash-models-round-10.md)
covers Wavetable, Inharm String, VA + Filter and Chiptune.
[The eleventh pass](trash-models-round-11.md) covers Formant, Chords,
Swarm, Snare Drum and String Machine. [The twelfth pass](trash-models-round-12.md)
covers Speech, Hi-Hat and Wavetable. [The thirteenth pass](trash-models-round-13.md)
covers Hi-Hat, Waveshaper and Formant. [The fourteenth pass](trash-models-round-14.md)
covers Snare Drum, Waveshaper, Inharm String, Swarm and Chiptune.
[The fifteenth pass](trash-models-round-15.md) covers String Machine,
Hi-Hat, Inharm String and Additive. [The sixteenth pass](trash-models-round-16.md)
covers Swarm, the reverted Speech change and the results of all 100 trials.

The four retained changes reduced work on **20 of 72 presets**. The other 52
were unchanged. Of 10,648 measured blocks, 2,261 used fewer instructions,
8,387 used the same number, and none used more. These are emulated ARM
instructions, not cycle counts or a claim about Tracker playback.

## Results against the starting image

Each row compares the original packed build at `b71b8a7` with the combined
build at `493a0f5`. Counts cover the full three-voice performance, including
attack, live M6 movement, bend, a chord change, output changes and release.
Each callback renders 128 stereo frames. Selection uses one preset per model;
confirmation sums two different presets per model. Slow attacks keep their
longer performances, so the columns have different lengths.

| Model | Selection before → after | Reduction | Confirmation before → after | Reduction |
|---|---:|---:|---:|---:|
| 6-Op FM 1 | 21,829,283 → 20,518,085 | 6.01% | 42,915,573 → 40,299,294 | 6.10% |
| 6-Op FM 2 | 21,401,111 → 20,092,970 | 6.11% | 44,008,644 → 41,389,308 | 5.95% |
| 6-Op FM 3 | 21,376,530 → 20,068,392 | 6.12% | 142,344,632 → 134,509,013 | 5.50% |
| String Machine | 23,994,053 → 22,510,277 | 6.18% | 48,127,485 → 45,159,933 | 6.17% |
| Speech | 10,957,968 → 9,391,830 | 14.29% | 28,626,645 → 27,061,227 | 5.47% |
| Additive | 23,609,016 → 22,730,424 | 3.72% | 47,204,746 → 45,447,562 | 3.72% |

**Chords** benefited from the String Machine change, but was not a separate
qualifying win. Stab Chords saved 0.22%, Dub Chord 9.12% and Metro Ninth 4.21%.
The presets spend different amounts of time on the shared string oscillator.
Across all 72 presets, including the 17 models with unchanged totals, the
unweighted mean reduction was 1.75%. This is not a typical song workload.

The highest three-voice preset peak stayed at **272,610** instructions
(273,243 including callbacks), on Inharm String / Palm Mute. The higher
of the two eight-voice controls fell **5.74%, from 740,200 to 697,696**
(748,992 to 706,488 including callbacks). The other stayed at 573,272.

## What changed

Each change was tested against its immediate parent. The incremental gains
match the relevant rows above because later edits left those cases unchanged.

- `750f10b` (forecast 4–7%): the two FM carry transfers use word copies for
  the fixed 12-frame path. The allocator already provides separate buffers.
  The fallback, two-voice stagger and first-use history at scratch offset
  384 are unchanged. Each probed block read and wrote 528 fewer bytes.
- `70f0880` (4–6%): read the registration directly unless a high note needs
  a shift. The gain slightly exceeded the forecast. Swell Strings read
  5,016 fewer bytes and wrote 4,884 fewer per probed block. A separate native
  comparison matched 2,048 blocks across shifts 0, 2, 4, 6 and the cutoff.
- `abe5a73` (5–12% when LPC is active): initialize the two carry samples
  directly. This removed the copy call and its setup. Code Reader and Speak
  Sequence beat the forecast at 14.29% and 14.47%; Lip Pop did not use this
  path and was unchanged. The clock, BLEP and bank-switch code did not change.
- `493a0f5` (2–5%): use the single-precision absolute-value intrinsic twice
  per harmonic, with no global compiler change. The packed loop uses
  `vabs.f32`. Drawbar Pulse read 1,056 fewer bytes and wrote 132 more per
  probed block. Peak stack use rose from 852 to 860 bytes (limit 1,024).
  Transfer probes cover blocks 0 and 1, not an entire song.

**Rejected:** inlining five absolute values in Wave Terrain saved 8.50% on
Polar Crossing, but changed the mixed stereo output and the individual
digests of voices 5 and 6 in the eight-voice switching test. No confirmation
was run for that candidate. It is not in the retained image.

## Verification and limits

Two unchanged baseline runs agreed exactly. The decision required at least
1% fewer instructions on both sets for each target model, measured once per
version after establishing zero spread. All 17 negative controls were rejected.
The 89 cases cover 72 presets and 17 controls. They require exact individual
stereo lanes, mix, activity, graphs and live events. No case can raise its
render or callback-inclusive peak, or move cost into other callbacks.
The bank check covers all 384 presets. ID 700, 82 parameters, the four/eight
voice limits and all presets remain unchanged.

The packed file remains 274,852 bytes. The measured three- and eight-voice
arenas remain 425,344 and 571,104 bytes; creation remains 92,521 instructions
per voice. No real-time allocations or new file access occurred. The expected
230 optional-file probes are setup only. Native checks, Speech switch tests
and all 89 counter-free replays passed on the retained build.

Two diagnostic runs needed a retry. The first traffic probe counted only
the last lane; summing all lanes reproduced the original baseline. Editing
a running shell script caused duplicate collection after the string test.
A clean rebuild and full rerun reproduced all three raw traces byte for byte.
Neither retry counted as a synth trial.

For the final comparison, a clean rebuild reproduced the retained ELF and
packed image byte for byte. Fresh runs of both the original and final images
matched all three archived sets exactly, including work counts. The six
target models cleared 1% on both comparisons. There were no regressions.
The host checks used `make check`. The local measurement entry point is
`bench.py` beside the ledger. It uses the unchanged shared-voice scorer,
with `MODEL=01` through `24` to choose the target, and `selection` or
`confirmation` to choose the workload.

Packed SHA-256 (GNU Arm Embedded 10.3):

- Before: `ba11c054347c8501a3289475ca263848129a46def580c8d96d438987c705538d`
- After: `ed4e1daffe4112a1e5a9c4ef19ef49590ea9d9de6a17a2d69f49240b824bae50`

## Stopping point

Five trials: four kept, one failed audio equivalence. None unselected,
inconclusive, censored, deferred for dependencies, timed out or unmeasured.
The time left after slot contention could not cover another complete trial
and final verification. No model reached the two-consecutive-miss stop.
There are 18 untried leads, including Bass Drum, Phase Distortion and shared
gate processing. For peak work, start with Inharm String reset and distinguish
its first block from sustained work. For Wave Terrain, isolate the five sites
and reproduce the switched eight-voice failure before trying another change.

The trials and final replay used 46m 41s of active budget. Including waits
for the shared build slot, the run took 1h 54m 40s. No paid workers, judges
or services were used ($0 direct experiment cost). This was a local run only:
no installation, push or hardware test. The local ledger is `.context/compound-engineering/ce-optimize/trash-models/experiment-log.yaml`
and the measurement records are in `build/perf/trash-models/` in the Tracker
profiler checkout at `ff6f171`.
