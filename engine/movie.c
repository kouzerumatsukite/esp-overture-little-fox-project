// Opens a movie package (.tlfsmovie): checks it, then points the view of engine/movie.h at it. The bytes stay where they are
// (memory on the PC, mapped flash on the chip); only the active song and bank headers are copied, because the player wants Song with pointers.
// Nothing here writes into the movie, and a movie that fails a check changes nothing. docs/espmovie-format.md has the layout.
#include "movie.h"
#if MOVIE
#include "player.h"
#include "esptb.h"
#include "layers.h"
#include "show.h"
#if CACHE_MOVIE
#include "board.h"
#include "tlfs-layout.h"
#endif
#ifdef MOVIE_TRACK
#include <string.h>
#include "tlfs-layout.h"
#endif

MovieView movie;
const Art movie_no_art FLASH = {.w = 1, .h = 1};           // for a picture that the movie left out
const uint32_t movie_no_words[16] FLASH = {0};
#ifdef MOVIE_TRACK
uint8_t movie_role_used[MOVIE_ROLE_COUNT];
#endif
uint32_t movie_world_w, movie_world_h, movie_things, movie_beats, movie_beat_step;
const uint32_t *world_cells, *world_path, *beat_ms, *letter_widths;
const Thing *world_things;
const Effect *effect; const Say *story; const Step *walk; const Heaven *heaven; const Shout *shouts; const Show *shows;
uint32_t effect_many, story_many, walk_many, heaven_many, shouts_many, shows_many;
static Song active_song SPARE, bank_song SPARE; // whole words, filled before use
static const uint32_t *song_records;

static const char *const errors[MOVIE_ERRORS] = {"fine", "its size is wrong", "it is no movie", "it is a version that this player does not know",
  "its header is broken", "its checksum is wrong", "its list of sections is broken", "a section is broken", "a section is missing",
  "a record points outside", "a picture that the player needs is missing", "a song is broken", "it needs more than the player has room for",
  "it cannot be read"};
const char *movie_error(uint32_t code) { return code < MOVIE_ERRORS ? errors[code] : "?"; }

