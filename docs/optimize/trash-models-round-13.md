# TRASH: thirteenth pass, Hi-Hat, Waveshaper and Formant

**Hi-Hat saved 2.42%, Formant 2.28% and Waveshaper 1.12% on their
reserved performances.** All nine scored presets for these models improved.
The most expensive eight-note performance, Clavinet, stayed at 646,798
instructions on its busiest block including callbacks.

**9 of 72** presets improved and 63 stayed the same. The mean reduction
was **0.24%**, weighting each preset equally. Of 10,648 blocks, 923 improved,
9,725 stayed the same and none got slower.

The figures count ARM instructions executed in the emulator. They do not
measure hardware cycles, CPU use or playback reliability on a Tracker.

## Results against the twelfth pass

The independent replay compared the [twelfth build](trash-models-round-12.md)
(v081, DSP `19a3ff7`, documentation `fab2333`) with v087 (`31c3ce5`).
Each model had to save at least 1% on its selection preset and separately
on the sum of its two reserved performances. No individual block could
get slower. No retained change reached the advisory 3% goal this pass.

| Model | Selection before → after | Saved | Confirmation before → after | Saved |
|---|---:|---:|---:|---:|
| Waveshaper | 14,644,021 → 14,486,039 | 157,982 (1.08%) | 29,329,732 → 29,000,825 | 328,907 (1.12%) |
| Formant | 18,473,199 → 18,065,390 | 407,809 (2.21%) | 35,836,483 → 35,018,815 | 817,668 (2.28%) |
| Hi-Hat | 18,929,687 → 18,470,900 | 458,787 (2.42%) | 37,904,983 → 36,985,930 | 919,053 (2.42%) |

## Changes and trade-offs

The v081 profile reproduced totals, peaks and peak positions for all 24
selection presets and the matrix. Forecasts refer to v081 except for
Folded Lead, where the forecast came from v077. Its trace still matched
on v081 and v082, excluding resource use. Each standalone gain matched
the integrated comparison above. Traffic changes show bytes per sampled
warm block. Stack sizes are in bytes.

| Trial and selection preset | Forecast | Measured | Render peak | Read / write change | Stack |
|---|---:|---:|---:|---:|---:|
| v082 vs v081, Shaker | 1–1.6% | 2.42% | 204,209 → 199,292 | −9,760 / −5,956 | 680 |
| v083 vs v082, Folded Lead | 1–1.4% | 1.08% | 159,657 → 157,858 | −3,630 / −2,861 | 608 |
| v087 vs v083, Water Mouth | 1.2–1.8% | 2.21% | 206,661 → 202,255 | −512 / −528 | 652 |

**Hi-Hat, v082 (`39656b9`), exceeded the forecast.** Both noise sources
now keep their clock, held sample and envelope gain local for a block.
They still draw random numbers on the same samples and use the same
two-stage decay. The separate model-switch peak fell from 203,461 to
198,544 including callbacks.

**Waveshaper, v083 (`552af1c`), met the forecast.** The slope and triangle
oscillators keep phase and the edge flag local. The other oscillator
shapes keep the original path. The switch peak fell from 156,609 to
154,963 including callbacks. Direct checks covered Speech and Hi-Hat
as well because they use the same oscillator code.

**Formant, v087 (`31c3ce5`), exceeded the forecast.** The regular Grainlet
phase and the Z ramp are already in range. Only the extrapolated Grainlet
phase before a reset needs the extra wrap. The original packed loop
added bleed to the first table value and then fused the interpolation
step. The first trial lost that rounding. Restoring it explicitly at
`0xf08e` and `0xf092` matched 8,192 direct blocks across four seeds,
including the earlier failure. The switch peak fell from 189,300 to
184,893 including callbacks.

## What fell short

- **v084, Snare Drum, inconclusive** (forecast 1–1.55%). Local analog
  pulse and envelope history saved 117,216 of 18,170,196 instructions
  (0.65%) on March Roll. The render peak fell from 197,559 to 196,305.
  Static stack references in the analog routine rose from 13 to 27 and
  measured stack rose from 672 to 684 bytes. Selection output matched
  but the gain missed 1%. No reserved performance was used.
- **v085, Formant, rejected** (forecast 1.2–1.9%). All 89 standard cases
  matched, with gains of 1.36% and 1.41%. The direct probe found a
  different state byte at offset 52 on block 112, counting from zero.
  The packed loop rounded the interpolation product at `0xf0a4` and
  added it at `0xeeb0`, instead of the v083 fused step at `0xf098`.
- **v086, 2-Op FM, rejected** (forecast 2–4%). Choosing the feedback
  path once for four oversamples saved 3.26% on Metal Pad, but the
  individual voices and stereo mix changed. This was the second
  consecutive miss for 2-Op FM.
- **v088, VA + Filter, rejected** (forecast 1.1–1.8%). Local edge history
  for the two free-running oscillators saved 3.70% on Acid Bass but
  changed the voices and mix. Neither this nor v086 went to confirmation.

## Peak costs

A combined peak counts only callbacks and rendering from the same block.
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

Each of the eight additional performances used eight independent voices. Of
768 blocks, 288 improved and 480 stayed the same. None regressed.

