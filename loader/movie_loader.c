// Read-only movie loader (R4 prototype). See movie_loader.h and loader/README.md.
//
// Adapted from the ESP32 Macro Tracker's esp8266/src/files.c (MIT, Copyright (c) 2026 Kouzerumatsukite,
// commit 5f189b650c52f3bdb3439735efddc416096087ad): the bounded read-only LittleFS mount with small static
// caches, the partition-bounded block reader, the 64-byte source reader for structural validation, the
// bounded folder walk, and the chunked compare of a file against a mapped copy (here in the same pass that
// reads it). Changes: one explicit partition from layout.h instead of fixed candidates, the exact block size
// and count instead of reading them from the superblock, one selected pack or movie folder instead of a
// song search, no scratch writes at all (the tracker's blank-only copy is left out), and a committed cache
// header (pack_cache.h) instead of reading songs back by their own headers.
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
#define PATH 128u
#define WALK 1024u                         // directory entries looked at, at most

typedef struct {
  lfs_t lfs;
  struct lfs_config config;
  struct lfs_file_config file_config;
  lfs_file_t file;
  lfs_dir_t dir;
  struct lfs_info info;
  const MovieLayout *layout;
  uint32_t flash_read, mapped_read;
  uint32_t window_at, window[CACHE / 4u];  // the source reader's 64 bytes, at window_at
  uint32_t cache[3][CACHE / 4u], lookahead[2];
  uint32_t chunk[CHUNK / 4u];
  uint32_t name[PART_NAME / 4u];           // a part's name, copied out of the mapped flash word by word
  char path[PATH];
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

// What a pack or part is, by its first word. Only tracker songs are accepted until the ESPMovie reader (R2)
// exists; ESPMovie section files of a folder will get their kinds with the folder format.
static uint32_t kind_of(uint32_t first) { return first == ESPTB_MAGIC ? PACK_KIND_ESPTB : first == MOVIE_MAGIC ? PACK_KIND_MOVIE : 0; }
static uint32_t valid(uint32_t kind, int (*read)(void *, uint32_t, uint32_t *), void *ctx, uint32_t words) {
  return kind == PACK_KIND_ESPTB && esptb_valid(read, ctx, words);
}
static uint32_t sector_up(uint32_t n) { return (n + MOVIE_SECTOR - 1u) & ~(MOVIE_SECTOR - 1u); }

// ---- Part names: at most 31 printable characters (spaces too), no "/", not starting with a dot ---
static uint32_t name_good(const char *s) {
  uint32_t n = 0;
  for (; s[n]; ++n) if (n >= PART_NAME - 1u || (uint8_t)s[n] < 32u || (uint8_t)s[n] >= 127u || s[n] == '/') return 0;
  return n && s[0] != '.';
}
static int name_order(const char *a, const char *b) {  // like strcmp, for sorted tables
  while (*a && *a == *b) { ++a; ++b; }
  return (uint8_t)*a - (uint8_t)*b;
}
// Copies entry e's name out of the mapped table into ld->name, word by word; 0 if it is malformed.
static uint32_t entry_name(const uint32_t *e) {
  for (uint32_t i = 0; i < PART_NAME / 4u; ++i) ld->name[i] = e[i];
  const char *s = (const char *)ld->name;
  uint32_t end = 0;
  while (end < PART_NAME && s[end]) ++end;
  if (end >= PART_NAME) return 0;
  for (uint32_t i = end; i < PART_NAME; ++i) if (s[i]) return 0;   // zero-padded
  return name_good(s);
}
static const uint32_t *entry(const uint32_t *pack, uint32_t i) { return pack + PART_T_HEAD + i * PART_WORDS; }
// The table entry of the part with this name in a validated folder pack, or 0.
static const uint32_t *find_part(const uint32_t *pack, const char *name) {
  for (uint32_t i = 0; i < pack[PART_T_COUNT]; ++i) {
    const uint32_t *e = entry(pack, i);
    if (entry_name(e) && !name_order((const char *)ld->name, name)) return e;
  }
  return 0;
}

// ---- The cache slot, through the mapped window ---------------------------------------------
static uint32_t look_at_parts(const uint32_t *pack, uint32_t n) {
  if (n < PART_TABLE_BYTES || pack[PART_T_MAGIC] != PART_MAGIC || pack[PART_T_BYTES] != PART_TABLE_BYTES) return CACHE_TABLE;
  const uint32_t count = pack[PART_T_COUNT];
  if (!count || count > PART_MAX) return CACHE_TABLE;
  uint32_t next = PART_TABLE_BYTES;                    // parts in order, each on its own sectors, none overlapping
  char last[PART_NAME] = {0};
  for (uint32_t i = 0; i < count; ++i) {
    const uint32_t *e = entry(pack, i), at = e[PART_E_OFFSET], bytes = e[PART_E_BYTES];
    if (!entry_name(e) || (i && name_order(last, (const char *)ld->name) >= 0)) return CACHE_TABLE;
    for (uint32_t k = 0; k < PART_NAME; ++k) last[k] = ((const char *)ld->name)[k];
    if ((at & (MOVIE_SECTOR - 1u)) || at < next || at > n || !bytes || (bytes & 3u) || bytes > n - at) return CACHE_TABLE;
    next = sector_up(at + bytes);
    const uint32_t *part = pack + at / 4u;
    ld->mapped_read += bytes;
    if (e[PART_E_KIND] != PACK_KIND_ESPTB || kind_of(part[0]) != e[PART_E_KIND]) return CACHE_UNSUPPORTED;
    if (pack_crc_words(0, part, bytes / 4u) != e[PART_E_CRC] || !valid(e[PART_E_KIND], mapped_word, (void *)part, bytes / 4u)) return CACHE_DAMAGED;
  }
  return CACHE_VALID;
}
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
  const uint32_t n = h[PACK_W_BYTES], k = h[PACK_W_KIND];
  if (!n || (n & 3u) || n > room) return CACHE_SIZE;
  const uint32_t *data = flash_window(l->cache_start + PACK_DATA_OFFSET);
  if (k != PACK_KIND_ESPTB && k != PACK_KIND_FOLDER) return CACHE_UNSUPPORTED;
  if (k == PACK_KIND_ESPTB && kind_of(data[0]) != k) return CACHE_UNSUPPORTED;
  ld->mapped_read += k == PACK_KIND_FOLDER ? PART_TABLE_BYTES : n;
  if (pack_crc_words(0, data, n / 4u) != h[PACK_W_CRC]) return CACHE_DAMAGED;
  if (k == PACK_KIND_FOLDER) { const uint32_t r = look_at_parts(data, n); if (r != CACHE_VALID) return r; }
  else if (!valid(k, mapped_word, (void *)data, n / 4u)) return CACHE_DAMAGED;   // a right CRC is not enough
  *bytes = n; *kind = k;
  return CACHE_VALID;
}