// ---- Far pictures ----
// Lines of 128 bytes of the flash, each behind its number: 0 = empty. A line that is wanted again is still there, unless another one has taken
// its place. Four of them are always there, for a scene that changes into another one; else the picture of that change lends its room.
#if CACHE_MOVIE || defined(MOVIE_TRACK)
#define FAR_WORDS 32u
#define FAR_LINE (FAR_WORDS + 1u)
#define FAR_OWN 4u
#if COLOR_ART
static uint32_t far_own[FAR_OWN * FAR_LINE];
#else
static uint32_t far_own[FAR_OWN * FAR_LINE] SPARE;         // the OLED player has less ordinary memory left, and more of the other
#endif
static uint32_t *far_lines = far_own, far_mask = FAR_OWN - 1u;
#if COLOR_ART
static uint32_t *colors; static const uint32_t *colors_of;
const uint32_t *movie_colors(const uint32_t *palette) {
  if (!colors || palette == colors_of) return colors;
  for (uint32_t i = 0; i < 256u; ++i) ((volatile uint32_t *)colors)[i] = rgb565_to888(palette[i]);
#if MOVIE_DOUBLE
  *(volatile uint32_t *)colors = 0x1000000u;               // the see-through one
#endif
  colors_of = palette; return colors;
}
#endif
#if COLOR_ART
static uint32_t square_slots, square_turn, *square_room;
static void squares_forget(void);
#endif
#if MOVIE_DOUBLE
static uint32_t *lines;
uint32_t *movie_lines(void) { return lines; }
#endif
void movie_far_room(uint32_t *room, uint32_t words) {
#if COLOR_ART
  if (movie.packed) {                                      // squares and colors, and nothing else
    if (room == square_room) return;
    colors = words >= 256u ? room + words - 256u : 0; colors_of = 0; square_room = room; square_slots = 0;
#if MOVIE_DOUBLE
    lines = colors && words >= 256u + 3u * MOVIE_LINE + 257u ? room + words - 256u - 3u * MOVIE_LINE : 0; if (lines) words -= 3u * MOVIE_LINE;
#endif
    if (colors) for (uint32_t left = words - 256u; left >= 257u; left -= 257u) room[square_slots++ * 257u] = 0;
    squares_forget(); return;
  }
#endif
  uint32_t many = FAR_OWN;                                 // a power of two: the chip cannot divide
  if (!room || words < FAR_OWN * FAR_LINE) room = far_own; else while (many * 2u * FAR_LINE <= words) many *= 2u;
  if (far_lines == room && far_mask == many - 1u) return;
#if COLOR_ART
  colors = room != far_own && words >= many * FAR_LINE + 256u ? room + words - 256u : 0; colors_of = 0;
#endif
  far_lines = room; far_mask = many - 1u; for (uint32_t i = 0; i < many; ++i) room[i * FAR_LINE] = 0;
}
#ifdef MOVIE_TRACK
uint32_t *movie_seen_words, movie_far_lines, movie_unpacked, *movie_unpacked_words, movie_as_chip; const uint32_t *movie_now;
static uint32_t far_bytes;                                 // the movie lies in memory on the PC, but the lines are those of the chip
static int far_fetch(uint32_t at, uint32_t *to) {
  const uint32_t off = at - TLFS_LAYOUT_DATA_START, n = off < far_bytes ? far_bytes - off : 0;
  ++movie_far_lines; memcpy(to, (const uint8_t *)movie.base + off, n < FAR_WORDS * 4u ? n : FAR_WORDS * 4u); return 0;
}
#else
static int far_fetch(uint32_t at, uint32_t *to) { return flash_read(at, to, FAR_WORDS * 4u); }
#endif
// Where a word of the movie is, wherever it lies, and how many follow it there
static const uint32_t *far_dots(uint32_t off, uint32_t *many) {
  const uint32_t at = TLFS_LAYOUT_DATA_START + off;
  if (at < TLFS_LAYOUT_MAPPED_END) {
    *many = (TLFS_LAYOUT_MAPPED_END - at) >> 2;
#ifdef MOVIE_TRACK
    return movie.base + (off >> 2);
#else
    return flash_window(at);
#endif
  }
  const uint32_t line = at / (FAR_WORDS * 4u), x = at >> 2 & (FAR_WORDS - 1u); uint32_t *const l = far_lines + (line & far_mask) * FAR_LINE; *many = FAR_WORDS - x;
  if (l[0] != line) {
    uint32_t got[FAR_WORDS]; l[0] = 0;                     // the flash routine of the ROM wants ordinary memory
    if (far_fetch(line * FAR_WORDS * 4u, got)) return 0;   // see-through
    for (uint32_t i = 0; i < FAR_WORDS; ++i) ((volatile uint32_t *)l)[1u + i] = got[i];
    l[0] = line;
  }
  return l + 1u + x;
}
static uint32_t far_at(uint32_t off) { uint32_t many; const uint32_t *const p = far_dots(off, &many); return p ? *p : 0; }
#else
static uint32_t far_at(uint32_t off) { return movie.base[off >> 2]; }   // the movie lies inside the program: all of it can be looked at
void movie_far_room(uint32_t *room, uint32_t words) { (void)room; (void)words; }
#if COLOR_ART
const uint32_t *movie_colors(const uint32_t *palette) { (void)palette; return 0; }
#endif
#endif

