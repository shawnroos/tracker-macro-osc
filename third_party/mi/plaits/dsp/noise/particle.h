// Copyright 2016 Emilie Gillet.
//
// Author: Emilie Gillet (emilie.o.gillet@gmail.com)
//
// Permission is hereby granted, free of charge, to any person obtaining a copy
// of this software and associated documentation files (the "Software"), to deal
// in the Software without restriction, including without limitation the rights
// to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
// copies of the Software, and to permit persons to whom the Software is
// furnished to do so, subject to the following conditions:
// 
// The above copyright notice and this permission notice shall be included in
// all copies or substantial portions of the Software.
// 
// THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
// IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
// FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
// AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
// LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
// OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN
// THE SOFTWARE.
// 
// See http://creativecommons.org/licenses/MIT/ for more information.
//
// -----------------------------------------------------------------------------
//
// Random impulse train processed by a resonant filter.

#ifndef PLAITS_DSP_NOISE_PARTICLE_H_
#define PLAITS_DSP_NOISE_PARTICLE_H_

#include <cmath>

#include "stmlib/dsp/dsp.h"
#include "stmlib/dsp/filter.h"
#include "stmlib/utils/random.h"

namespace plaits {

class Particle {
 public:
  Particle() { }
  ~Particle() { }

  inline void Init() {
    // The first excitation sets all coefficients before processing the sample.
    filter_ = {};
  }
  
  inline void Render(
      bool sync,
      float density,
      float gain,
      float frequency,
      float spread,
      float q,
      float* out,
      float* aux,
      size_t size) {
    float u = stmlib::Random::GetFloat();
    if (sync) {
      u = density;
    }
    // Keep one particle's state local while accumulating both output buffers.
    // An excitation may retune the filter partway through this block.
    BandPass filter = filter_;
    bool can_randomize_frequency = true;
    while (size--) {
      float s = 0.0f;
      if (u <= density) {
        s = u * gain;
        if (can_randomize_frequency) {
          const float u = 2.0f * stmlib::Random::GetFloat() - 1.0f;
          const float f = std::min(
              stmlib::SemitonesToRatio(spread * u) * frequency,
              0.25f);
          filter.pre_gain = 0.5f / stmlib::Sqrt(q * f * stmlib::Sqrt(density));
          stmlib::Svf tuning;
          tuning.set_f_q<stmlib::FREQUENCY_DIRTY>(f, q);
          filter.SetCoefficients(tuning);
          can_randomize_frequency = false;
        }
      }
      *aux++ += s;
      *out++ += filter.Process(s);
      u = stmlib::Random::GetFloat();
    }
    filter_ = filter;
  }
 
 private:
  // The band-pass path of stmlib::Svf, grouped as in the original M7 build.
  // Splitting the feedback into two subtractions changes the ringing tail.
  struct BandPass {
    float pre_gain;
    float g_plus_r, g_times_h, twice_g;
    float state_1, state_2;

    void SetCoefficients(const stmlib::Svf& svf) {
      g_plus_r = svf.g() + svf.r();
      // Round the reciprocal before multiplying. Fast math otherwise turns
      // g * (1 / denominator) into a single, differently rounded division.
      const volatile float h = svf.h();
      g_times_h = svf.g() * h;
      twice_g = svf.g() + svf.g();
    }

    float Process(float excitation) {
      const float feedback = std::fma(g_plus_r, state_1, state_2);
      const float error = std::fma(pre_gain, excitation, -feedback);
      const float bp = std::fma(g_times_h, error, state_1);
      state_1 = std::fma(g_times_h, error, bp);
      state_2 = std::fma(twice_g, bp, state_2);
      return bp;
    }
  };
  BandPass filter_;
  
  DISALLOW_COPY_AND_ASSIGN(Particle);
};

}  // namespace plaits

#endif  // PLAITS_DSP_NOISE_PARTICLE_H_
