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
// Macro Osc port: decode LPC10 at compile time, never in Render.

#ifndef PLAITS_DSP_SPEECH_LPC_SPEECH_SYNTH_DECODER_H_
#define PLAITS_DSP_SPEECH_LPC_SPEECH_SYNTH_DECODER_H_

#include "plaits/dsp/speech/lpc_speech_synth_controller.h"

namespace plaits {
namespace lpc_decoder {

constexpr uint8_t energy_lut_[16] = {
  0x00, 0x02, 0x03, 0x04, 0x05, 0x07, 0x0a, 0x0f,
  0x14, 0x20, 0x29, 0x39, 0x51, 0x72, 0xa1, 0xff
};

constexpr uint8_t period_lut_[64] = {
  0, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27, 28, 29, 30, 31,
 32, 33, 34, 35, 36, 37, 38, 39, 40, 41, 42, 43, 45, 47, 49, 51, 53,
 54, 57, 59, 61, 63, 66, 69, 71, 73, 77, 79, 81, 85, 87, 92, 95, 99,
 102, 106, 110, 115, 119, 123, 128, 133, 138, 143, 149, 154, 160
};

constexpr int16_t k0_lut_[32] = {
  -32064, -31872, -31808, -31680, -31552, -31424, -31232, -30848,
  -30592, -30336, -30016, -29696, -29376, -28928, -28480, -27968,
  -26368, -24256, -21632, -18368, -14528, -10048,  -5184,      0,
    5184,  10048,  14528,  18368,  21632,  24256,  26368,  27968
};

constexpr int16_t k1_lut_[32] = {
  -20992, -19328, -17536, -15552, -13440, -11200,  -8768,  -6272,
  -3712,   -1088,   1536,   4160,   6720,   9216,  11584,  13824,
  15936,   17856,  19648,  21248,  22656,  24000,  25152,  26176,
  27072,   27840,  28544,  29120,  29632,  30080,  30464,  32384
};

constexpr int8_t k2_lut_[16] = {
-110, -97, -83, -70, -56, -43, -29, -16, -2, 11, 25, 38, 52, 65, 79, 92
};

constexpr int8_t k3_lut_[16] = {
-82, -68, -54, -40, -26, -12, 1, 15, 29, 43, 57, 71, 85, 99, 113, 126
};

constexpr int8_t k4_lut_[16] = {
 -82, -70, -59, -47, -35, -24, -12, -1, 11, 23, 34, 46, 57, 69, 81, 92
};

constexpr int8_t k5_lut_[16] = {
  -64, -53, -42, -31, -20, -9, 3, 14, 25, 36, 47, 58, 69, 80, 91, 102
};

constexpr int8_t k6_lut_[16] = {
  -77, -65, -53, -41, -29, -17, -5, 7, 19, 31, 43, 55, 67, 79, 90, 102
};

constexpr int8_t k7_lut_[8] = {
-64, -40, -16, 7, 31, 55, 79, 102
};

constexpr int8_t k8_lut_[8] = {
  -64, -44, -24, -4, 16, 37, 57, 77
};

constexpr int8_t k9_lut_[8] = {
  -51, -33, -15, 4, 22, 32, 59, 77
};

// Bytes are read low bit first, but the first bit of a field is its MSB.
// Each word starts on a byte boundary, after any stop-code padding.
class BitStream {
 public:
  constexpr explicit BitStream(const uint8_t* data) : data_(data) { }

  constexpr uint8_t GetBits(int count) {
    uint8_t value = 0;
    while (count--) {
      value = (value << 1) | ((data_[bit_ / 8] >> (bit_ % 8)) & 1);
      ++bit_;
    }
    return value;
  }

  constexpr size_t bytes_read() const { return (bit_ + 7) / 8; }

 private:
  const uint8_t* data_;
  size_t bit_ = 0;
};

// Scratch limits from the original decoder. Exceeding either array bound
// fails constant evaluation instead of overflowing a buffer at playback.
struct Scratch {
  LPCSpeechSynth::Frame frames[1024];
  int boundaries[32];
  int num_frames;
  int num_words;
};

constexpr size_t DecodeWord(const uint8_t* data, Scratch& bank) {
  BitStream bitstream(data);
  LPCSpeechSynth::Frame frame{};

  while (true) {
    int energy = bitstream.GetBits(4);
    if (energy == 0) {
      frame.energy = 0;
    } else if (energy == 0xf) {
      break;
    } else {
      frame.energy = energy_lut_[energy];
      bool repeat = bitstream.GetBits(1);
      frame.period = period_lut_[bitstream.GetBits(6)];
      if (!repeat) {
        frame.k0 = k0_lut_[bitstream.GetBits(5)];
        frame.k1 = k1_lut_[bitstream.GetBits(5)];
        frame.k2 = k2_lut_[bitstream.GetBits(4)];
        frame.k3 = k3_lut_[bitstream.GetBits(4)];
        if (frame.period) {
          frame.k4 = k4_lut_[bitstream.GetBits(4)];
          frame.k5 = k5_lut_[bitstream.GetBits(4)];
          frame.k6 = k6_lut_[bitstream.GetBits(4)];
          frame.k7 = k7_lut_[bitstream.GetBits(3)];
          frame.k8 = k8_lut_[bitstream.GetBits(3)];
          frame.k9 = k9_lut_[bitstream.GetBits(3)];
        }
      }
    }
    bank.frames[bank.num_frames++] = frame;
  }
  return bitstream.bytes_read();
}

template<size_t N>
constexpr Scratch Decode(const uint8_t (&data)[N]) {
  Scratch bank{};
  size_t offset = 0;
  while (offset < N) {
    bank.boundaries[bank.num_words++] = bank.num_frames;
    offset += DecodeWord(data + offset, bank);
  }
  bank.boundaries[bank.num_words] = bank.num_frames;
  return bank;
}

template<int Frames, int Words>
struct Bank {
  static_assert(Frames * sizeof(LPCSpeechSynth::Frame) >= kFmOffset + kFmHistory,
                "Speech bank too short for the SixOp transition");
  // PlayFrame reads frame[i + 1] even with interpolation disabled.
  LPCSpeechSynth::Frame frames[Frames + 1];
  int boundaries[Words + 1];

  constexpr LPCSpeechSynthWordBankData view() const {
    return { Frames, Words, boundaries, frames };
  }
};

// Only the exact-size tables and one lookahead frame go in the image.
template<const auto& data>
constexpr auto MakeBank() {
  constexpr auto decoded = Decode(data);
  Bank<decoded.num_frames, decoded.num_words> bank{};
  for (int i = 0; i < decoded.num_frames; ++i) {
    bank.frames[i] = decoded.frames[i];
  }
  for (int i = 0; i <= decoded.num_words; ++i) {
    bank.boundaries[i] = decoded.boundaries[i];
  }
  return bank;
}

}  // namespace lpc_decoder
}  // namespace plaits

#endif  // PLAITS_DSP_SPEECH_LPC_SPEECH_SYNTH_DECODER_H_