// ---- Pictures in squares ----
#if MOVIE_SQUARES_TOO
static uint32_t square_in[256], square_dots[256], square_held;   // ordinary memory to unpack in, and the square that is still in it
static const uint32_t *square_table; static uint32_t square_shift, square_wide, square_mask;
typedef struct { uint32_t piece; const uint32_t *dots; } Square;
static Square square_a, square_b;                          // the last two: rows of a picture often alternate between them
static void squares_forget(void) { square_a = square_b = (Square){MOVIE_NONE, 0}; square_held = square_turn = 0; }
uint32_t movie_squares(const uint32_t *table, uint32_t w) {
  if (table != square_table || square_a.piece == MOVIE_NONE) {
    square_table = table; square_shift = 3; while (4u << square_shift < w) ++square_shift;
    square_wide = (w + 31u) >> 5; square_mask = (1u << square_shift) - 1u; square_a = square_b = (Square){MOVIE_NONE, 0};
  }
  return 4u << square_shift;
}
#define BYTES_OF_FOUR MOVIE_DOUBLE                         // four bytes in a go: quicker, where there is room for the program
// What studio/squares.mjs says. Stops at the end of either side: a movie that was damaged shows a wrong picture, and nothing else happens
static __attribute__((noinline)) void square_unpack(const uint8_t *s, const uint8_t *end, uint8_t *d) {
  uint8_t *const from = d, *const full = d + 1024;
  while (s < end) {
    const uint32_t t = *s++; uint32_t n = t >> 4 & 7u, b;
    if (n == 7u) do { if (s >= end) return; b = *s++; n += b; } while (b == 255u);
    if (n > (uint32_t)(full - d) || n > (uint32_t)(end - s)) return;
    for (; BYTES_OF_FOUR && n >= 4u; n -= 4u, d += 4, s += 4) { d[0] = s[0]; d[1] = s[1]; d[2] = s[2]; d[3] = s[3]; }
    while (n--) *d++ = *s++;
    if (d == full || end - s < 2 - (int)(t >> 7)) return;
    uint32_t back = *s++ + 1u; if (!(t & 128u)) back += (uint32_t)*s++ << 8;
    n = (t & 15u) + 3u; if (n == 18u) do { if (s >= end) return; b = *s++; n += b; } while (b == 255u);
    if (back > (uint32_t)(d - from) || n > (uint32_t)(full - d)) return;
    const uint8_t *old = d - back;
    for (; BYTES_OF_FOUR && n >= 4u; n -= 4u, d += 4, old += 4) { d[0] = old[0]; d[1] = old[1]; d[2] = old[2]; d[3] = old[3]; }   // in this order: the two may overlap
    while (n--) *d++ = *old++;
  }
}
static __attribute__((noinline)) const uint32_t *square_find(uint32_t piece) {
  const uint32_t t = square_table[piece], where = (t & 0xFFFFFu) + 1u, n = t >> 20; if (!n) return 0;
#if MOVIE_DOUBLE
  static uint8_t hint[32]; uint8_t *const last = hint + (where / 64u & 31u);   // where it was the last time
  if (*last < square_slots && square_room[*last * 257u] == where) return square_room + *last * 257u + 1u;
  for (uint32_t i = 0; i < square_slots; ++i) if (square_room[i * 257u] == where) { *last = (uint8_t)i; return square_room + i * 257u + 1u; }
#else
  for (uint32_t i = 0; i < square_slots; ++i) if (square_room[i * 257u] == where) return square_room + i * 257u + 1u;
#endif
  if (square_held != where) {
    uint32_t *const in = n >= 1024u ? square_dots : square_in; const uint32_t off = movie.far + (where - 1u) * 4u;
    square_held = 0;
#ifdef MOVIE_TRACK
    memcpy(in, (const uint8_t *)movie.base + off, (n + 3u) & ~3u); ++movie_unpacked; if (movie_unpacked_words) ++movie_unpacked_words[movie_now - movie.base];
#else
    if (flash_read(TLFS_LAYOUT_DATA_START + off, in, (n + 3u) & ~3u)) return 0;
#endif
    if (n < 1024u) square_unpack((const uint8_t *)in, (const uint8_t *)in + n, (uint8_t *)square_dots);
    square_held = where;
    if (!square_slots) square_a = square_b = (Square){MOVIE_NONE, 0};   // there is only this one
  }
  if (!square_slots) return square_dots;
  uint32_t *const l = square_room + square_turn * 257u; if (++square_turn >= square_slots) square_turn = 0;
  if (square_b.dots == l + 1) square_b.piece = MOVIE_NONE;
  if (square_a.dots == l + 1) square_a.piece = MOVIE_NONE;
  l[0] = where;
#if MOVIE_DOUBLE
  for (const uint32_t *from = square_dots, *const end = from + 256; from < end; from += 4) { const uint32_t a = from[0], b = from[1], c = from[2], d = from[3]; uint32_t *const to = l + 1 + (from - square_dots); to[0] = a; to[1] = b; to[2] = c; to[3] = d; }
#else
  for (uint32_t i = 0; i < 256u; ++i) ((volatile uint32_t *)l)[1u + i] = square_dots[i];
#endif
  return l + 1;
}
static inline const uint32_t *square_at(uint32_t word) {
  const uint32_t y = word >> square_shift, x = word & square_mask, piece = (y >> 5) * square_wide + (x >> 3);
  if (piece != square_a.piece) {
    const Square a = square_a;
    if (piece == square_b.piece) square_a = square_b;
    else { const uint32_t *const dots = square_find(piece); const int gone = square_a.piece == MOVIE_NONE; square_a = (Square){piece, dots}; square_b = gone ? (Square){MOVIE_NONE, 0} : a; return dots ? dots + ((y & 31u) << 3 | (x & 7u)) : 0; }
    square_b = a;
  }
  return square_a.dots ? square_a.dots + ((y & 31u) << 3 | (x & 7u)) : 0;
}
static inline uint32_t square_word(uint32_t word) { const uint32_t *const p = square_at(word); return p ? *p : 0; }
#else
static inline uint32_t square_word(uint32_t word) { (void)word; return 0; }
uint32_t movie_squares(const uint32_t *table, uint32_t w) { (void)table; return w; }
#endif
#if MOVIE_DOUBLE
const uint32_t *movie_far_dots(uint32_t how, uint32_t word, uint32_t *many) {
#if MOVIE_SQUARES_TOO
  if (how == 1u) { *many = 8u - (word & 7u); return square_at(word); }
#endif
  return far_dots(movie.far + word * 4u, many);
}
#endif
uint32_t movie_far(uint32_t how, uint32_t word) { return how == 1u ? square_word(word) : far_at(movie.far + word * 4u); }
#pragma GCC push_options                                  // it runs once: small, not fast. The program space of the chip is nearly full
#pragma GCC optimize("Os")
#include "movie-validate.h"
#pragma GCC pop_options
uint32_t movie_fail_line;

