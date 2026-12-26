# Local changes to upstream Plaits and stmlib

The Tracker allocates voices dynamically and renders at exactly 44,100 Hz. The Plaits
module runs at a nominal 48 kHz (47,872.34 Hz real). Everything else is upstream code at the
commits named in `NOTICE.md`.

| File | Change | Why |
|---|---|---|
| `plaits/dsp/fm/operator.h` | Index modulation and output with one sample counter. | Avoid moving pointers on the stack in all three six-operator banks. Preserve overlapping buffers and additive output. |
| `plaits/dsp/engine2/six_op_engine.cc` | Copy the FM carry buffer with a fixed-size transfer for 12 frames. Keep the general fallback. | The packed build otherwise uses a byte loop twice per render. |
| `plaits/dsp/oscillator/string_synth_oscillator.h`, `engine2/string_machine_engine.cc` | Read unshifted registration directly and count down the oscillator loop. Only String Machine updates three saw centers at segment crossings and uses fixed-length clears for full buffers. | Avoid a seven-float copy in both engines and repeated conversions and subtractions in String Machine. Chords keeps its original phase calculation. |
| `plaits/dsp/speech/lpc_speech_synth_controller.cc` | Initialize the excitation and speech carry pair directly. Keep the clock, levels and correction histories local for the block. | Avoid a byte copy and repeated state transfers per sample. Round each correction before adding the new level. |
| `plaits/dsp/engine/additive_engine.cc` | Use inline magnitudes, address consecutive harmonics directly and normalize them in groups of four. | Remove two calls per harmonic and identity lookups. Keep the sparse organ mapping and the original smoothing and sum order. |
| `plaits/dsp/engine/additive_engine.cc`, `oscillator/harmonic_oscillator.h` | Store twice the fundamental in the auxiliary buffer until the organ overwrites it. | Avoid two identical sine interpolations per sample. The organ copies the first bank's final phase and frequency. All three banks keep independent gain ramps. |
| `plaits/dsp/engine/string_engine.cc`, `physical_modelling/string_voice.h`, `physical_modelling/string_voice.cc` | Use the fixed Tracker length for full mix and excitation clears. Mix the filtered excitation in three ordered groups of four for 12-frame blocks. | Remove per-sample loop tests without changing partial noise tails or variable lengths. |
| `plaits/dsp/physical_modelling/string.cc`, `physical_modelling/delay_line.h` | Keep interpolation, DC blocker and active bridge or dispersion history local. Inline both curved-bridge magnitudes. Clear both string delays in eight-word groups. | Reduce per-sample transfers, magnitude calls and first-block loop overhead without delaying reset. |
| `plaits/dsp/oscillator/variable_shape_oscillator.h` | In the synced phase output, use the absolute-value intrinsic and explicit fused operations. | Keep the original ARM rounding: apply modulation before adding the phase warp. |
| `plaits/dsp/oscillator/variable_shape_oscillator.h`, `engine2/virtual_analog_vcf_engine.cc` | Specialize only the VA + Filter sub oscillator for half width. | Fold both slopes to constants while rounding the rising-edge sum before subtracting the width. |
| `plaits/dsp/engine/wavetable_engine.h`, `engine/wavetable_engine.cc` | Read offsets 0, 1, 8 and 9 from two plane bases. Keep phase local, count down the loop and use the minimum intrinsic for cutoff. | Reduce address calculations, state transfers and comparisons without changing the wave map, reflection or interpolation order. |
| `plaits/dsp/engine2/wave_terrain_engine.cc` | Calculate path width once per oversampled pair with the absolute-value intrinsic. | Avoid duplicate work without changing terrain functions or interpolation. |
| `plaits/dsp/drums/synthetic_snare_drum.h` | Inline both triangle magnitudes and carry the noise low-pass state locally. Round the filter gain before the error product and the enveloped noise before applying its level. | Remove magnitude calls while preserving the ARM filter and final mix rounding. Restoring only the filter order changed the stereo output. |
| `plaits/dsp/drums/synthetic_bass_drum.h` | Use the absolute-value intrinsic in the triangle and transistor VCA. | Avoid helper calls in the synthetic kick. |
| `plaits/dsp/drums/analog_bass_drum.h` | Use the known negative sign in the diode. Round self FM, fuse the attack term, then add one. | Remove magnitude calls while retaining the original packed pitch calculation. |
| `plaits/dsp/drums/hi_hat.h`, `oscillator/oscillator.h` | Inline the swing VCA magnitude and use the already positive square and saw frequencies for the width bounds. | Avoid helper calls in both metallic noise paths without changing through-zero FM. |
| `plaits/dsp/drums/hi_hat.h` | Clear full ring noise buffers at the fixed block length. Mix 12 frames in three groups of four. | Reduce loop overhead without changing ring pair order or the general path for other lengths. |
| `plaits/dsp/drums/hi_hat.h` | Carry both noise clocks, held samples and envelopes locally through each block. | Reduce state transfers without changing random draws or the two-stage decay. |
| `plaits/dsp/oscillator/wavetable_oscillator.h`, `engine/chord_engine.cc` | Keep each differentiator local, use the minimum intrinsic for its cutoff and count down the wavetable loop. Clear full mixes at the fixed block length and mix 12 frames in groups of four. | Reduce Chords state transfers and loop tests without sharing oscillator history. |
| `plaits/dsp/oscillator/grainlet_oscillator.h`, `oscillator/z_oscillator.h`, `engine/grain_engine.h`, `engine/grain_engine.cc` | Carry oscillator phases locally and count down both loops. Share high-pass tuning but keep each filter history local and independent. | Reduce loop tests and memory traffic in Formant without changing phase resets or the packed filter rounding. |
| `plaits/dsp/oscillator/grainlet_oscillator.h`, `oscillator/z_oscillator.h` | Avoid wrapping the normalized formant phase and Z ramp again. Keep the pre-reset extrapolation wrapped. | Preserve packed interpolation rounding by adding bleed to the first sine value before the fused step. |
| `plaits/dsp/engine2/string_machine_engine.h`, `string_machine_engine.cc` | Carry both low-pass states through the stereo loop. Keep the NaiveSvf conditional clamp and the packed notch and mix rounding. | Avoid per-sample state transfers. Substituting `std::min` changed Cello Fifths on ARM. |
| `plaits/dsp/fx/ensemble.h` | Compute the dry and modulation scales once per block. Clear the full delay in groups of 16 on reset. | Avoid repeated control loads and reduce switch peaks without deferring any clear or skipping any of the six delay taps. |
| `plaits/dsp/engine/swarm_engine.h`, `engine/swarm_engine.cc`, `oscillator/sine_oscillator.h` | Group four saw updates and favor the non-wrap path. Use fixed-length clears and three groups of four additive sine samples for full blocks. Keep generic paths for other lengths. | Reduce Swarm loop overhead without changing the recurrence or voice count. |
| `plaits/dsp/engine2/chiptune_engine.cc` | Carry the decay and auxiliary envelope state locally through each block. | Update both gains per sample without reloading state between the two output writes. |
| `plaits/dsp/oscillator/nes_triangle_oscillator.h`, `oscillator/super_square_oscillator.h` | Carry the triangle phase locally and count both Chiptune loops down to zero. | Reduce per-sample transfers and loop tests without increasing the opening peak or changing square sync. |
| `plaits/dsp/engine/fm_engine.cc` | Store the feedback sample once per render. | Keep the four 2-Op FM oversampling steps without intermediate state writes. |
| `plaits/dsp/engine/waveshaping_engine.cc`, `oscillator/oscillator.h` | Use the fixed triangle for the auxiliary oscillator and skip the unused PWM clamp. Keep phase and the edge flag local for the triangle and slope. | The triangle has two fixed slopes of 2. Both ramps avoid repeated state transfers without changing Speech or Hi-Hat. |
| `plaits/dsp/engine2/virtual_analog_vcf_engine.h`, `virtual_analog_vcf_engine.cc` | Keep both SVF stages local. Use stmlib tuning and preserve each stage's original ARM multiply-add order. | Avoid state and coefficient transfers per sample without changing low-pass or high-pass output. |
| `plaits/dsp/engine/fm_engine.cc` | Clear both downsampler FIR states in Init. | The first sample of a new 2-Op FM voice could inherit the previous voice's filter history. |
| `plaits/dsp/dsp.h` | `kSampleRate` comes from `PLAITS_SAMPLE_RATE`. `kCorrectedSampleRate` equals it when `PLAITS_SAMPLE_RATE_IS_EXACT` is defined. | The module's 47,872.34 Hz correction is for its I2S clock divider. The Tracker's rate is exact. |
| `plaits/user_data.h` | Replaced with a stub whose `ptr()` returns `NULL`. The upstream MIT header is kept. | The upstream version writes to STM32 flash. The 6-Op FM models fall back to the built-in DX7 banks. |
| `plaits/dsp/speech/lpc_speech_synth_controller.cc` | The LPC clock is `rate_ratio * 8000 / kSampleRate`. Upstream used `rate_ratio / 6`. | `/ 6` gives 8 kHz only at 48 kHz. Measured before the fix: Speech was 146.7 cents flat at 44.1 kHz. |
| `plaits/dsp/noise/particle.h` | Keep the six filter values local to each particle block. Compute the band-pass coefficients on retune and preserve the original ARM rounding. | Avoid loading filter state on every sample without changing the ringing tail. |
| `plaits/dsp/fx/diffuser.h`, `fx/fx_engine.h` | Clear the whole Particle delay in groups of 16 samples. Other effects keep the default full-length fill. | Reduce loop overhead when a voice first enters Particle. |
| `plaits/dsp/fx/diffuser.h` | The LFO rate is `0.3f / kSampleRate`. Upstream used `/ 48000.0f`. | Hard-coded rate. |
| `plaits/dsp/fx/ensemble.h` | The ensemble LFO phase increments are computed from `kCorrectedSampleRate` (0.75 Hz and 6.576 Hz). Upstream hard-codes 67289 and 589980. | The literals are right only at 47,872 Hz, so the String Machine chorus ran 8% slow. At the module rate the formulas give 67287 and 589982 (within 0.004%). |
| `plaits/dsp/voice.h`, `voice.cc` | Adds `Patch::hit_time` for internal modulation. | Hit can decay independently of the low-pass gate. Follow Tail reuses the original coefficient. |
| `plaits/dsp/voice.h`, `voice.cc` | Adds read-only `lpg_gain()`, `lpg_bypassed()` and `speech_word_playing()`, plus `ResetLPG()` (calls the existing `Init()` of the LPG envelope and of both output post-processors, which also clears the gate's gain ramp and filter state). | Ping-mode voices sleep when the LPG closes. Sleeping on output silence alone cut a sparse Particle voice at 0.05 s, against 3.8 s for the same LPG (host test T8). |
| `plaits/dsp/speech/lpc_speech_synth_controller.h`, `engine/speech_engine.h` | Adds read-only `word_playing()`, which is true while a triggered word has frames left to start. | Sleep must not cut a slow word whose first frame is silent for about 283 ms (host test T11). |
| `plaits/dsp/dsp.h` | A missing `PLAITS_SAMPLE_RATE` is a compile error. | The engine and DSP builds cannot drift apart silently. The engine also `static_assert`s 44100. |

## Known remaining differences from the hardware module

* Delay lines sized in samples (diffuser, ensemble, string/modal resonator buffers) are
  8.8% longer in time at 44.1 kHz. Pitch is computed from `kSampleRate`, so tuning is
  unaffected. In host test T2b, Virtual Analog measured within 0.09 cents at 55, 220 and
  880 Hz and with Tune/Fine offsets. In T2, the clean-pitch models (VA, Waveshaper,
  Formant, Additive, Wavetable, VA+Filter, Phase Dist, Wave Terrain) were within 0.11 cents
  at 220 Hz. All results are from the Apple Silicon host build.
* LPC speech is about 4 cents sharper than on the module. Upstream mixes nominal and
  corrected rates in the LPC path.
