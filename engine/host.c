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
#if MOVIE
// host --check FILE [--fail-read N]: the checks of movie_open() on the file in memory, and the same checks through a reader of
// 256 bytes at a time (movie_check_source(), as for a file on LittleFS), whose Nth read fails if N is given. Prints both verdicts.
// Exit 0: both accept; 1: both refuse with the same verdict; 3: they disagree; 2: the file cannot be read.
typedef struct { FILE *f; uint32_t calls, fail; } CheckFile;
static int check_read(void *ctx, uint32_t at, void *to, uint32_t n) {
  CheckFile *k = ctx;
  if (++k->calls == k->fail) return 0;
  return !fseek(k->f, (long)at, SEEK_SET) && fread(to, 1, n, k->f) == n;
}
static int check_movie(const char *name, uint32_t fail) {
  FILE *f = fopen(name, "rb"); long n; uint32_t *w = NULL;
  if (!f || fseek(f, 0, SEEK_END) || (n = ftell(f)) <= 0 || (unsigned long)n > UINT32_MAX || fseek(f, 0, SEEK_SET) ||
      !(w = malloc((size_t)n)) || fread(w, 1, (size_t)n, f) != (size_t)n) { if (f) fclose(f); free(w); fprintf(stderr, "movie: cannot read %s\n", name); return 2; }
  const uint32_t mapped = fail ? MOVIE_BAD_READ : movie_open(w, (uint32_t)n), mapped_line = fail ? 0 : movie_fail_line;
  CheckFile k = {f, 0, fail}; TlfsSource src = {&k, check_read, (uint32_t)n}; uint8_t scratch[TLFS_READ_CHUNK]; uint32_t reads = 0;
  const uint32_t streamed = movie_check_source(&src, scratch, &reads), streamed_line = movie_fail_line;
  printf("mapped: %s (line %u)\nstreamed: %s (line %u), %u reads of at most %u bytes\n", movie_error(mapped), mapped_line,
         movie_error(streamed), streamed_line, reads, TLFS_READ_CHUNK);
  fclose(f); free(w);
  if (fail) return streamed == MOVIE_BAD_READ ? 1 : 3;
  return mapped != streamed || mapped_line != streamed_line ? 3 : mapped ? 1 : 0;
}
#endif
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
  if (c > 2 && !strcmp(a[1], "--check")) return check_movie(a[2], c > 4 && !strcmp(a[3], "--fail-read") ? (uint32_t)strtoul(a[4], 0, 10) : 0);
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
#ifdef MOVIE_TRACK
  const char *roles_file = NULL;                         // host [--movie FILE] --roles FILE VIDEO SOUND PLANES: which pictures of the code did the show use?
  const char *dots_file = NULL;                          // --dots FILE: how many words of dots were read for each picture of each scene
  const int far_report = getenv("FAR_REPORT") != NULL;   // tells on stderr how many lines of far dots the chip would fetch for a picture
  if (c > 2 && !strcmp(a[1], "--roles")) { roles_file = a[2]; a += 2; c -= 2; }
  if (c > 2 && !strcmp(a[1], "--dots")) { dots_file = a[2]; a += 2; c -= 2; }
  const char *unpacks_file = NULL;                       // --unpacks FILE: the same for squares that were unpacked, with the room of the chip
  if (c > 2 && !strcmp(a[1], "--unpacks")) { unpacks_file = a[2]; a += 2; c -= 2; }
  movie_as_chip = unpacks_file != NULL || getenv("AS_CHIP") != NULL;
  if (dots_file && !(movie_seen_words = calloc(bytes / 4u, 4u))) return 1;
  if (unpacks_file && !(movie_unpacked_words = calloc(bytes / 4u, 4u))) return 1;
  uint32_t doubled = 0, not_doubled = 0;
  uint32_t far_most = 0, far_when = 0, far_pictures = 0, far_any = 0;
