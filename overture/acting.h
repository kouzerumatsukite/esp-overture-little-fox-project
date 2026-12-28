#pragma once
#include <stdint.h>

// All motion is a function of the show clock, including after a seek.
// The front sheets have open eyes in frames 0-4 and 7, closed in 5-6.
static inline uint32_t acting_idle_frame(uint32_t ms, uint32_t who) {
  const uint32_t t = ms + (who ? 1370u : 0u);
  const uint32_t cycle = t / 3600u, phase = t % 3600u;
  const uint32_t blink = 1700u + (cycle * 73u % 800u);
  if (phase >= blink && phase < blink + 260u) {
    const uint32_t p = phase - blink;
    return p < 80u || p >= 180u ? 5u : 6u;
  }
  const uint32_t sway = (t / 350u) % 10u;
  return sway <= 4u ? sway : sway == 5u ? 7u : 10u - sway;
}

// One pixel of breathing, with a stationary paw baseline.
static inline int32_t acting_sleep_scale(uint32_t ms, uint32_t who) {
  const uint32_t t = (ms + (who ? 1180u : 0u)) % 3200u;
  return t >= 1100u && t < 2500u ? 250 : 256;
}
