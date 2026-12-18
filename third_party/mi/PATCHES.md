# Local changes to upstream Plaits and stmlib

All changes are needed because the Tracker renders at exactly 44,100 Hz, while the Plaits
module runs at a nominal 48 kHz (47,872.34 Hz real). Everything else is upstream code at the
commits named in `NOTICE.md`.

| File | Change | Why |
|---|---|---|
| `plaits/dsp/dsp.h` | `kSampleRate` comes from `PLAITS_SAMPLE_RATE`. `kCorrectedSampleRate` equals it when `PLAITS_SAMPLE_RATE_IS_EXACT` is defined. | The module's 47,872.34 Hz correction is for its I2S clock divider. The Tracker's rate is exact. |
| `plaits/user_data.h` | Replaced with a stub whose `ptr()` returns `NULL`. | The upstream version writes to STM32 flash. The 6-Op FM models fall back to the built-in DX7 banks. |
| `plaits/dsp/speech/lpc_speech_synth_controller.cc` | The LPC clock is `rate_ratio * 8000 / kSampleRate`. Upstream used `rate_ratio / 6`. | `/ 6` gives 8 kHz only at 48 kHz. Measured before the fix: Speech was 146.7 cents flat at 44.1 kHz. |
| `plaits/dsp/fx/diffuser.h` | The LFO rate is `0.3f / kSampleRate`. Upstream used `/ 48000.0f`. | Hard-coded rate. |

## Known remaining differences from the hardware module

* Delay lines sized in samples (diffuser, string machine ensemble, string/modal resonator
  buffers) are 8.8% longer in time at 44.1 kHz. All pitches are still computed from
  `kSampleRate`, so tuning is unaffected (measured within 0.11 cents through the plugin).
* LPC speech is about 4 cents sharper than on the module. Upstream mixes nominal and
  corrected rates in the LPC path.
