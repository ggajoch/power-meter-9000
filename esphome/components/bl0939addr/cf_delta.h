#pragma once
#include <stdint.h>
#include <stdlib.h>

namespace esphome {
namespace bl0939 {

// Returned by cf_delta() when a reading fits neither a normal step nor a chip reset.
static const int32_t CF_CORRUPT = INT32_MIN;

// BL0939 CFA_CNT/CFB_CNT are 24-bit unsigned pulse counters that count
// algebraically (positive power adds, negative power subtracts) and wrap at 2^24.
// Returns the signed pulse delta between two consecutive readings.
// A |delta| above max_delta cannot happen in one interval. If `now` itself is within
// max_delta, the chip reset its counter (brownout) and restarted from 0, so `now` is the delta.
// Otherwise the frame is corrupt: the 8-bit sum checksum misses two flipped MSBs
// (+128 +128 = 256), and a flipped bit 23 of CF_CNT reads as a 2^23-pulse (~851 kWh) jump.
// ponytail: reset vs wrap told apart by plausibility only; ambiguous when prev is
// within max_delta of 2^24, error bounded by max_delta pulses.
inline int32_t cf_delta(uint32_t prev, uint32_t now, int32_t max_delta) {
  int32_t d = (int32_t) ((now - prev) << 8) >> 8;  // sign-extend 24-bit difference
  if (abs(d) <= max_delta)
    return d;
  int32_t r = (int32_t) (now << 8) >> 8;
  return abs(r) <= max_delta ? r : CF_CORRUPT;
}

}  // namespace bl0939
}  // namespace esphome