// The active music and the SFX bank are independent. The only music selection
// callers immediately restart the Player; its song pointer remains valid until
// the next selection. The SFX bank stays bound throughout the movie.
static const Song *movie_song_header(uint32_t i, Song *g) {
  const uint32_t *h = movie_words(song_records[i * 2u]), *d = h + 24;
  g->name = 0; g->bytes = d + h[4]; g->macros = d + h[5]; g->patterns = d + h[6]; g->order = d + h[7]; g->curves_at = h[8]; g->notes_at = h[9];
  g->order_count = h[10]; g->voices = h[11]; g->hz_milli = h[12]; g->frames_per_row = h[13]; g->tempo = h[14]; g->seconds = h[15]; g->unit = SIDES == 1u ? h[16] : h[17];
  g->groove = h[18] == MOVIE_NONE ? 0 : d + h[18]; g->groove_count = h[19]; g->data = d; g->slot_grooves = h[20] == MOVIE_NONE ? 0 : d + h[20]; g->mix = h[21] == MOVIE_NONE ? 0 : d + h[21]; g->wide = h[23] >> 31;
  return g;
}
const Song *show_song(uint32_t i) { return movie_song_header(i, &active_song); }

// A movie that is not in memory: the same checks, through src, 256 bytes at a time. Binds nothing.
uint32_t movie_check_source(const TlfsSource *src, uint8_t scratch[TLFS_READ_CHUNK], uint32_t *reads) {
  In m = {0, src, scratch, MOVIE_NONE, src ? src->bytes : 0u, 0, 0, 0, 0, 0, src ? src->bytes : 0u};
  Layout L;
  uint32_t code = !src || !src->read_at || !scratch ? MOVIE_BAD_SIZE : check_all(&m, &L);
  movie_fail_line = m.line;
  if (reads) *reads = m.reads;
  return code;
}

