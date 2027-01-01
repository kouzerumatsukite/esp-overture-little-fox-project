#include "sounds.h"
static uint32_t next; uint32_t song_rests;
static int32_t loud = 65536, louder; static uint32_t samples;   // the song: 65536 = as loud as it is, so much more with every sample, for so many samples
static void hush(int32_t mix[SIDES][AUDIO_BLOCK], uint32_t count) {
  for (uint32_t i = 0; i < count; ++i) {
    if (samples) { --samples; loud += louder; }
    for (uint32_t side = 0; side < SIDES; ++side) mix[side][i] = (mix[side][i] >> 8) * (loud >> 8);
  }
}
#if SOUNDS_ROOM
static uint32_t space[(__builtin_offsetof(Player, v) + SOUNDS_ROOM * sizeof(Voice) + 3u) / 4u] __attribute__((aligned(8)));
static uint32_t until[SOUNDS_ROOM];
static inline Player *room(void) { uint32_t *p = space; __asm__("" : "+r"(p)); return (Player *)(void *)p; }   // a Player with fewer voices, which the compiler need not know
#define SOUNDS room()
static uint32_t goes_on(uint32_t i, uint32_t block) {   // is there a cue that follows the macro of this voice?
  for (uint32_t k = next; k < cues_many && cues[k].at <= block; ++k)
    if ((cues[k].what & CUE_ON) && (cues[k].how & 255u) + 1u == SOUNDS->v[i].macro) {
      player_go_on(SOUNDS, i, cues[k].what & 0xFFFFu); until[i] = block + (cues[k].how >> 16); return 1;
    }
  return 0;
}
#endif
void cues_start(uint32_t rate_num, uint32_t rate_den, uint32_t volume) {
  next = song_rests = 0; loud = 65536; samples = 0;
#if SOUNDS_ROOM
  for (uint32_t i = 0; i < SOUNDS_ROOM; ++i) until[i] = 0;
  if (!SOUNDS_ACTIVE) return;
  player_start(SOUNDS, bank, rate_num, rate_den, volume);   // the bank has as many voices as there is room for, see music/sound-bank.mjs
  SOUNDS->ended = 1;                                    // and no notes of its own
#else
  (void)rate_num; (void)rate_den; (void)volume;
#endif
}
int32_t cues_block(uint32_t block) {
  int32_t song = -1;
#if SOUNDS_ROOM
  for (uint32_t i = 0; i < SOUNDS_ACTIVE; ++i) if (until[i] && block >= until[i] && !goes_on(i, block)) { until[i] = 0; SOUNDS->v[i].macro = 0; }
#endif
  for (; next < cues_many && cues[next].at <= block; ++next) {
    const Cue *c = &cues[next];
    if (c->what & CUE_SONG) song = (int32_t)(c->what & 0xFFFFu);
    else if (c->what & CUE_PAUSE) song_rests = c->what & 1u;
    else if (c->what & CUE_HUSH) {
      const int32_t to = (int32_t)(c->what & 0xFFFFu) << 8;
      samples = (c->how ? c->how : 1u) * AUDIO_BLOCK; louder = (to - loud) / (int32_t)samples; loud = to - louder * (int32_t)samples;
    }
#if SOUNDS_ROOM
    else if (SOUNDS_ACTIVE && !(c->what & CUE_ON)) {
      uint32_t v = 0;
      for (uint32_t i = 1; i < SOUNDS_ACTIVE; ++i) if (until[i] < until[v]) v = i;
      until[v] = block + (c->how >> 16);
      player_strike(SOUNDS, v, c->what, c->how & 255u, c->how >> 8 & 255u);
    }
#endif
  }
  return song;
}
void sounds_add(int32_t mix[SIDES][AUDIO_BLOCK], uint32_t count) {
  if (samples || loud != 65536) hush(mix, count);
#if SOUNDS_ROOM
  uint32_t any = 0;
  for (uint32_t i = 0; i < SOUNDS_ACTIVE; ++i) any |= until[i];
  if (any) player_add(SOUNDS, mix, count);
#else
#endif
}
