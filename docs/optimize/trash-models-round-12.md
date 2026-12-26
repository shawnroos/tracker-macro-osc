# TRASH: twelfth pass, Speech, Hi-Hat and Wavetable

**Speech saved 7.89% on Code Reader and 2.74% across the two reserved
performances.** Speak Sequence accounted for all 742,281 instructions
saved in that pair. Lip Pop cost exactly the same. Hi-Hat and Wavetable
improved on all three performances each.

**8 of 72** presets improved and 64 stayed the same. The mean reduction
was **0.37%**, weighting each preset equally. Of 10,648 blocks, 786 improved,
9,862 stayed the same and none got slower.

These counts measure ARM instructions executed by packed images in the
emulator. They do not measure cycles, device CPU use or playback reliability.

## Results against the eleventh pass

The independent replay compared the [eleventh build](trash-models-round-11.md)
(v077, DSP `bf1bd07`, documentation `51fe994`) with v081 (`19a3ff7`).
Each model had to save at least 1% on its selection preset and at least
1% on the total of its two reserved performances. No individual block
could get slower. The earlier 3% goal was advisory. Only Speech on
selection exceeded it in this pass.

| Model | Selection before → after | Saved | Confirmation before → after | Saved |
|---|---:|---:|---:|---:|
| Wavetable | 18,025,365 → 17,804,181 | 221,184 (1.23%) | 36,183,261 → 35,740,893 | 442,368 (1.22%) |
| Speech | 9,391,830 → 8,651,055 | 740,775 (7.89%) | 27,061,227 → 26,318,946 | 742,281 (2.74%) |
| Hi-Hat | 19,394,673 → 18,929,687 | 464,986 (2.40%) | 38,833,578 → 37,904,983 | 928,595 (2.39%) |

## Changes and trade-offs

The profile reproduced the instruction totals, peak costs and peak positions
of all 24 v077 selection presets and the matrix. The forecasts refer to
v077. The selection traces for Shaker and Pixel Crush still matched v077
when their trials began, apart from resource use. Each trial's measured
saving also matched the integrated result above. Traffic changes are bytes
read and written in a sampled warm block. Stack sizes are in bytes.

| Trial and selection preset | Forecast | Measured | Render peak | Read / write change | Stack |
|---|---:|---:|---:|---:|---:|
| v079 vs v077, Code Reader | 2–4% | 7.89% | 105,504 → 97,626 | −9,912 / −6,864 | 752 → 776 |
| v080 vs v079, Shaker | 1.1–1.9% | 2.40% | 209,216 → 204,209 | +132 / +396 | 680 → 680 |
| v081 vs v080, Pixel Crush | 1–1.45% | 1.23% | 199,173 → 196,797 | −1,452 / −1,584 | 624 → 620 |

**Speech, v079 (`ef05f9a`), exceeded the forecast.** The LPC loop now
keeps the clock, current levels and both correction histories local until
the block ends. It rounds each correction before adding the next level.
The peak for Speak Sequence fell from 102,363 to 94,452. The separate
Speech to FM and back test stayed at 166,554 including callbacks.

**Hi-Hat, v080 (`ec4a818`), exceeded the forecast.** Shaker ran 110,592
ring products and cleared 36,864 samples. The code now clears full
buffers at a fixed length and mixes 12 samples in three ordered groups
of four. Other lengths use the general loop. This cost 336 bytes of
packed code and increased memory traffic, but the separate switch peak
fell from 208,471 to 203,461 including callbacks.

**Wavetable, v081 (`19a3ff7`), met the forecast.** Only phase moves into
a local variable. The loop counts down to zero and uses a minimum
instruction for the cutoff. The three position filters and differentiator
still use their original state. Each preset saved 221,184 instructions.
The separate switch peak fell from 200,715 to 198,339 including callbacks.

## What fell short