uint32_t movie_open(const uint32_t *w, uint32_t bytes) {
  movie_fail_line = 0;
  if (!w || ((uintptr_t)w & 3u) || bytes < MOVIE_HEADER_BYTES || (bytes & 3u)) return MOVIE_BAD_SIZE;
#if CACHE_MOVIE
  const uint32_t near = bytes < TLFS_LAYOUT_NEAR_MAX ? bytes : TLFS_LAYOUT_NEAR_MAX;   // w may be read up to here
#else
  const uint32_t near = bytes;
#endif
#if CACHE_MOVIE || defined(MOVIE_TRACK)
  for (uint32_t i = 0; i <= far_mask; ++i) far_lines[i * FAR_LINE] = 0;   // lines of another movie, or nothing at all yet
#endif
  In in = {w, 0, 0, MOVIE_NONE, bytes, 0, 0, 0, 0, near, bytes};
  Layout L;
  const uint32_t code = check_all(&in, &L);
  movie_fail_line = in.line;
  if (code) return code;
  // ---- All is well: point everything at it. Every offset below was checked. ----
  const uint32_t *q = w + (L.wrld.table >> 2), *t = w + (L.time.table >> 2), *s = w + (L.stry.table >> 2), *m = w + (L.meta.table >> 2);
  movie.base = w; movie.bytes = bytes; movie.far = L.dots.payload; movie.packed = (w[7] & MOVIE_FEATURE_SQUARES) != 0;
#ifdef MOVIE_TRACK
  far_bytes = bytes;
#endif
  movie.arts = (const Art *)(const void *)(w + (L.arts.table >> 2)); movie.arts_many = L.arts.count;
  movie.parts = (const Part *)(const void *)(w + (L.part.table >> 2)); movie.parts_many = L.part.count;
  movie.roles = (const MovieRole *)(const void *)(w + (L.role.table >> 2)); movie.roles_many = L.role.count;
  movie_world_w = q[0]; movie_world_h = q[1]; world_cells = w + (q[2] >> 2); world_things = (const Thing *)(const void *)(w + (q[4] >> 2)); movie_things = q[5]; world_path = w + (q[6] >> 2);
  movie_beats = t[0]; movie_beat_step = t[1]; beat_ms = w + (t[2] >> 2); shows = (const Show *)(const void *)(w + (t[3] >> 2)); shows_many = t[4];
  letter_widths = w + (s[0] >> 2); story = (const Say *)(const void *)(w + (s[2] >> 2)); story_many = s[3]; shouts = (const Shout *)(const void *)(w + (s[4] >> 2)); shouts_many = s[5];
  walk = (const Step *)(const void *)(w + (s[6] >> 2)); walk_many = s[7]; heaven = (const Heaven *)(const void *)(w + (s[8] >> 2)); heaven_many = s[9]; effect = (const Effect *)(const void *)(w + (s[10] >> 2)); effect_many = s[11];
  movie.title = w + (m[0] >> 2); movie.ms = m[2]; movie.sfx = m[3]; movie.hit_kinds = w + (m[5] >> 2); movie.hit_kinds_many = m[6];
  movie.scenes = w + (L.scen.table >> 2); movie.scenes_many = L.scen.count; movie.played = w + (L.play.table >> 2); movie.played_many = L.play.count;
  movie.cues = L.cues.count ? w + (L.cues.table >> 2) : 0; movie.cues_many = L.cues.count;
  movie.songs_many = L.songs_many;
  song_records = w + (L.song.table >> 2);
  movie.bank = m[3] ? movie_song_header(L.song.count - 1u, &bank_song) : 0;
  show_forget();
  return MOVIE_OK;
}
#endif
