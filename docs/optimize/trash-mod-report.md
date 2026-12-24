# TRASH: less modulation work with identical stereo output

On the packed ARM plugin, computing each modulation input when needed reduced the equal-weight render index by **3.946%** on 24 selection presets and **3.984%** on 24 different confirmation presets. Both beat the 3% goal. All 5,376 performance blocks used fewer instructions. Every preset and guard preserved the three individual stereo streams and their mix.

These are emulated ARM instructions, not cycles or device CPU load. This run did not install the build or test playback on a Tracker.

## Original versus integrated build

| Metric | Selection: original → final | Holdout: original → final |
| --- | ---: | ---: |
| Render index, lower is better | 100 → 96.054 (−3.946 points) | 100 → 96.016 (−3.984 points) |
| Mean instructions per 128 frames | 229,192 → 220,287 | 241,726 → 232,693 |
| 95th percentile | 292,382 → 283,484 | 299,991 → 290,817 |
| Highest render count | 318,493 → 309,583 | 762,846 → 753,603 |
| Highest count with audio callbacks | 319,126 → 310,216 | 763,509 → 754,266 |

The index weights each performance equally: divide its full render count by its own original count, average those 24 ratios, then multiply by 100. The block mean weights longer performances more. TRASH has no shared post stage. Graph reads, setup and reset are checked separately.

The largest remaining spike was the first block of Speech / Speak Sequence, down 9,243 instructions but still more than twice the next highest holdout peak. A device check should include that attack. These measurements do not isolate its cause or establish a safe hardware voice count.

## What changed

The old `ModulationFrame` cleared seven inputs (56 bytes) through a byte-oriented `memset` before routing. The packed helper used 229 instructions per call, averaging 32 calls per scored block. Removing just the helper could save up to 3.248 index points before replacement work.

In `engines/macro_osc.cpp`, the frame now holds the four source snapshots and a reference to the parameters. The consumer resolves each destination once and shares the Trigger result. GCC inlined the lookups, eliminating both the clear and the outer destination loop. Source stepping, zero-depth skips and summation order are unchanged. A connected but stopped Level source stays patched. On a released Pluck, only pending sources can still drive Level or Trigger.

| Trial | Before → after, selection index | Decision |
| --- | ---: | --- |
| 1. Resolve inputs directly | 100 → 96.054 | Kept. The measured 3.946-point saving falls within the 2.7–4.7 forecast for the same workload. |
| 2. Accumulate even at zero depth | 96.054 → 98.727 | Reverted. GCC moved two lookups out of line and emitted a new 36-byte clear. Peak rose by 6,204 versus trial 1. |
| 3. Separate tone sums from Level and Trigger | 96.054 → 95.197 | Inconclusive. The incremental 0.892% saving was below the 1% threshold. |

Trial 1 was the only retained change. Its standalone and integrated results agreed. Trials 2 and 3 each started from trial 1 and contributed zero. Neither was tested against the holdout.

## Evidence and limits

- Two forced original builds gave identical images, traces and scores (zero spread). The final comparison independently rebuilt the original and integrated revisions for each set, one measured run per side per set. The measured changes cleared both the observed spread and the 1% retention threshold. No judge or extrapolated speedup was used.
- Each set used three independent voices and one preset per model, with note replacement, live M6, pitch bend, Hit changes, split output and release. Each contained 2,688 scored blocks. Surf and Planet Drift used 480 blocks apiece so the tests reached their audible sections. The other performances used 96 blocks each.
- Six selection and five holdout guard cases added 2,224 blocks: 981 improved, 1,243 tied, none worsened. All 59 case peaks fell, both with and without the other audio callbacks. Those callbacks, graph reads and resets had identical costs. **Regressions: none.**
- All ten checks passed, including bit-identical lane and mixed audio, graph output, activity and event history, late and muted routes, retrigger, sleep and reset. Replays without instruction counting agreed on all 59 cases. Native checks covered all 28 individual routes, independent Hit timing, model behavior and clock tests. Controls rejected altered traces, a missing M6 change, muted output and the older stuck Chiptune voices.
- All 384 installed-bank presets round-tripped with unchanged parameters and macros. Metadata remained ID 700, 82 parameters, stereo, four voices by default, eight maximum. The test used three voices, not eight. No real-time allocation or file access appeared. Setup had only the same 230 missing-file probes. The emulator did not test custom envelope assets.
- Maximum observed stack went from 708 to 700 bytes. Arena use stayed at 403,008 bytes. The packed file grew from 252,576 to 252,732 bytes. Across 22 sampled blocks on Broken VHS, Crackle Pad, the dense matrix and the default audit, data reads, writes and modeled data fills all fell. Modeled instruction fills changed by −422, +401, +568 and +86 respectively. The floating-point instruction count rose in all four traces. Neither these cache estimates nor instruction totals measure hardware latency.

## Reproduction and accounting

- Original `28043e5c9a91ba1b1b9edb57d8f4e424235ea658`; retained implementation `235ffd885902f4408e18980cdea7ab469b08b7cc` on `optimize/trash-mod`. The original matched the disabled card image and archived build.
- SHA-256, original: `9b7152fe53b92fd4c6bb35e5df5cf6c97658426abf3b88f55e78aa94b1e1df68`
- SHA-256, final `build/TRASH.psyn`: `7a48b3096105c1a8d69ea1508de42db437e28319edddd4a743e6aa3843cfa629`
- Bank SHA-256: `7a4ac44a35cf5a5adb383bf970a339d8b3d70488a37126691495944ad3e95cf6`
- GNU Arm Embedded 10.3-2021.10; CE `24e7d401c815c6336936ddaae8dbd4f7a5e30388`; Tracker profiler `ff6f17174eb1fe97855d588757cdf5ad810055ae`.
- Run `trash-mod-20261224T185452Z`. Local ledger: `Tracker/.worktrees/optimize/b3k-triad/.context/compound-engineering/ce-optimize/trash-mod/experiment-log.yaml` under the projects directory. The frozen spec, scorer and references sit beside it. Measurements and per-case deltas are in the profiler worktree under `build/perf/trash-mod/`. These local files are not part of this branch.
- Stopped after two consecutive misses. Three serial trials: kept 1, reverted 1, inconclusive 1. Not selected: 0. Censored, deferred, errors and timeouts: 0 each. From the first trial through final confirmation: 70 min 51 s elapsed, including about 37 min 10 s waiting for the shared slot. Estimated incremental spend for the run: $0 (local tools only; no paid services or judges).