#endif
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
    if (song_rests) memset(mix, 0, sizeof mix); else player_render(&p, mix, AUDIO_BLOCK);
    sounds_add(mix, AUDIO_BLOCK); sync_note(&s, &p);
    if (block < from * 100.16) continue;
    for (int i = 0; i < 480; ++i) { const short o = (short)(mix[0][i] >> 12); fwrite(&o, 2, 1, w); }
    if (block & 1) continue;
#if MOVIE && defined(MOVIE_TRACK)
    const uint32_t far_before = movie_far_lines;
#endif
#if MOVIE_DOUBLE
    static int big = -1; if (big < 0) big = getenv("DOUBLE") != NULL;   // DOUBLE=1: pictures of 256 x 96, as on a big screen
    if (big) {
      const int can = demo_can_double(&s); if (can) ++doubled; else ++not_doubled; if (!can) demo_picture(px, &s);
      for (uint32_t k = 0; k < 4u; ++k) {
        static uint16_t out[24][2 * W]; static uint32_t both[2][24 * 2 * W]; static int fields = -1; if (fields < 0) fields = getenv("FIELDS") != NULL;
        if (can && fields) {                               // FIELDS=1: the same from its even and its odd rows
          if (!(k & 1u)) for (uint32_t f = 0; f < 2u; ++f) { demo_double(px, &s, k >> 1, f + 1u); memcpy(both[f], px, sizeof both[f]); }
          for (uint32_t y = 0; y < 24u; ++y) memcpy(px + y * 2u * W, both[y & 1u] + ((k & 1u) * 12u + (y >> 1)) * 2u * W, 2u * W * sizeof *px);
        } else if (can) demo_double(px, &s, k, 0);
        for (uint32_t y = 0; y < 24u; ++y) for (uint32_t x = 0; x < 2u * W; ++x) out[y][x] = (uint16_t)rgb888_to565(can ? px[y * 2u * W + x] : px[(k * 24u + y) / 2u * W + x / 2u]);
        fwrite(out, 1, sizeof out, v);
      }
      demo_scroller(rows, &s); fwrite(rows, 1, sizeof rows, v); ++far_pictures; continue;
    }
#endif
    demo_picture(px, &s); demo_scroller(rows, &s);
#if MOVIE && defined(MOVIE_TRACK)
    const uint32_t fetched = movie_far_lines - far_before; ++far_pictures; far_any += fetched != 0;
    if (fetched > far_most) { far_most = fetched; far_when = s.ms; }
    if (far_report && getenv("FAR_REPORT")[0] == '2') fprintf(stderr, "%u %u\n", s.ms, fetched);
#endif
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
#ifdef MOVIE_TRACK
  if (roles_file) {
    FILE *r = fopen(roles_file, "w"); if (!r) return 1;
    for (uint32_t i = 1; i < MOVIE_ROLE_COUNT; ++i) if (movie_role_used[i]) fprintf(r, "%u\n", i);
    fclose(r);
  }
  for (uint32_t which = 0; which < 2u; ++which) {
    const char *const file = which ? unpacks_file : dots_file; uint32_t *const words = which ? movie_unpacked_words : movie_seen_words;
    if (!file) continue;
    FILE *r = fopen(file, "w"); if (!r) return 1;
    for (uint32_t i = 0; i < movie.scenes_many; ++i) {
      const uint32_t *art = movie_words(movie.scenes[i * 24u + 22u]);
      for (uint32_t k = 0; k < art[3]; ++k) fprintf(r, "%u %u %u\n", i, k, words[art[2] / 4u + k * 5u]);
    }
    fclose(r); free(words);
  }
  movie_seen_words = movie_unpacked_words = NULL;
  if (far_report && doubled) fprintf(stderr, "double: %u pictures, %u not\n", doubled, not_doubled);
  if (far_report && movie.packed) fprintf(stderr, "squares: %.1f unpacked for a picture\n", (double)movie_unpacked / far_pictures);
  if (far_report) fprintf(stderr, "far dots: %u of %u pictures fetch some, %.1f lines each, at most %u (at %u ms)\n", far_any, far_pictures, far_any ? (double)movie_far_lines / far_any : 0., far_most, far_when);
#endif
  free(owned_movie);
#endif
  return 0;
}
