// The demo on the PC: host VIDEO SOUND PLANES [FROM TO]   raw 128x64 bytes per frame (light, not gamma), 50 a second
// PLANES 0: every frame as the scenes make it, before any display sees it: W x H bytes as the eye sees them, then the 16 rows of the scroller (256 bytes)
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "story.h"
#if COLOR_ART
#include "color888.h"
#endif
#include "sync.h"
#include "sounds.h"
#include "quant.h"
#if MOVIE
#include "movie.h"
extern const uint32_t movie_pack[], movie_pack_bytes;   // the movie inside, made by studio/export-movie.mjs --c
#endif
void demo_poll(void) {}
int main(int c, char **a) {
  static Player p; static int32_t mix[SIDES][AUDIO_BLOCK]; static DemoPixel px[W * H] __attribute__((aligned(4))); static uint32_t rows[16][4];
#if !COLOR_ART
  static Planes shown;
#endif
#if MOVIE
  uint32_t *owned_movie = NULL;
  // Development only until R2 finishes validation. Keep the external package
  // alive throughout playback, exactly like the embedded movie.
  const uint32_t *pack = movie_pack; uint32_t bytes = movie_pack_bytes;
  if (c > 1 && !strcmp(a[1], "--movie")) {
    if (c < 6) { fprintf(stderr, "host --movie FILE VIDEO SOUND PLANES [FROM TO]\n"); return 2; }
    FILE *f = fopen(a[2], "rb"); long n;
    if (!f || fseek(f, 0, SEEK_END) || (n = ftell(f)) <= 0 || (unsigned long)n > UINT32_MAX || fseek(f, 0, SEEK_SET) ||
        !(owned_movie = malloc((size_t)n)) || fread(owned_movie, 1, (size_t)n, f) != (size_t)n) {
      if (f) fclose(f);
      free(owned_movie); fprintf(stderr, "movie: cannot read %s\n", a[2]); return 1;
    }
    fclose(f); pack = owned_movie; bytes = (uint32_t)n;
    a += 2; c -= 2;
  }
  const uint32_t bad = movie_open(pack, bytes);
  if (bad) { fprintf(stderr, "movie: %s\n", movie_error(bad)); free(owned_movie); return 1; }
#endif
  if (c < 4) return 2;
#if COLOR_ART
  if (atoi(a[3])!=0) { fprintf(stderr,"Color host expects PLANES=0 (RGB565 pixels + text rows)\n"); return 2; }
#endif
  FILE *v = fopen(a[1], "wb"), *w = fopen(a[2], "wb");
  if (!v || !w) { if (v) fclose(v); if (w) fclose(w);
#if MOVIE
    free(owned_movie);
#endif
    return 1; }
  const unsigned bits = (unsigned)atoi(a[3]); const double from = c > 4 ? atof(a[4]) : 0, to = c > 5 ? atof(a[5]) :
#if MOVIE
    movie.ms / 1000.;
#else
    DEMO_MS / 1000.;
#endif
  player_start(&p, show_song(0), 625000, 13, 100); cues_start(625000, 13, 100);
  Sync s; sync_start(&s); if (bits) quant_start(bits);
  for (int block = 0; block < to * 100.16; ++block) {
    const int32_t song = cues_block((uint32_t)block); if (song >= 0) { player_start(&p, show_song((uint32_t)song), 625000, 13, 100); sync_song(); }
    player_render(&p, mix, AUDIO_BLOCK); sounds_add(mix, AUDIO_BLOCK); sync_note(&s, &p);
    if (block < from * 100.16) continue;
    for (int i = 0; i < 480; ++i) { const short o = (short)(mix[0][i] >> 12); fwrite(&o, 2, 1, w); }
    if (block & 1) continue;
    demo_picture(px, &s); demo_scroller(rows, &s);
    if (!bits) {
#if COLOR_ART
      uint8_t line[W*2];
      for (unsigned y=0; y<H; ++y) {
        for (unsigned x=0; x<W; ++x) {
          uint16_t c = rgb888_to565(px[y*W+x]);
          line[x*2] = (uint8_t)c;
          line[x*2+1] = (uint8_t)(c>>8);
        }
        fwrite(line,1,sizeof line,v);
      }
#else
      fwrite(px,1,sizeof px,v);
#endif
      fwrite(rows,1,sizeof rows,v);
      continue;
    }
#if !COLOR_ART
    quant_picture(&shown, px); quant_scroller(&shown, rows);
    uint8_t out[64][128];
    for (int y = 0; y < 64; ++y) for (int x = 0; x < 128; ++x) {
      const int m = 63 - y, page = m >> 3; unsigned l = 0;
      if (page > 5) l = ((uint8_t *)shown.top)[(page - 6) * 128 + x] >> (m & 7) & 1 ? 15 : 0;
      else for (unsigned k = 0; k < bits; ++k) l += (unsigned)(((uint8_t *)shown.planes[k])[page * 128 + x] >> (m & 7) & 1) * (8u >> k);
      out[y][x] = (uint8_t)(page > 5 ? l * 17 : l * 255 / (16u - (16u >> bits)));
    }
    fwrite(out, 1, sizeof out, v);
#endif
  }
  fclose(v); fclose(w);
#if MOVIE
  free(owned_movie);
#endif
  return 0;
}
