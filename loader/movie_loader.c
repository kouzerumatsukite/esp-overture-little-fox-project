// Read-only movie loader (R4 prototype). See movie_loader.h and loader/README.md.
//
// Adapted from the ESP32 Macro Tracker's esp8266/src/files.c (MIT, Copyright (c) 2026 Kouzerumatsukite,
// commit 5f189b650c52f3bdb3439735efddc416096087ad): the bounded read-only LittleFS mount with small static
// caches, the partition-bounded block reader, the 64-byte source reader for structural validation, and the
// chunked compare of a file against a mapped copy. Changes: one explicit partition from layout.h instead of
// fixed candidates, the exact block size and count instead of reading them from the superblock, one selected
// path instead of a folder walk, no scratch writes at all (the tracker's blank-only copy is left out), and a
// committed cache header (pack_cache.h) instead of reading songs back by their own headers.
#include "board.h"
#include "esptb.h"
#include "littlefs/lfs.h"
#include "movie_loader.h"
#include "pack_cache.h"
#pragma GCC optimize ("no-tree-loop-distribute-patterns")   // no strlen() inside strlen()

#ifndef LFS_READONLY
#error "the movie loader links LittleFS read-only: build lfs.c with -DLFS_READONLY"
#endif

#define NONE 0xFFFFFFFFu
#define CACHE 64u                          // LittleFS read and cache size, as in the tracker
#define CHUNK 256u                         // bytes per compare step

typedef struct {
  lfs_t lfs;
  struct lfs_config config;
  struct lfs_file_config file_config;
  lfs_file_t file;
  const MovieLayout *layout;
  uint32_t flash_read, mapped_read;
  uint32_t window_at, window[CACHE / 4u];  // the source reader's 64 bytes, at window_at
  uint32_t cache[3][CACHE / 4u], lookahead[2];
  uint32_t chunk[CHUNK / 4u];
} Loader;
static Loader *ld;

uint32_t movie_work_bytes(void) { return sizeof(Loader); }

// ---- LittleFS, read-only, inside the layout's partition only ---------------------------------
static int read_block(const struct lfs_config *c, lfs_block_t block, lfs_off_t offset, void *to, lfs_size_t size) {
  const MovieLayout *l = ld->layout;
  const uint32_t blocks = (l->fs_end - l->fs_start) / c->block_size;
  if (block >= blocks || offset > c->block_size || size > c->block_size - offset || (offset & 3u) || (size & 3u) || ((uintptr_t)to & 3u))
    return LFS_ERR_IO;
  ld->flash_read += size;
  return flash_read(l->fs_start + block * c->block_size + offset, to, size) ? LFS_ERR_IO : 0;
}

static uint32_t mount(void) {
  const MovieLayout *l = ld->layout;
  ld->config = (struct lfs_config){.read = read_block, .read_size = CACHE, .prog_size = CACHE, .cache_size = CACHE,
    .block_size = l->fs_block, .block_count = (l->fs_end - l->fs_start) / l->fs_block,   // exact: another geometry does not mount
    .block_cycles = -1, .lookahead_size = sizeof ld->lookahead,
    .read_buffer = ld->cache[0], .prog_buffer = ld->cache[1], .lookahead_buffer = ld->lookahead};
  return !lfs_mount(&ld->lfs, &ld->config);
}
static uint32_t read_file(void *to, uint32_t bytes) { return lfs_file_read(&ld->lfs, &ld->file, to, bytes) == (lfs_ssize_t)bytes; }

// One word of the open file for the validators, through a 64-byte window (from the tracker's source_word).
typedef struct {uint32_t size;} Source;
static int source_word(void *ctx, uint32_t i, uint32_t *out) {
  const Source *s = ctx;
  const uint32_t at = i * 4u, base = at & ~(CACHE - 1u);
  if (i >= s->size / 4u) return 0;
  if (base != ld->window_at) {
    ld->window_at = NONE;
    if (ld->file.off == ld->config.block_size && base != ld->file.pos && lfs_file_seek(&ld->lfs, &ld->file, 0, LFS_SEEK_SET) < 0) return 0;
    if (lfs_file_seek(&ld->lfs, &ld->file, (lfs_soff_t)base, LFS_SEEK_SET) != (lfs_soff_t)base) return 0;
    if (!read_file(ld->window, s->size - base < CACHE ? s->size - base : CACHE)) return 0;
    ld->window_at = base;
  }
  *out = ld->window[(at - base) / 4u];
  return 1;
}
static int mapped_word(void *ctx, uint32_t i, uint32_t *out) { *out = ((const uint32_t *)ctx)[i]; return 1; }

// What a pack is, by its first word. Only tracker songs are accepted until the ESPMovie reader (R2) exists.
static uint32_t kind_of(uint32_t first) { return first == ESPTB_MAGIC ? PACK_KIND_ESPTB : first == MOVIE_MAGIC ? PACK_KIND_MOVIE : 0; }
static uint32_t valid(uint32_t kind, int (*read)(void *, uint32_t, uint32_t *), void *ctx, uint32_t words) {
  return kind == PACK_KIND_ESPTB && esptb_valid(read, ctx, words);
}

