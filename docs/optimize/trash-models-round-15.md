# TRASH: fifteenth per-model pass

**All four changes qualified.** Hi-Hat saved the most on the reserved
performances (3.76%). Switching eight voices to String Machine now peaks
at 601,793 instructions including callbacks, down from 615,521. Clavinet
still sets the highest measured eight-note cost at 646,798.

**12 of 72** presets improved and 60 stayed the same. The mean reduction
was **0.48%**, weighting each preset equally. Of 10,648 blocks, 1,202 improved,
9,446 stayed the same and none got slower. The 72 preset performances
used 1,503,408,527 instructions, down 6,655,708 from 1,510,064,235.

These figures count ARM instructions in emulation. They do not measure
CPU use, hardware cycles or playback reliability on a Tracker.

## Results against the fourteenth pass

The independent replay compared [v093](trash-models-round-14.md)
(DSP `8bd23ee`, report `aa173cd`) with v098 (`ede639c`).
Each model had to save at least 1% on its selection performance and
separately on its two reserved performances combined. No block could get
slower. The 3% target was advisory.

| Model | Selection before → after | Saved | Confirmation before → after | Saved |
|---|---:|---:|---:|---:|
| Additive | 21,163,704 → 20,626,104 | 537,600 (2.54%) | 42,314,122 → 41,238,922 | 1,075,200 (2.54%) |
| Inharm String | 18,047,315 → 17,540,549 | 506,766 (2.81%) | 35,672,747 → 34,659,217 | 1,013,530 (2.84%) |
| Hi-Hat | 18,470,900 → 17,776,137 | 694,763 (3.76%) | 36,985,930 → 35,595,777 | 1,390,153 (3.76%) |
| String Machine | 19,696,677 → 19,217,445 | 479,232 (2.43%) | 39,523,124 → 38,564,660 | 958,464 (2.43%) |

## What changed

The v093 profile reproduced totals, peaks and peak positions for 24
selection presets and the matrix. The String Machine forecast used
v087. Swell Strings still matched on v093, apart from resource use.
The other forecasts use v093. Each trial ran against the most recent
retained image. Traffic shows bytes per sampled warm block. The render
peak and stack figures use the named selection preset.

| Trial | Forecast | Measured | Render peak | Switch with callbacks | Read / write change | Stack bytes |
|---|---:|---:|---:|---:|---:|---:|
| v095 vs v093, Swell Strings | 1.4–2.2% | 2.43% | 218,097 → 212,949 | 220,931 → 215,783 | −5,148 / −3,564 | 760 → 744 |
| v096 vs v095, Shaker | 1.5–2.6% | 3.76% | 199,292 → 191,834 | 198,544 → 191,086 | −10,362 / −9,084 | 680 → 676 |
| v097 vs v096, Hammer On | 1.8–2.8% | 2.81% | 224,633 → 219,209 | 243,465 → 238,020 | −13,068 / 0 | 684 |
| v098 vs v097, Drawbar Pulse | 1.15–1.9% | 2.54% | 229,305 → 223,530 | 226,674 → 220,899 | −264 / −1,584 | 852 → 832 |

**String Machine, v095 (`1a01e0e`).** The stereo delay lines sit 512 samples
apart in a 1,024-sample ring. Toggling bit 9 reuses each wrapped
address for the other channel. The first attempt, v094, changed the
sound. This version rounds the fast modulation product first, fuses the
slow term and adds 192 separately, as v093 did. Both channels retain
their own tap order. The Particle diffuser compiled to the same ARM
instructions. The saving exceeded the forecast.

**Hi-Hat, v096 (`abd467c`).** The three ring pairs used to load and store
their oscillator phases on every sample. The new loop keeps the square
and saw phases and edge flags local to each block. Both oscillators
keep their original pulse width ramps and edge corrections. Shaker
exceeded the forecast.

**Inharm String, v097 (`8a7be68`).** The excitation filter reads its
coefficients once per block instead of once per sample. It subtracts the
second filter state first, then uses two separate fused feedback terms.
The damping filter in the delay loop needs a different rounding order.
Hammer On finished just above the forecast, without extra stack space.

**Additive, v098 (`ede639c`).** Four of the organ's twelve gain slots
start at zero and never receive a nonzero target. A mask derived from
the registration skips their updates and additions. The loop still
computes each intermediate harmonic needed for the next one. Drawbar
Pulse beat the forecast and used 20 fewer stack bytes.

## Peak costs

A combined peak uses only callbacks and rendering in the same block.
Dust Bells still sets the three-voice render maximum. The regression
matrix sets the three-voice combined maximum.

| Standard test | Render before → after | Including callbacks before → after |
|---|---:|---:|
| Three voices, all cases | 243,615 → 243,615 (0.00%) | 250,536 → 250,536 (0.00%) |
| Three voices, presets | 243,615 → 243,615 (0.00%) | 244,248 → 244,248 (0.00%) |
| Three voices, selection matrix | 230,044 → 230,044 (0.00%) | 250,501 → 250,501 (0.00%) |
| Three voices, switch to String Machine | 223,057 → 217,909 (2.31%) | 226,354 → 221,206 (2.27%) |
| Eight voices, switch to String Machine | 606,729 → 593,001 (2.26%) | 615,521 → 601,793 (2.23%) |
| Eight voices, other switch | 557,080 → 557,080 (0.00%) | 565,318 → 565,318 (0.00%) |

Six additional performances used eight independent voices each. Of
576 blocks, 384 improved and 192 stayed the same. None regressed.