// ---- The selected file or folder --------------------------------------------------------------
// One pass over the open file: its kind, and whether it holds the same bytes as `copy` (a valid cached copy
// of it, or 0), compared word for word rather than by CRC alone. Only a file that differs from its copy is
// then validated structure by structure; an identical one is as valid as the cache itself.
static uint32_t look_at_file(uint32_t room, const uint32_t *copy, uint32_t copy_bytes, uint32_t *bytes, uint32_t *same) {
  *same = 0;
  const lfs_soff_t size = lfs_file_size(&ld->lfs, &ld->file);
  if (size <= 0 || (uint32_t)size > room || (size & 3)) return SOURCE_SIZE;
  *bytes = (uint32_t)size;
  uint32_t kind = 0, equal = copy && copy_bytes == *bytes;
  for (uint32_t at = 0; at < *bytes; at += CHUNK) {
    const uint32_t n = *bytes - at < CHUNK ? *bytes - at : CHUNK;
    if (!read_file(ld->chunk, n)) return SOURCE_DAMAGED;
    if (!at) kind = kind_of(ld->chunk[0]);
    if (kind != PACK_KIND_ESPTB) return SOURCE_UNSUPPORTED;
    if (equal) {
      for (uint32_t i = 0; i < n / 4u; ++i) equal &= ld->chunk[i] == copy[at / 4u + i];
      ld->mapped_read += n;
    }
    uart_pump();
  }
  if (!equal) {
    ld->window_at = NONE;
    Source s = {*bytes};
    if (!valid(kind, source_word, &s, *bytes / 4u)) return SOURCE_DAMAGED;   // every structure, not just a checksum
  }
  *same = equal;
  return SOURCE_VALID;
}
static uint32_t open_path(const char *path) {
  ld->file_config = (struct lfs_file_config){.buffer = ld->cache[2]};
  return !lfs_file_opencfg(&ld->lfs, &ld->file, path, LFS_O_RDONLY, &ld->file_config);
}
static void refuse(MovieView *v, const char *name) {
  for (uint32_t i = 0; i < sizeof v->refused - 1u && name[i]; ++i) v->refused[i] = name[i];
}