**Additive, v078, inconclusive.** The 1–1.3% forecast came from v069.
Drawbar Pulse still had the same selection trace on v077. Carrying phase
locally and counting down all three banks saved 153,600 instructions
(21,163,704 → 21,010,104, or 0.73%). The phase transfers and tests went
away, but stack traffic limited the gain. The peak fell from 229,305 to
227,655 and stack use from 852 to 844 bytes. The selection output matched,
but the gain missed 1%, so the change was reverted without using the
reserved performances.

## Peak costs

A combined peak counts only the callbacks and render work in the same
block. Dust Bells still sets the three-voice render maximum and the
regression matrix sets the combined maximum. Clavinet remains the most
expensive of the eight-note performances below.

| Standard test | Render before → after | Including callbacks before → after |
|---|---:|---:|
| Three voices, all cases | 243,615 → 243,615 (0.00%) | 250,536 → 250,536 (0.00%) |
| Three voices, presets | 243,615 → 243,615 (0.00%) | 244,248 → 244,248 (0.00%) |
| Three voices, selection matrix | 230,044 → 230,044 (0.00%) | 250,501 → 250,501 (0.00%) |
| Three voices, switch to String Machine | 223,057 → 223,057 (0.00%) | 226,354 → 226,354 (0.00%) |
| Eight voices, switch to String Machine | 606,729 → 606,729 (0.00%) | 615,521 → 615,521 (0.00%) |
| Eight voices, other switch | 559,733 → 557,080 (0.47%) | 567,948 → 565,318 (0.46%) |

Each of the eight additional performances used eight independent voices. Of
768 blocks, 288 improved and 480 stayed the same. None regressed.

| Eight-note preset | Render before → after | Including callbacks before → after |
|---|---:|---:|
| Drawbar Pulse | 611,480 → 611,480 (0.00%) | 613,092 → 613,092 (0.00%) |
| Pixel Crush | 531,128 → 524,792 (1.19%) | 533,756 → 527,420 (1.19%) |
| Code Reader | 282,638 → 261,630 (7.43%) | 286,055 → 265,031 (7.35%) |
| Crackle Pad | 643,845 → 643,845 (0.00%) | 646,473 → 646,473 (0.00%) |
| Hammer On | 614,519 → 614,519 (0.00%) | 617,147 → 617,147 (0.00%) |
| Shaker | 561,014 → 547,707 (2.37%) | 564,767 → 551,458 (2.36%) |
| Swell Strings | 591,338 → 591,338 (0.00%) | 593,966 → 593,966 (0.00%) |
| Clavinet | 645,186 → 645,186 (0.00%) | 646,798 → 646,798 (0.00%) |

## Twelve passes combined

Against the original per-model baseline (`b71b8a7`), 44 changes qualified
across 20 models in 81 trials. This measures the full difference between
images, excluding the earlier shared voice work.

**59 of 72** presets improved and 13 stayed the same. The mean reduction
was **5.88%**, weighting each preset equally. Of 10,648 blocks, 6,466 improved,
4,182 stayed the same and none got slower.

