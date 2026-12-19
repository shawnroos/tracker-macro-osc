// Host-side tuning probe for the Plaits DSP at the Tracker's 44.1 kHz rate.
// Renders every engine at A3 (MIDI 57, 220 Hz) and estimates the fundamental
// by normalised autocorrelation. A table baked at 48 kHz would show as about
// -147 cents (44100/48000).
//
// It also reports sizeof(plaits::Voice) for the plugin memory budget.

#include "plaits/dsp/voice.h"

#include <cmath>
#include <cstdio>
#include <cstring>
#include <vector>

using namespace plaits;

static const char* kEngineNames[24] = {
  "VA VCF", "Phase Dist", "6-Op FM I", "6-Op FM II", "6-Op FM III", "Wave Terrain",
  "String Machine", "Chiptune", "Virtual Analog", "Waveshaper", "2-Op FM", "Formant/Grain",
  "Additive", "Wavetable", "Chords", "Speech", "Swarm", "Filtered Noise", "Particle",
  "Inharm String", "Modal", "Bass Drum", "Snare Drum", "Hi-Hat",
};

static float estimatePitch(const std::vector<float>& x, float sr, float* confidence)
{
  const int minLag = static_cast<int>(sr / 2000.0f);
  const int maxLag = static_cast<int>(sr / 40.0f);
  const int n = static_cast<int>(x.size()) - maxLag;
  std::vector<double> r(maxLag + 2, 0.0);
  double e0 = 0.0;
  for (int i = 0; i < n; ++i) e0 += double(x[i]) * x[i];
  for (int lag = minLag; lag <= maxLag + 1; ++lag) {
    double acc = 0.0, e1 = 0.0;
    for (int i = 0; i < n; ++i) {
      acc += double(x[i]) * x[i + lag];
      e1 += double(x[i + lag]) * x[i + lag];
    }
    r[lag] = (e0 > 0 && e1 > 0) ? acc / std::sqrt(e0 * e1) : 0.0;
  }
  // First strong peak (> 0.8 * global max) wins to avoid octave errors.
  double best = 0.0;
  for (int lag = minLag + 1; lag <= maxLag; ++lag) best = std::max(best, r[lag]);
  int pick = -1;
  for (int lag = minLag + 1; lag <= maxLag; ++lag) {
    if (r[lag] > r[lag - 1] && r[lag] >= r[lag + 1] && r[lag] > 0.8 * best) { pick = lag; break; }
  }
  *confidence = static_cast<float>(best);
  if (pick < 0) return 0.0f;
  // Parabolic interpolation around the peak.
  const double a = r[pick - 1], b = r[pick], c = r[pick + 1];
  const double denom = a - 2 * b + c;
  const double offset = (denom != 0.0) ? 0.5 * (a - c) / denom : 0.0;
  return static_cast<float>(sr / (pick + offset));
}

int main()
{
  const float sr = kSampleRate;
  std::printf("kSampleRate=%.2f kCorrectedSampleRate=%.2f sizeof(Voice)=%zu bytes\n",
              kSampleRate, kCorrectedSampleRate, sizeof(Voice));

  static char ram[16384];
  static Voice voice;

  const float expected = 220.0f;
  for (int engine = 0; engine < 24; ++engine) {
    stmlib::BufferAllocator allocator(ram, sizeof(ram));
    voice.Init(&allocator);

    Patch patch{};
    patch.note = 57.0f;
    patch.harmonics = 0.5f;
    patch.timbre = 0.5f;
    patch.morph = 0.5f;
    patch.engine = engine;
    patch.decay = patch.hit_time = 0.7f;
    patch.lpg_colour = 0.5f;

    Modulations mod{};
    const bool percussive = engine >= 19;  // string, modal, drums need triggers
    mod.trigger_patched = percussive;

    const int totalBlocks = static_cast<int>(0.8f * sr / kBlockSize);
    std::vector<float> out;
    out.reserve(totalBlocks * kBlockSize);
    Voice::Frame frames[kBlockSize];
    for (int b = 0; b < totalBlocks; ++b) {
      mod.trigger = (percussive && b < 4) ? 1.0f : 0.0f;
      voice.Render(patch, mod, frames, kBlockSize);
      for (size_t i = 0; i < kBlockSize; ++i) out.push_back(frames[i].out / 32768.0f);
    }
    // Analyse 50 ms .. 450 ms.
    std::vector<float> seg(out.begin() + static_cast<int>(0.05f * sr),
                           out.begin() + static_cast<int>(0.45f * sr));
    float peak = 0.0f;
    for (float v : seg) peak = std::max(peak, std::fabs(v));
    float conf = 0.0f;
    const float f = estimatePitch(seg, sr, &conf);
    const float cents = (f > 0.0f) ? 1200.0f * std::log2(f / expected) : NAN;
    std::printf("%2d %-15s peak=%.3f f0=%8.2f Hz  %+8.1f cents  corr=%.2f\n",
                engine, kEngineNames[engine], peak, f, cents, conf);
  }
  return 0;
}