| Eight-note preset | Render before → after | Including callbacks before → after |
|---|---:|---:|
| Drawbar Pulse | 611,480 → 596,080 (2.52%) | 613,092 → 597,692 (2.51%) |
| Crackle Pad | 643,845 → 643,845 (0.00%) | 646,473 → 646,473 (0.00%) |
| Hammer On | 598,511 → 584,041 (2.42%) | 601,139 → 586,669 (2.41%) |
| Shaker | 534,628 → 514,814 (3.71%) | 538,379 → 518,556 (3.68%) |
| Swell Strings | 591,338 → 577,610 (2.32%) | 593,966 → 580,238 (2.31%) |
| Clavinet | 645,186 → 645,186 (0.00%) | 646,798 → 646,798 (0.00%) |

## Fifteen passes combined

Against the original per-model baseline (`b71b8a7`), 56 changes qualified
across 20 models in 98 trials. Another 30 failed a gate and 12 were
inconclusive. These results exclude the earlier shared voice work.

**59 of 72** presets improved and 13 stayed the same. The mean reduction
was **6.92%**, weighting each preset equally. Of 10,648 blocks, 6,466 improved,
4,182 stayed the same and none got slower.

Across the 72 preset performances, the total fell from 1,611,210,924 to
1,503,408,527 instructions, a saving of 107,802,397. The 24 holdout
presets averaged 6.41% less work. Their total fell from 531,930,499 to
500,470,767. These totals give long performances more weight than the
per-preset mean. Neither average determined which changes qualified.

| Model | Selection saved | Confirmation saved | Selection original → final (saved) | Confirmation original → final (saved) |
|---|---:|---:|---:|---:|
| Waveshaper | 4.59% | 4.63% | 14,825,473 → 14,145,047 (680,426) | 29,692,608 → 28,318,841 (1,373,767) |
| 2-Op FM | 1.35% | 1.34% | 17,932,497 → 17,689,809 (242,688) | 36,267,312 → 35,781,936 (485,376) |
| Formant | 5.81% | 6.15% | 19,180,540 → 18,065,390 (1,115,150) | 37,312,685 → 35,018,815 (2,293,870) |
| Additive | 12.63% | 12.64% | 23,609,016 → 20,626,104 (2,982,912) | 47,204,746 → 41,238,922 (5,965,824) |
| Wavetable | 5.70% | 5.68% | 18,879,381 → 17,804,181 (1,075,200) | 37,891,293 → 35,740,893 (2,150,400) |
| Chords | 8.76% | 10.56% | 21,463,766 → 19,584,284 (1,879,482) | 42,370,891 → 37,897,843 (4,473,048) |
| Speech | 21.05% | 8.06% | 10,957,968 → 8,651,055 (2,306,913) | 28,626,645 → 26,318,946 (2,307,699) |
| Swarm | 8.72% | 8.69% | 19,450,565 → 17,754,781 (1,695,784) | 38,932,546 → 35,548,876 (3,383,670) |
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

Two baseline runs showed zero spread. Each retained model cleared the
threshold on one measured run per image per set. A fresh GCC 10.3 build
matched the retained ELF and packed image byte for byte. Both builds
reproduced the 33 selection, 27 holdout and 29 regression cases.

- Stereo, individual voices, graph, events, activity and callback work
  matched. No render or combined peak increased. Each retained change
  passed replay without counters, memory tracing, model switches and
  native tests, including 28 modulation routes.
- All 56 short presets matched archived audio with no peak increases
  (14 per changed model, 34 blocks each). Final direct probes covered
  12,288 blocks, 40 ordinary resets and 19 dirty String Machine
  clears. Both outputs and persistent state matched. The Speech test
  verified all five ROM banks before normalizing relocated pointers.
  Waveshaper and Speech were controls for the shared oscillator, not
  additional performance claims. The v095 trial used the previous
  pass's identical String Machine check. The final replay ran it again
  on the complete build.
- Packed size: 277,740 → 277,436 bytes. Arena: 428,224 → 427,936 bytes at three voices and
  573,984 → 573,696 at eight. Standard maximum stack: 852 → 832 bytes (limit 1,024).
  Creation stayed at 86,221 instructions per voice. No new file access
  or audio allocations. Setup made the expected 230 optional file probes.
- ID 700, 82 parameters, macros, 384 presets, four default voices and
  eight maximum voices are unchanged.

Packed SHA-256:

- Before: `03e52d10b07cc84c087645cbef703433399b8151ae918f210e300874e310ec84`
- After: `1447d4d2ba8589759decbf5bbc102d40280065a50cf30f1f5df97e013caf1629`

## Stopping point

4 trials: 4 kept, 0 rejected and 0 inconclusive.
Active time including confirmation: 39m 44s.
Elapsed through replay: 113m 05s. Direct cost: $0. No paid workers,
services or judges. Nothing pushed or installed.

At the decision point, 1,316 seconds remained before the two-hour limit.
The last trial waited 910 seconds for the machine. With the slot still
occupied, the estimate for another trial and verification was 3,290
seconds including waits. I stopped to run verification.

Not selected: 1. No timeouts, censored measurements, runner failures
or dependency deferrals. Two trials remain under the 100-trial cap.

The untested `speech-tick` change would compute pitch once per block
and return both outputs from each LPC tick. Code Reader entered the
general render loop 8,634 times for one sample each on v093. Its block
counts were unchanged on v098. The forecast is 1.2–2.1% on that
selection performance, not a measured gain.

In the Tracker profiler checkout at `ff6f171`, see
`.context/compound-engineering/ce-optimize/trash-models/window-15/experiment-log.yaml`
and `build/perf/trash-models/fifteenth/` for the profile, direct checks,
`window15.json`, `cumulative15.json` and `end15-stack.json`.