// A movie folder: every file directly in it, except names starting with a dot (an upload in progress), is a
// part. Each is checked on its own, then the set as a whole: at least one, at most PART_MAX, and all of them
// together, each on its own sectors behind the table, must fit the cache slot.
static uint32_t look_at_folder(const char *path, const uint32_t *pack, MovieView *v, uint32_t *same) {
  const uint32_t room = ld->layout->cache_end - ld->layout->cache_start - PACK_DATA_OFFSET;
  uint32_t length = 0, count = 0, matched = 0, named = 0, span = PART_TABLE_BYTES, walked = 0, result = SOURCE_VALID;
  while (path[length]) ++length;
  if (length + 1u + PART_NAME > PATH) return SOURCE_SET;
  for (uint32_t i = 0; i < length; ++i) ld->path[i] = path[i];
  ld->path[length] = '/';
  // Two walks: the first looks only at names, kinds and sizes, so that a set that cannot be taken is refused
  // before any file is read; the second reads and checks each file.
  for (uint32_t pass = 0; pass < 2u && result == SOURCE_VALID; ++pass) {
    if (lfs_dir_open(&ld->lfs, &ld->dir, path)) return SOURCE_MISSING;
    for (walked = 0;;) {
      const int got = lfs_dir_read(&ld->lfs, &ld->dir, &ld->info);
      if (got < 0) { result = SOURCE_DAMAGED; break; }
      if (!got) break;
      if (++walked > WALK) { result = SOURCE_SET; break; }
      const char *name = ld->info.name;
      if (name[0] == '.') continue;                    // ".", "..", and unfinished uploads
      if (!pass) {
        if (ld->info.type != LFS_TYPE_REG) { refuse(v, name); result = SOURCE_UNSUPPORTED; break; }   // no folders inside, yet
        if (!name_good(name) || ++count > PART_MAX) { refuse(v, name); result = SOURCE_SET; break; }
        if (ld->info.size > room || sector_up(ld->info.size) > room - span) { refuse(v, name); result = SOURCE_SET; break; }   // too big together
        span += sector_up(ld->info.size);
        continue;
      }
      uint32_t n = 0, equal = 0, bytes = 0, copy_bytes = 0;
      for (; name[n]; ++n) ld->path[length + 1u + n] = name[n];
      ld->path[length + 1u + n] = 0;
      const uint32_t *e = pack ? find_part(pack, name) : 0, *copy = e ? pack + e[PART_E_OFFSET] / 4u : 0;
      if (e) { copy_bytes = e[PART_E_BYTES]; ++named; }
      if (!open_path(ld->path)) { refuse(v, name); result = SOURCE_DAMAGED; break; }
      const uint32_t r = look_at_file(room, copy, copy_bytes, &bytes, &equal);
      lfs_file_close(&ld->lfs, &ld->file);
      if (r != SOURCE_VALID) { refuse(v, name); result = r; break; }
      v->source_bytes += bytes;
      matched += equal;
    }
    lfs_dir_close(&ld->lfs, &ld->dir);
    if (result == SOURCE_VALID && !count) result = SOURCE_SET;
  }
  v->parts = count;
  if (result == SOURCE_VALID) {
    const uint32_t cached = pack ? pack[PART_T_COUNT] : 0;
    v->changed = (count - matched) + (cached - named);     // new or different files, and cached parts whose file is gone
    *same = pack && !v->changed;
  }
  return result;
}
static uint32_t look_at_source(const char *path, const uint32_t *pack, uint32_t pack_bytes, uint32_t pack_kind, MovieView *v, uint32_t *same) {
  *same = 0;
  struct lfs_info *info = &ld->info;
  if (lfs_stat(&ld->lfs, path, info)) return SOURCE_MISSING;
  if (info->type == LFS_TYPE_DIR) return look_at_folder(path, pack_kind == PACK_KIND_FOLDER ? pack : 0, v, same);
  if (!open_path(path)) return SOURCE_MISSING;
  const uint32_t room = ld->layout->cache_end - ld->layout->cache_start - PACK_DATA_OFFSET;
  const uint32_t r = look_at_file(room, pack_kind == PACK_KIND_ESPTB ? pack : 0, pack_bytes, &v->source_bytes, same);
  lfs_file_close(&ld->lfs, &ld->file);
  return r;
}

const uint32_t *movie_part(const MovieView *view, const char *name, uint32_t *bytes) {
  if (!view->pack || view->kind != PACK_KIND_FOLDER) return 0;
  for (uint32_t i = 0; i < view->pack[PART_T_COUNT]; ++i) {
    const uint32_t *e = entry(view->pack, i);
    uint32_t words[PART_NAME / 4u];
    for (uint32_t k = 0; k < PART_NAME / 4u; ++k) words[k] = e[k];
    if (!name_order((const char *)words, name)) { *bytes = e[PART_E_BYTES]; return view->pack + e[PART_E_OFFSET] / 4u; }
  }
  return 0;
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
    "empty, not whole words, or too big for the cache slot", "not a kind this firmware plays (an ESPMovie needs R2)", "damaged", "valid",
    "a folder with no files, too many, a bad name, or too big for the cache slot together"};
  return source < sizeof why / sizeof why[0] ? why[source] : "?";
}
const char *movie_cache_why(uint32_t cache) {
  static const char *const why[] = {"not looked at", "empty", "not a pack header, or its checksum is wrong", "made for another layout",
    "copied from another path", "not committed (an interrupted copy)", "its length does not fit the slot", "a kind this firmware does not play",
    "damaged", "valid", "its table of a folder's files is wrong"};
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
  if (mount()) view->source = look_at_source(path, pack, cache_bytes, cache_kind, view, &same);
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
  if (view->refused[0]) line("  refused: ", view->refused);
  if (view->parts) { print("  folder: "); print_number(view->parts, 1); print(" files, "); print_number(view->changed, 1); line(" differ from the cache", ""); }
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
