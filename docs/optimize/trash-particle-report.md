# TRASH Particle: filter and diffuser reset

All 1,536 blocks across the 16 Particle presets took fewer emulated ARM instructions.
The three-voice preset peak fell **13.28%**. Total render work fell **7.84%**,
or **7.77%** excluding the first block of each preset. These are instruction
counts for the packed image, not cycles, CPU percentages or a playback guarantee.

| Render work | Before | After |
|---|---:|---:|
| Dry Gravel attack (highest preset block) | 311,974 | 270,550 |
| Same block including callbacks | 312,607 | 271,183 |
| Match Strike attack | 311,180 | 269,789 |
| Crackle Pad attack | 309,583 | 268,243 |
| Highest later preset block (Match Strike) | 278,566 | 257,080 |
| Eight-voice Match Strike attack | 830,060 | 719,673 |
| All 16 presets, 96 blocks each | 409,349,707 | 377,265,469 |

## Where the savings came from

- **Filter.** Read six values per particle into local state and save them after
  the block. Update tuning only at the first excitation, including when it
  occurs partway through the block. Keep drawing random numbers and filtering
  every sample. The filter alone cut Dry Gravel's attack to 290,518.
- **Reset.** Clear all 8,192 delay samples and rewind the cursor, as before.
  Groups of 16 samples let GCC issue eight word stores per iteration. A full
  clear dropped from 12,293 to 5,637 instructions per voice. This saves 19,968
  instructions on a three-voice cold attack. Reset alone brought Dry Gravel to
  292,006. The diffuser still runs at zero wet mix so live Morph changes can
  recover earlier history. Repeated notes do not pay the cold reset cost.

Marking the outputs non-overlapping produced the original binary. A local
copy of the generic filter changed the ringing tail: GCC split the feedback
calculation, changing the first differing float by one step. The new filter
uses the original fused operation order. It also rounds the reciprocal before
multiplication on retune. Otherwise GCC turns two operations into one division.
Correcting just this rounding in a diagnostic replay changed 7 of 41 Crackle Pad
retunes and restored both channel and voice hashes. Only unmodified packed
builds count toward the results above.

On Match Strike block 1, measured reads fell from 174,732 to 123,476 bytes
and writes from 97,029 to 82,653. This counts transfers including stack, not
SDRAM bytes. Modeled instruction-cache fills stayed at 198; data-cache fills
rose from 165 to 167. Particle stack high-water rose from 500 to 532 bytes.
The wider benchmark maximum stayed at 700. The three-voice arena stayed at
425,728 bytes and the eight-voice arena at 571,488. Voice creation fell from
92,543 to 92,521 instructions: zero state needs no tuning until the first strike.

## Checks

- The original packed build reproduced byte for byte before editing. The final
  forced rebuild reproduced both the packed file and the ELF. GNU Arm Embedded
  10.3-2021.10, CE `24e7d401c815c6336936ddaae8dbd4f7a5e30388`,
  Tracker profiler `ff6f17174eb1fe97855d588757cdf5ad810055ae`.
- Compared individual stereo lanes, mixed stereo, graphs, activity, events,
  random state and costs against the saved preset and lifecycle traces.
  Nine controls added 243 blocks. Four new schedules frozen before editing
  added 335 blocks of density changes, dry-to-wet history, staggered notes
  and high polyphony. Another 414 tested switching to each of the other
  23 models and back. Counter-free replay matched all 16 presets and all
  four new schedules.
- The separate 59-case TRASH benchmark covered 7,600 blocks, including two
  preset cases also in the survey. No measured render block got slower.
  Callback costs, reset and graph work matched. Metadata, labels and all
  384 patch round trips matched. No real-time allocation or new file access;
  the expected 230 setup probes remained.
- `make check` passed. The native impulse test checks the original packed
  filter response across a block boundary, the excitation lane and the RNG.
  Isolated changes dropping the history write-back or leaving the last delay
  group dirty each failed the expected check. A packed reset probe also
  checked both guards, every byte and the cursor. A silent prefix followed by
  a strike matched a fresh strike.

## Build identity and evidence

Baseline `2d8c80b56d63c3d7b8ea659cd9cae789621727ce` (275,428 bytes):
`d758317339fc6d087ca7940f9067a804a516c12ae03d34c0ecacffe9f3b5204f`.
Final `build/TRASH.psyn` (275,404 bytes):
`f06f43205d30375202e0d41995a0254566c7ba2fc597c87666a46d99be9df716`.

Local captures: Tracker profiler checkout, `build/perf/trash-particle-dsp/`.
See `winner.log`, `winner-*.json`, `rounding.json`, `reciprocal.json`,
`checks.log` and `FINAL.sha256`. Original preset and control data remain in
`build/perf/trash-particle/`. No card, firmware or SDK changes.
