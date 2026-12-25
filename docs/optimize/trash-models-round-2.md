# TRASH: second per-model pass

The largest three-voice preset block fell **5.27%**, from 272,610 to
258,255 emulated ARM instructions. Palm Mute had the highest peak at the
start. Its peak fell to 248,796. Clavinet (6-Op FM 2) now has the highest
peak, unchanged from the starting build. Including callbacks, the maximum
fell from 273,243 to 258,582. The two eight-voice peaks stayed at 697,696
and 573,272 (706,488 and 581,483 including callbacks).

## Results

These are packed-image measurements from `5b5a2d6` to `c4c51f2`. Each row
compares one full selection performance and the sum of two different,
reserved performances. Each model had to save at least 1% on **both**.
The two original baseline runs had zero spread. One fresh run per image
on each set reproduced the archived counts and outputs. These are
instruction counts, not cycles, CPU percentages or hardware playback tests.

| Model | Selection before → after | Saved | Confirmation before → after | Saved |
|---|---:|---:|---:|---:|
| Chords | 21,416,213 → 20,562,941 | 3.98% | 39,587,407 → 39,076,015 | 1.29% |
| Inharm String | 20,628,481 → 20,148,817 | 2.33% | 41,359,323 → 40,399,995 | 2.32% |
| Bass Drum | 18,417,945 → 17,585,731 | 4.52% | 36,909,722 → 35,245,465 | 4.51% |
| Phase Distortion | 21,652,533 → 21,286,773 | 1.69% | 43,161,779 → 42,430,269 | 1.69% |

This pass improved **11 of 72 presets**. The other 61 were unchanged. Of
10,648 blocks, 1,037 used fewer instructions, 9,611 were unchanged and none
used more. The mean reduction across the 72 presets, weighted equally, was
0.44%. Against the [first pass](trash-models-report.md) starting image
(`b71b8a7`), the two passes together improved 29 presets and 3,240 blocks.
The measured mean reduction was 2.19%. No block regressed.

## What made a difference

- **Inharm String** (`a3f982c`): keep interpolation phase and two samples
  local. Clear both delay lines in full, eight words per loop. This saves loop
  overhead, not delay writes. Each of the three first blocks saved 23,814
  instructions. The next Hammer On block read 12,276 fewer bytes and wrote
  12,540 fewer. Voice creation fell from 92,521 to 86,221 instructions.
- **Phase Distortion** (`1d3c113`): preserve the packed build's multiply-add
  order. The first attempt added the phase warp before modulation. Explicit
  fused operations restore modulation first. Both attempts used 21,286,773
  instructions on PD Brass, but only the second matched the audio. Both
  oversampled streams and sync behavior stay intact.
- **Bass Drum** (`f63f466`): use the absolute-value intrinsic only for the
  synthetic triangle and VCA. Changing the analog diode too saved 7.23% but
  broke Click Kick. Capturing raw engine outputs found 34,552 of 36,864
  analog samples changed and all synthetic samples identical. The retained
  version kept the analog calls. The warm probe read 15,576 fewer bytes and
  wrote 3,564 fewer.
- **Chords** (`c4c51f2`): each oscillator now reads its two differentiator
  values once and writes them back after the sample loop. The warm Stab
  Chords block read and wrote 14,520 fewer bytes each way. Metro Ninth saved
  2.43%; Dub Chord did not improve further.

Two other trials stayed out. Snare Drum saved 4.73% but changed March Roll's
stereo and individual lanes. Hi-Hat passed selection audio checks but saved
only 0.73%. Neither went to confirmation.

## Verification and stopping point

The rebuild reproduced the ELF and packed image byte for byte with GNU Arm
Embedded 10.3. All 89 cases (33 selection, 27 holdout, 29 regression) matched
individual stereo lanes, mix, activity, graphs and live events. No render or
callback-inclusive peak rose. All 89 counter-free replays, Speech switches
and native checks passed, including 28/28 modulation routes. No real-time
allocation or new file access occurred. The 230 optional-file probes are at
setup. ID 700, 82 parameters, four default/eight maximum voices and all 384
presets are unchanged.

Short checks compared 14 non-reserved presets per model for 34 blocks each:
Inharm String, Phase Distortion and Bass Drum on `f63f466`, Chords on
`c4c51f2`. All 56 matched the archived audio without higher peaks. These
checks supplement the full performances. A separate native comparison matched
4,096 string blocks, random state and final delay memory, including low notes,
both nonlinearities and nine full resets. The first diagnostic drum probe
registered its hook too late and captured nothing. The corrected probe checked
both archived rows and 3,072 engine returns per image before comparing samples.

| Resource | Before | After |
|---|---:|---:|
| Packed bytes | 274,852 | 274,788 |
| Three-voice arena bytes | 425,344 | 425,280 |
| Eight-voice arena bytes | 571,104 | 571,040 |
| Maximum stack bytes (limit 1,024) | 860 | 860 |

Packed SHA-256:

- Before: `ed4e1daffe4112a1e5a9c4ef19ef49590ea9d9de6a17a2d69f49240b824bae50`
- After: `09475fe8d53acb0176efcba6efedd9bc1482044d880fb9645e7082fcea283a6e`

Eight trials: four kept, three rejected for audio differences and one below
threshold. None unselected, deferred, censored, timed out or unmeasured.
The run used 49m 46s of active budget and 1h 22m 54s including waits. There
was not enough budget to start another full trial and reserve final replay
time. Twelve leads remain. Snare, Hi-Hat and Wave Terrain each have one miss;
no model reached two consecutive misses. No paid workers, judges or services
were used ($0 direct experiment cost). Nothing was pushed or installed.

In the Tracker profiler checkout at `ff6f171`, the ledger is
`.context/compound-engineering/ce-optimize/trash-models/experiment-log.yaml`.
The paired results are in `build/perf/trash-models/second/window2.json` and
`cumulative2.json`. The original manifests and first-window ledger are preserved.
