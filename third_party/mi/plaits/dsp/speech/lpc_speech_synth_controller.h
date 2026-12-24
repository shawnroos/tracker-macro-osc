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
// Feeds frames to the LPC10 speech synth.

#ifndef PLAITS_DSP_SPEECH_LPC_SPEECH_SYNTH_CONTROLLER_H_
#define PLAITS_DSP_SPEECH_LPC_SPEECH_SYNTH_CONTROLLER_H_

#include "plaits/dsp/speech/lpc_speech_synth.h"
#include "stmlib/utils/buffer_allocator.h"

namespace plaits {

const int kLPCSpeechSynthNumVowels = 5;
const int kLPCSpeechSynthNumConsonants = 10;
const int kLPCSpeechSynthNumPhonemes = \
    kLPCSpeechSynthNumVowels + kLPCSpeechSynthNumConsonants;
const float kLPCSpeechSynthFPS = 40.0f;

// Plaits models share the voice's scratch RAM. SixOpEngine::Render reads
// one block of acc_buffer_ before writing it, immediately after its four
// temporary buffers. A bank load used to leave decoded frame bytes there.
// Preserve that one block so a live Speech -> FM switch sounds identical.
constexpr size_t kFmOffset = 4 * kMaxBlockSize * sizeof(float);
constexpr size_t kFmHistory = kBlockSize * sizeof(float);

struct LPCSpeechSynthWordBankData {
  int num_frames;
  int num_words;
  const int* word_boundaries;
  const LPCSpeechSynth::Frame* frames;
};

class LPCSpeechSynthWordBank {
 public:
  LPCSpeechSynthWordBank() { }
  ~LPCSpeechSynthWordBank() { }

  void Init(
      const LPCSpeechSynthWordBankData* word_banks,
      int16_t num_banks,
      stmlib::BufferAllocator* allocator);
  
  bool Load(int index);
  void Reset();
  
  inline int num_frames() const { return current_.num_frames; }
  inline const LPCSpeechSynth::Frame* frames() const { return current_.frames; }

  inline void GetWordBoundaries(float address, int* start, int* end) {
    const int count = current_.num_words;
    if (count == 0) {
      *start = *end = -1;
    } else {
      int word = static_cast<int>(address * static_cast<float>(count));
      if (word >= count) {
        word = count - 1;
      }
      *start = current_.word_boundaries[word];
      *end = current_.word_boundaries[word + 1] - 1;
    }
  }

 private:
  const LPCSpeechSynthWordBankData* word_banks_;
  uint8_t* shared_scratch_;
  // Keep the original ARM voice layout, including the models after Speech.
  int16_t num_banks_;
  int16_t loaded_bank_;
  LPCSpeechSynthWordBankData current_;
};

class LPCSpeechSynthController {
 public:
  LPCSpeechSynthController() { }
  ~LPCSpeechSynthController() { }
  
  void Init(LPCSpeechSynthWordBank* word_bank);
  
  void Render(
      bool free_running,
      bool trigger,
      int bank,
      float frequency,
      float prosody_amount,
      float speed,
      float address,
      float formant_shift,
      float gain,
      float* excitation,
      float* output,
      size_t size);
  
 private:
  float clock_phase_;
  float sample_[2];
  float next_sample_[2];
  float gain_;
  LPCSpeechSynth synth_;

  int playback_frame_;
  int last_playback_frame_;

 public:
  // Macro Osc port: true while a triggered word still has frames left to start,
  // including silent frames inside it. Not remaining_frame_samples_: after a
  // word ends, Render keeps replaying the stop frame and refilling that counter.
  inline bool word_playing() const {
    return playback_frame_ != -1 && playback_frame_ < last_playback_frame_;
  }

 private:
  size_t remaining_frame_samples_;

  LPCSpeechSynthWordBank* word_bank_;
  
  static const LPCSpeechSynth::Frame phonemes_[kLPCSpeechSynthNumPhonemes];
  
  DISALLOW_COPY_AND_ASSIGN(LPCSpeechSynthController);
};

};  // namespace plaits

#endif  // PLAITS_DSP_SPEECH_LPC_SPEECH_SYNTH_CONTROLLER_H_
