// The demo on the PC: host VIDEO SOUND PLANES [FROM TO]   raw 128x64 bytes per frame (light, not gamma), 50 a second
// PLANES 0: every frame as the scenes make it, before any display sees it: W x H bytes as the eye sees them, then the 16 rows of the scroller (256 bytes)
#include <stdio.h>
#include <stdlib.h>
#include "story.h"
#include "sync.h"
#include "sounds.h"
#include "quant.h"
#if MOVIE
#include "movie.h"
extern const uint32_t movie_pack[], movie_pack_bytes;   // the movie inside, made by studio/export-movie.mjs --c
#endif
void demo_poll(void) {}
int main(int c, char **a) {
  static Player p; static int32_t mix[SIDES][AUDIO_BLOCK]; static uint8_t px[W * H] __attribute__((aligned(4))); static uint32_t rows[16][4]; static Planes shown;
  if (c < 4) return 2;
#if MOVIE
  const uint32_t bad = movie_open(movie_pack, movie_pack_bytes);
  if (bad) { fprintf(stderr, "movie: %s\n", movie_error(bad)); return 1; }
#endif
  FILE *v = fopen(a[1], "wb"), *w = fopen(a[2], "wb");
  const unsigned bits = (unsigned)atoi(a[3]); const double from = c > 4 ? atof(a[4]) : 0, to = c > 5 ? atof(a[5]) : DEMO_MS / 1000.;
  player_start(&p, show_song(0), 625000, 13, 100); cues_start(625000, 13, 100);
  Sync s; sync_start(&s); if (bits) quant_start(bits);
  for (int block = 0; block < to * 100.16; ++block) {
    const int32_t song = cues_block((uint32_t)block); if (song >= 0) { player_start(&p, show_song((uint32_t)song), 625000, 13, 100); sync_song(); }
    player_render(&p, mix, AUDIO_BLOCK); sounds_add(mix, AUDIO_BLOCK); sync_note(&s, &p);
    if (block < from * 100.16) continue;
    for (int i = 0; i < 480; ++i) { const short o = (short)(mix[0][i] >> 12); fwrite(&o, 2, 1, w); }
    if (block & 1) continue;
    demo_picture(px, &s); demo_scroller(rows, &s);
    if (!bits) { fwrite(px, 1, sizeof px, v); fwrite(rows, 1, sizeof rows, v); continue; }
    quant_picture(&shown, px); quant_scroller(&shown, rows);
    uint8_t out[64][128];
    for (int y = 0; y < 64; ++y) for (int x = 0; x < 128; ++x) {
      const int m = 63 - y, page = m >> 3; unsigned l = 0;
      if (page > 5) l = ((uint8_t *)shown.top)[(page - 6) * 128 + x] >> (m & 7) & 1 ? 15 : 0;
      else for (unsigned k = 0; k < bits; ++k) l += (unsigned)(((uint8_t *)shown.planes[k])[page * 128 + x] >> (m & 7) & 1) * (8u >> k);
      out[y][x] = (uint8_t)(page > 5 ? l * 17 : l * 255 / (16u - (16u >> bits)));
    }
    fwrite(out, 1, sizeof out, v);
  }
  return 0;
}
