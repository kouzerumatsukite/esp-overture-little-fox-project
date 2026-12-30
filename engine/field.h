// Alternating physical rows. Driver owns the schedule and commits only on drain.
#pragma once
#include <stdint.h>

enum { FIELD_COHERENT = 1, FIELD_TEMPORAL = 2 };
typedef struct {
  uint32_t policy, first, second, ready, tick;
} FieldSchedule;

static inline void field_reset(FieldSchedule *s, uint32_t refreshed) {
  s->ready = refreshed && s->policy;
  s->second = 0;
}

static inline uint32_t field_select(FieldSchedule *s, uint32_t parity,
                                    uint32_t audio_tick, uint32_t *snapshot_tick) {
  if (!s->ready || parity != (s->first ^ s->second) || !snapshot_tick) return 0;
  if (!s->second || s->policy == FIELD_TEMPORAL) s->tick = audio_tick;
  *snapshot_tick = s->tick;
  return 1;
}

static inline uint32_t field_commit(FieldSchedule *s) {
  s->second ^= 1u;
  return !s->second;
}