| Model | Selection saved | Confirmation saved | Selection original → final (saved) | Confirmation original → final (saved) |
|---|---:|---:|---:|---:|
| Waveshaper | 1.22% | 1.22% | 14,825,473 → 14,644,021 (181,452) | 29,692,608 → 29,329,732 (362,876) |
| 2-Op FM | 1.35% | 1.34% | 17,932,497 → 17,689,809 (242,688) | 36,267,312 → 35,781,936 (485,376) |
| Formant | 3.69% | 3.96% | 19,180,540 → 18,473,199 (707,341) | 37,312,685 → 35,836,483 (1,476,202) |
| Additive | 10.36% | 10.36% | 23,609,016 → 21,163,704 (2,445,312) | 47,204,746 → 42,314,122 (4,890,624) |
| Wavetable | 5.70% | 5.68% | 18,879,381 → 17,804,181 (1,075,200) | 37,891,293 → 35,740,893 (2,150,400) |
| Chords | 8.76% | 10.56% | 21,463,766 → 19,584,284 (1,879,482) | 42,370,891 → 37,897,843 (4,473,048) |
| Speech | 21.05% | 8.06% | 10,957,968 → 8,651,055 (2,306,913) | 28,626,645 → 26,318,946 (2,307,699) |
| Swarm | 7.35% | 7.34% | 19,450,565 → 18,021,403 (1,429,162) | 38,932,546 → 36,074,624 (2,857,922) |
| Inharm String | 9.82% | 10.80% | 20,628,481 → 18,602,543 (2,025,938) | 41,359,323 → 36,893,057 (4,466,266) |
| Bass Drum | 7.60% | 7.43% | 18,417,945 → 17,018,768 (1,399,177) | 36,909,722 → 34,165,868 (2,743,854) |
| Snare Drum | 4.84% | 4.90% | 19,094,942 → 18,170,196 (924,746) | 38,037,722 → 36,173,420 (1,864,302) |
| Hi-Hat | 4.72% | 4.71% | 19,867,736 → 18,929,687 (938,049) | 39,779,816 → 37,904,983 (1,874,833) |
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
per side on each set cleared that spread and the 1% threshold for each
retained model. The fresh GCC 10.3 build matched the retained ELF and
packed file byte for byte. Both images reproduced all 89 archived cases:
33 selection, 27 holdout and 29 regression. The regression list is empty.

- The individual stereo lanes, mixed audio, graph, activity, events and
  callback work matched. Render and combined peaks never increased.
  Each retained build passed counter-free replay, memory instrumentation,
  model switches and native checks, including 28 modulation routes.
- All 42 short presets (14 per model, 34 blocks each) matched archived
  sound with no higher peaks. The final direct comparison covered 6,144
  blocks and 24 resets. Both outputs, state, random sequence and scratch
  matched. All 256 Wavetable factory addresses were checked.
- For Speech, the probe validated the addresses and contents of all five
  ROM banks before normalizing the three verified addresses. The control
  matched across v069 and v077 despite different addresses. Corrupting
  any one of the pointers at offsets 376, 396 or 400 failed the check.
  The scratch area shared with FM was compared byte for byte.
- Packed size: 276,064 → 276,336 bytes. Arena: 426,560 → 426,816 for
  three voices and 572,320 → 572,576 for eight. Standard maximum stack
  stayed at 852 bytes (limit 1,024). Creation stayed at 86,221 instructions
  per voice. No audio allocations or new file access. Setup made only
  the expected 230 optional file probes.
- ID 700, 82 parameters, macros, 384 presets and four default/eight maximum
  voices are unchanged.

Packed SHA-256:

- Before: `422bd6c3a79bf293159a961d5e52db01550a020c9ecaea36de95a315266c1376`
- After: `4fcb3925f2af781bba075b18479c704ae0b689ddfdd1495833a450a1f8ee16f5`

## Stopping point

Four trials: three kept, one inconclusive. No correctness rejections,
censored trials, dependency deferrals, errors or timeouts.
Active time including confirmation: 36m 47s.
Elapsed through replay: 97m 33s. Direct experiment cost: $0.
No paid workers, services or judges. Nothing pushed or installed.

Not selected: 2. The previous build waited 680 seconds for the shared
slot and machine load. With the slot occupied, another trial and the
independent replay would need an estimated 2,830 seconds, including two
such waits. Only 2,424 seconds remained when the replay was queued.

- `hat-noise`: keep Hi-Hat's noise clocks, held samples and envelopes
  local. A fresh v080 replay of Shaker still showed 36,864 clock loads
  and stores on each side. The v081 selection trace matched. Forecast:
  1–1.6% against v081.
- `shape-edges`: keep phase and edge flags local for the Waveshaper
  ramps. Folded Lead still had the same selection trace as v077, where
  six transfer sites ran 36,864 times each. Forecast: 1–1.4% against v077.

In the Tracker profiler checkout at `ff6f171`, see
`.context/compound-engineering/ce-optimize/trash-models/window-12/experiment-log.yaml`
and `build/perf/trash-models/twelfth/` for the profiles, direct checks,
`window12.json`, `cumulative12.json` and `end12-stack.json`.
