// Copyright 2021 Emilie Gillet. MIT License (see file headers in this folder).
//
// Macro Osc port: replaced the STM32 flash-backed user-data storage with a stub.
// No custom wavetables or DX7 banks are uploaded through the audio input, so ptr() always
// returns NULL. The six-op engines then fall back to the built-in fm_patches_table
// banks (see Voice::Render).

#ifndef PLAITS_USER_DATA_H_
#define PLAITS_USER_DATA_H_

#include "stmlib/stmlib.h"

namespace plaits {

class UserData {
 public:
  enum {
    SIZE = 0x1000
  };

  UserData() { }
  ~UserData() { }

  inline const uint8_t* ptr(int slot) const {
    (void)slot;
    return NULL;
  }

  inline bool Save(uint8_t* rx_buffer, int slot) {
    (void)rx_buffer;
    (void)slot;
    return false;
  }
};

}  // namespace plaits

#endif  // PLAITS_USER_DATA_H_