// ---- The cache slot, through the mapped window ---------------------------------------------
static uint32_t look_at_cache(const char *path, uint32_t *bytes, uint32_t *kind) {
  const MovieLayout *l = ld->layout;
  const uint32_t *h = flash_window(l->cache_start), room = l->cache_end - l->cache_start - PACK_DATA_OFFSET;
  ld->mapped_read += PACK_HEADER_BYTES;
  uint32_t blank = 1;
  for (uint32_t i = 0; i < PACK_WORDS; ++i) blank &= h[i] == NONE;
  if (blank) return CACHE_EMPTY;
  if (h[PACK_W_MAGIC] != PACK_MAGIC || h[PACK_W_VERSION] != PACK_VERSION || h[PACK_W_HEADER] != PACK_HEADER_BYTES || h[PACK_W_OFFSET] != PACK_DATA_OFFSET)
    return CACHE_HEADER;
  for (uint32_t i = PACK_W_PATH + 1u; i < PACK_W_HEADER_CRC; ++i) if (h[i]) return CACHE_HEADER;
  if (pack_crc_words(0, h, PACK_W_HEADER_CRC) != h[PACK_W_HEADER_CRC]) return CACHE_HEADER;
  if (h[PACK_W_COMMIT] != PACK_COMMIT) return CACHE_UNCOMMITTED;        // erased or cut short: never used
  if (h[PACK_W_LAYOUT] != l->id) return CACHE_OTHER_LAYOUT;
  if (h[PACK_W_PATH] != pack_crc_text(path)) return CACHE_OTHER_PATH;
  const uint32_t n = h[PACK_W_BYTES];
  if (!n || (n & 3u) || n > room) return CACHE_SIZE;
  const uint32_t *data = flash_window(l->cache_start + PACK_DATA_OFFSET);
  if (h[PACK_W_KIND] != PACK_KIND_ESPTB || kind_of(data[0]) != h[PACK_W_KIND]) return CACHE_UNSUPPORTED;
  ld->mapped_read += n;
  if (pack_crc_words(0, data, n / 4u) != h[PACK_W_CRC]) return CACHE_DAMAGED;
  if (!valid(h[PACK_W_KIND], mapped_word, (void *)data, n / 4u)) return CACHE_DAMAGED;   // a right CRC is not enough
  *bytes = n; *kind = h[PACK_W_KIND];
  return CACHE_VALID;
}

// ---- The selected file ----------------------------------------------------------------------
// One pass over the file: its kind, its CRC, and whether it holds the same bytes as `pack` (the valid
// cache, or 0), compared word for word rather than by CRC alone. Only a file that differs from the
// cache is then validated structure by structure; an identical one is as valid as the cache itself.
static uint32_t look_at_source(const char *path, const uint32_t *pack, uint32_t pack_bytes, uint32_t *bytes, uint32_t *same) {
  const MovieLayout *l = ld->layout;
  *same = 0;
  ld->file_config = (struct lfs_file_config){.buffer = ld->cache[2]};
  if (lfs_file_opencfg(&ld->lfs, &ld->file, path, LFS_O_RDONLY, &ld->file_config)) return SOURCE_MISSING;
  uint32_t result = SOURCE_DAMAGED;
  const lfs_soff_t size = lfs_file_size(&ld->lfs, &ld->file);
  const uint32_t room = l->cache_end - l->cache_start - PACK_DATA_OFFSET;
  if (size <= 0 || (uint32_t)size > room || (size & 3)) { result = SOURCE_SIZE; goto done; }
  *bytes = (uint32_t)size;
  uint32_t kind = 0, equal = pack && pack_bytes == *bytes;
  for (uint32_t at = 0; at < *bytes; at += CHUNK) {
    const uint32_t n = *bytes - at < CHUNK ? *bytes - at : CHUNK;
    if (!read_file(ld->chunk, n)) goto done;
    if (!at) kind = kind_of(ld->chunk[0]);
    if (kind != PACK_KIND_ESPTB) { result = SOURCE_UNSUPPORTED; goto done; }
    if (equal) {
      for (uint32_t i = 0; i < n / 4u; ++i) equal &= ld->chunk[i] == pack[at / 4u + i];
      ld->mapped_read += n;
    }
    uart_pump();
  }
  if (!equal) {
    ld->window_at = NONE;
    Source s = {*bytes};
    if (!valid(kind, source_word, &s, *bytes / 4u)) goto done;          // every structure, not just a checksum
  }
  *same = equal;
  result = SOURCE_VALID;
done:
  lfs_file_close(&ld->lfs, &ld->file);
  return result;
}

