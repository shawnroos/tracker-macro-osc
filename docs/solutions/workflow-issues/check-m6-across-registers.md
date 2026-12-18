---
module: Macro Osc factory presets
date: 2026-12-18
problem_type: workflow_issue
component: testing_framework
severity: medium
tags: ["m6", "audio", "headroom"]
---

# Check M6 between the endpoints and across registers

## Context

A clean preview at the reference pitch can hide clipping. For example, an early
Grain Cloud mapping peaked at 1.028 at 75% one octave up. Changing Geiger's
particle density moved its worst peak from one knob position to another.

## Guidance

Before changing the bank, keep a copy of the old patches and previews outside
`build/presets/`. The `make presets` target deletes this directory. It checks
the base sound across octaves, but its M6 previews use only the reference pitch.

1. Compare the new 0% renders with the old ones. If only M6 changed, expect identical audio.
2. Apply the decoded modifiers with `apply_m6` in [presets.py](../../../tools/presets.py).
   Render 25%, 50%, 75% and 100% at the preview pitch and 12 semitones above and below.
3. Check the host's floating-point peak **before** WAV conversion. The WAV writer clamps samples to full scale.
   Flag peaks outside 0.015–0.95, RMS outside 0.012–0.22, nonfinite output, or a trigger patch that stays awake.
4. Change the gesture rather than lowering the original patch volume. For Geiger, keeping density fixed
   and changing Harmonics and Morph kept the peak below 0.88 in these checks.

## When to apply

Use this check when changing a performance mapping or a base patch.
These are separate phrases at fixed settings. Check live sweeps and overlapping notes on the Tracker.