| Eight-note preset | Render before → after | Including callbacks before → after |
|---|---:|---:|
| Folded Lead | 426,070 → 421,233 (1.14%) | 427,352 → 422,663 (1.10%) |
| Water Mouth | 555,538 → 543,858 (2.10%) | 555,562 → 543,882 (2.10%) |
| Drawbar Pulse | 611,480 → 611,480 (0.00%) | 613,092 → 613,092 (0.00%) |
| Crackle Pad | 643,845 → 643,845 (0.00%) | 646,473 → 646,473 (0.00%) |
| Hammer On | 614,519 → 614,519 (0.00%) | 617,147 → 617,147 (0.00%) |
| Shaker | 547,707 → 534,628 (2.39%) | 551,458 → 538,379 (2.37%) |
| Swell Strings | 591,338 → 591,338 (0.00%) | 593,966 → 593,966 (0.00%) |
| Clavinet | 645,186 → 645,186 (0.00%) | 646,798 → 646,798 (0.00%) |

## Thirteen passes combined

Against the original per-model baseline (`b71b8a7`), 47 changes qualified
across 20 models in 88 trials. This measures the difference between the
packed images, excluding the earlier shared voice work.

**59 of 72** presets improved and 13 stayed the same. The mean reduction
was **6.11%**, weighting each preset equally. Of 10,648 blocks, 6,466 improved,
4,182 stayed the same and none got slower.

| Model | Selection saved | Confirmation saved | Selection original → final (saved) | Confirmation original → final (saved) |
|---|---:|---:|---:|---:|
| Waveshaper | 2.29% | 2.33% | 14,825,473 → 14,486,039 (339,434) | 29,692,608 → 29,000,825 (691,783) |
| 2-Op FM | 1.35% | 1.34% | 17,932,497 → 17,689,809 (242,688) | 36,267,312 → 35,781,936 (485,376) |
| Formant | 5.81% | 6.15% | 19,180,540 → 18,065,390 (1,115,150) | 37,312,685 → 35,018,815 (2,293,870) |
| Additive | 10.36% | 10.36% | 23,609,016 → 21,163,704 (2,445,312) | 47,204,746 → 42,314,122 (4,890,624) |
| Wavetable | 5.70% | 5.68% | 18,879,381 → 17,804,181 (1,075,200) | 37,891,293 → 35,740,893 (2,150,400) |
| Chords | 8.76% | 10.56% | 21,463,766 → 19,584,284 (1,879,482) | 42,370,891 → 37,897,843 (4,473,048) |
| Speech | 21.05% | 8.06% | 10,957,968 → 8,651,055 (2,306,913) | 28,626,645 → 26,318,946 (2,307,699) |
| Swarm | 7.35% | 7.34% | 19,450,565 → 18,021,403 (1,429,162) | 38,932,546 → 36,074,624 (2,857,922) |
| Inharm String | 9.82% | 10.80% | 20,628,481 → 18,602,543 (2,025,938) | 41,359,323 → 36,893,057 (4,466,266) |
| Bass Drum | 7.60% | 7.43% | 18,417,945 → 17,018,768 (1,399,177) | 36,909,722 → 34,165,868 (2,743,854) |
| Snare Drum | 4.84% | 4.90% | 19,094,942 → 18,170,196 (924,746) | 38,037,722 → 36,173,420 (1,864,302) |
| Hi-Hat | 7.03% | 7.02% | 19,867,736 → 18,470,900 (1,396,836) | 39,779,816 → 36,985,930 (2,793,886) |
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
model. The fresh GCC 10.3 build matched the retained ELF and packed file
byte for byte. Both images reproduced the 33 selection, 27 holdout and
29 regression cases. The regression list is empty.

- Individual stereo lanes, mix, graph, activity, events and callback work
  matched. No render or combined peak increased. Retained builds passed
  counter-free replay, memory instrumentation, model switches and native
  checks, including 28 modulation routes.
- All 42 short presets (14 per changed model, 34 blocks each) matched
  archived audio with no peak increases. Final direct tests covered 14,336
  blocks and 56 resets: 8,192 blocks for Formant and 2,048 each for Hi-Hat,
  Waveshaper and the shared Speech path. Both outputs, state, scratch and
  random sequence matched. The Speech probe checked all five ROM banks.
- Packed size: 276,336 → 276,512 bytes. Arena: 426,816 → 427,008 at
  three voices and 572,576 → 572,768 at eight. Standard maximum stack
  stayed at 852 bytes (limit 1,024). Creation stayed at 86,221 instructions
  per voice. No audio allocations or new file access. Only the expected
  230 optional file probes ran during setup.
- ID 700, 82 parameters, macros, 384 presets and four default/eight maximum
  voices are unchanged.

Packed SHA-256:

- Before: `4fcb3925f2af781bba075b18479c704ae0b689ddfdd1495833a450a1f8ee16f5`
- After: `65a2f70bde04c7b51466cc7528c87f0911b0b8768106f159a9c69348a7e1cec4`

## Stopping point

Seven trials: three kept, three rejected and one inconclusive. No censored
trials, dependency deferrals, errors or timeouts. Active time including
confirmation: 47m 15s. Elapsed through replay: 75m 43s.
Direct experiment cost: $0. No paid workers, services or judges. Nothing
pushed or installed.

Not selected: 1. At the decision point, 1,469 active seconds remained.
The budget for another full trial and independent replay was 1,470 seconds.
The untested `snare-hold` change would combine v084's analog pulse work
with local synthetic phases and hold counter. The synthetic half still
used four phase transfers and a counter load per sample on March Roll.
The combined forecast is 1.1–1.65% against v081. This is not a plateau.

In the Tracker profiler checkout at `ff6f171`, see
`.context/compound-engineering/ce-optimize/trash-models/window-13/experiment-log.yaml`
and `build/perf/trash-models/thirteenth/` for the profile, direct checks,
`window13.json`, `cumulative13.json` and `end13-stack.json`.