// ---- Report ----------------------------------------------------------------------------------
const char *movie_state_why(uint32_t state) {
  static const char *const why[] = {"nothing bound, the built-in show plays", "the cache is an exact copy of the file",
    "the file is not there; the valid cache plays", "the file was refused; the valid cache stays and plays",
    "a different valid file waits; copying it in is R5 and not enabled, so the old cache plays"};
  return state < sizeof why / sizeof why[0] ? why[state] : "?";
}
const char *movie_source_why(uint32_t source) {
  static const char *const why[] = {"not looked at", "no LittleFS with this layout's place and block size", "not there",
    "empty, not whole words, or too big for the cache slot", "not a kind this firmware plays (an ESPMovie needs R2)", "damaged", "valid"};
  return source < sizeof why / sizeof why[0] ? why[source] : "?";
}
const char *movie_cache_why(uint32_t cache) {
  static const char *const why[] = {"not looked at", "empty", "not a pack header, or its checksum is wrong", "made for another layout",
    "copied from another path", "not committed (an interrupted copy)", "its length does not fit the slot", "a kind this firmware does not play",
    "damaged", "valid"};
  return cache < sizeof why / sizeof why[0] ? why[cache] : "?";
}
static void line(const char *a, const char *b) { print(a); print(b); print("\r\n"); while (uart_waiting()) uart_pump(); }

uint32_t movie_boot_with(const MovieLayout *layout, const char *path, uint32_t *work, uint32_t bytes, MovieView *view) {
  const uint32_t from = cycles();
  *view = (MovieView){0};
  print("Movie loader (R4 prototype, read only): ");
  print(path); print(", layout "); print_number(layout ? layout->id : 0, 1); print("\r\n");
  view->layout = movie_layout_check(layout, flash_capacity(), flash_free());
  if (view->layout != LAYOUT_OK) { line("  layout refused: ", movie_layout_why(view->layout)); line("  ", movie_state_why(MOVIE_NONE)); return MOVIE_NONE; }
  if (!work || ((uintptr_t)work & 3u) || bytes < sizeof(Loader)) { line("  ", "not enough work memory"); return MOVIE_NONE; }
  ld = (Loader *)work;
  *ld = (Loader){.layout = layout, .window_at = NONE};

  uint32_t cache_bytes = 0, cache_kind = 0, same = 0;
  view->cache = look_at_cache(path, &cache_bytes, &cache_kind);
  const uint32_t *pack = view->cache == CACHE_VALID ? flash_window(layout->cache_start + PACK_DATA_OFFSET) : 0;
  if (mount()) view->source = look_at_source(path, pack, cache_bytes, &view->source_bytes, &same);
  else view->source = SOURCE_NO_FS;

  if (pack) {
    view->pack = pack; view->bytes = cache_bytes; view->kind = cache_kind;
    if (view->source == SOURCE_VALID) view->state = same ? MOVIE_READY : MOVIE_CACHED_NEW_WAITS;
    else view->state = view->source == SOURCE_NO_FS || view->source == SOURCE_MISSING ? MOVIE_CACHED_NO_SOURCE : MOVIE_CACHED_SOURCE_BAD;
  } else view->state = MOVIE_NONE;
  if (view->source != SOURCE_NO_FS) lfs_unmount(&ld->lfs);
  view->flash_read_bytes = ld->flash_read; view->mapped_read_bytes = ld->mapped_read;
  ld = 0;                                                               // the work memory is the caller's again

  view->us = (cycles() - from) / CPU_MHZ;
  line("  file:  ", movie_source_why(view->source));
  line("  cache: ", movie_cache_why(view->cache));
  line("  ", movie_state_why(view->state));
  print("  "); print_number(view->us / 1000u, 1); print(" ms, "); print_number((view->flash_read_bytes + view->mapped_read_bytes) / 1024u, 1);
  line(" KB read, nothing written", "");
  return view->state;
}
uint32_t movie_boot(uint32_t *work, uint32_t bytes, MovieView *view) {
  return movie_boot_with(movie_layout(MOVIE_LAYOUT), MOVIE_PATH, work, bytes, view);
}

// ---- What LittleFS needs from the C library (as in the tracker's files.c) ---------------------
#ifdef __XTENSA__
int memcmp(const void *a, const void *b, size_t n) {
  for (const uint8_t *x = a, *y = b; n--; ++x, ++y) if (*x != *y) return *x - *y;
  return 0;
}
size_t strlen(const char *s) { size_t n = 0; while (s[n]) ++n; return n; }
char *strchr(const char *s, int c) { for (; *s != (char)c; ++s) if (!*s) return 0; return (char *)s; }
char *strcpy(char *to, const char *from) { for (char *p = to; (*p++ = *from++); ) {} return to; }
size_t strspn(const char *s, const char *set) { size_t n = 0; while (s[n] && strchr(set, s[n])) ++n; return n; }
size_t strcspn(const char *s, const char *set) { size_t n = 0; while (s[n] && !strchr(set, s[n])) ++n; return n; }
#endif
