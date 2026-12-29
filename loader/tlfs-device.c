// The chip side of R4, read only. See tlfs-device.h and loader/README.md.
//
// The LittleFS part is adapted from the ESP32 Macro Tracker's esp8266/src/files.c (MIT, Copyright (c) 2026
// Kouzerumatsukite, commit 5f189b650c52f3bdb3439735efddc416096087ad): the bounded read-only mount with 64-byte
// caches and the partition-bounded block reader. Changed: one explicit partition and exact block geometry
// instead of fixed candidates and superblock-reported sizes, one selected file instead of a song search, no
// scratch copy, and the movie checks of engine/tlfs-source.c and engine/tlfs-cache.c instead of ESPTB ones.
#include "board.h"
#include "littlefs/lfs.h"
#include "tlfs-cache.h"
#include "tlfs-device.h"
#pragma GCC optimize ("no-tree-loop-distribute-patterns")   // no strlen() inside strlen()

#ifndef LFS_READONLY
#error "the loader links LittleFS read-only: build lfs.c with -DLFS_READONLY"
#endif
#define CACHE 64u                          // LittleFS read and cache size, as in the tracker

typedef struct {
  lfs_t lfs;
  struct lfs_config config;
  struct lfs_file_config file_config;
  lfs_file_t file;
  struct lfs_info info;
  uint32_t reads, read_bytes, file_at;
  uint32_t cache[3][CACHE / 4u], lookahead[2];
  uint32_t scratch[TLFS_READ_CHUNK / 4u], other[TLFS_READ_CHUNK / 4u], bounce[TLFS_READ_CHUNK / 4u];
} Loader;
static Loader *ld;

uint32_t tlfs_device_work_bytes(void) { return sizeof(Loader); }

// ---- Physical flash, inside one region only, aligned reads of at most 256 bytes ----------------
typedef struct {uint32_t start, end;} Region;
static int region_read(void *ctx, uint32_t at, void *to, uint32_t n) {
  const Region *r = ctx;
  if (at < r->start || at > r->end || n > r->end - at || n > TLFS_READ_CHUNK) return 0;
  if ((at & 3u) || (n & 3u)) return 0;
  void *into = ((uintptr_t)to & 3u) ? (void *)ld->bounce : to;   // flash_read wants a word-aligned buffer
  ++ld->reads; ld->read_bytes += n;
  if (flash_read(at, into, n)) return 0;
  if (into != to) { uint8_t *d = to; const uint8_t *s = into; for (uint32_t i = 0; i < n; ++i) d[i] = s[i]; }
  return 1;
}

// ---- LittleFS, read-only, inside the layout's partition only ---------------------------------
static int read_block(const struct lfs_config *c, lfs_block_t block, lfs_off_t offset, void *to, lfs_size_t size) {
  const uint32_t blocks = (TLFS_LAYOUT_FS_END - TLFS_LAYOUT_FS_START) / c->block_size;
  if (block >= blocks || offset > c->block_size || size > c->block_size - offset || (offset & 3u) || (size & 3u) || ((uintptr_t)to & 3u))
    return LFS_ERR_IO;
  ++ld->reads; ld->read_bytes += size;
  return flash_read(TLFS_LAYOUT_FS_START + block * c->block_size + offset, to, size) ? LFS_ERR_IO : 0;
}
static uint32_t mount(void) {
  ld->config = (struct lfs_config){.read = read_block, .read_size = CACHE, .prog_size = CACHE, .cache_size = CACHE,
    .block_size = TLFS_DEVICE_FS_BLOCK, .block_count = (TLFS_LAYOUT_FS_END - TLFS_LAYOUT_FS_START) / TLFS_DEVICE_FS_BLOCK,   // exact
    .block_cycles = -1, .lookahead_size = sizeof ld->lookahead,
    .read_buffer = ld->cache[0], .prog_buffer = ld->cache[1], .lookahead_buffer = ld->lookahead};
  return !lfs_mount(&ld->lfs, &ld->config);
}
// The open file as a TlfsSource: reads are mostly in order, so seek only when they are not.
static int file_read(void *ctx, uint32_t at, void *to, uint32_t n) {
  (void)ctx;
  if (at != ld->file_at && lfs_file_seek(&ld->lfs, &ld->file, (lfs_soff_t)at, LFS_SEEK_SET) != (lfs_soff_t)at) { ld->file_at = 0xFFFFFFFFu; return 0; }
  if (lfs_file_read(&ld->lfs, &ld->file, to, n) != (lfs_ssize_t)n) { ld->file_at = 0xFFFFFFFFu; return 0; }
  ld->file_at = at + n;
  return 1;
}

// ---- Report ----------------------------------------------------------------------------------
const char *tlfs_device_why(uint32_t state) {
  static const char *const why[] = {"nothing bound", "the cache is an exact copy of the file", "the file is not there; the valid cache stays bound",
    "the file was refused; the valid cache stays bound", "a different valid file waits; copying it in is R5 and not enabled, so the old cache stays bound"};
  return state < sizeof why / sizeof why[0] ? why[state] : "?";
}
const char *tlfs_device_chip_why(uint32_t chip) {
  static const char *const why[] = {"4 MiB, the program ends before the cache", "the flash chip is not 4 MiB (or its size is unknown)",
    "the program reaches into the cache (the all-in-one demo is far too big for this layout)", "not enough work memory"};
  return chip < sizeof why / sizeof why[0] ? why[chip] : "?";
}
const char *tlfs_device_file_why(uint32_t file) {
  static const char *const why[] = {"not looked at", "no LittleFS with this layout's place and 4 KiB blocks", "not there",
    "a folder: the chip reads packed movies only, for now", "empty, not whole words, or too big for the cache slot", "cannot be read",
    "not a TLFS movie header", "its section directory is wrong", "a checksum is wrong", "valid"};
  return file < sizeof why / sizeof why[0] ? why[file] : "?";
}
const char *tlfs_device_cache_why(uint32_t cache) {
  static const char *const why[] = {"not looked at", "valid", "this chip or program does not fit its layout", "cannot be read",
    "its header is wrong", "not committed (empty, or an interrupted copy)", "the movie in it is damaged"};
  return cache < sizeof why / sizeof why[0] ? why[cache] : "?";
}
static void line(const char *a, const char *b) { print(a); print(b); print("\r\n"); while (uart_waiting()) uart_pump(); }

uint32_t tlfs_device_boot(const char *path, uint32_t *work, uint32_t bytes, TlfsDeviceView *view) {
  const uint32_t from = cycles();
  if (!path) path = TLFS_DEVICE_PATH;
  *view = (TlfsDeviceView){0};
  print("TLFS loader (R4, read only): "); print(path); print("\r\n");
  const uint32_t capacity = flash_capacity(), image_end = flash_free();
  if (!work || ((uintptr_t)work & 3u) || bytes < sizeof(Loader)) view->chip = TLFS_CHIP_WORK;
  else if (capacity != TLFS_LAYOUT_FLASH_BYTES) view->chip = TLFS_CHIP_CAPACITY;
  else if (!tlfs_layout_candidate_fits(capacity, image_end, 64u)) view->chip = TLFS_CHIP_IMAGE;
  if (view->chip != TLFS_CHIP_OK) { line("  refused: ", tlfs_device_chip_why(view->chip)); line("  ", tlfs_device_why(TLFS_NONE)); return TLFS_NONE; }
  ld = (Loader *)work;
  *ld = (Loader){0};
  uint8_t *p = (uint8_t *)ld->scratch, *q = (uint8_t *)ld->other;

  // The cache slot: only its own region of the chip may be read.
  Region slot = {TLFS_LAYOUT_CACHE_START, TLFS_LAYOUT_CACHE_END};
  TlfsSource flash = {&slot, region_read, TLFS_LAYOUT_FLASH_BYTES};
  TlfsCache cache = {0};
  TlfsSourceInfo cached = {0}, found = {0};
  view->cache = (uint32_t)tlfs_cache_probe(&flash, image_end, p, &cache, &cached) + 1u;

  // The file.
  if (!mount()) view->file = TLFS_FILE_NO_FS;
  else {
    if (lfs_stat(&ld->lfs, path, &ld->info)) view->file = TLFS_FILE_MISSING;
    else if (ld->info.type == LFS_TYPE_DIR) view->file = TLFS_FILE_FOLDER;
    else {
      ld->file_config = (struct lfs_file_config){.buffer = ld->cache[2]};
      if (lfs_file_opencfg(&ld->lfs, &ld->file, path, LFS_O_RDONLY, &ld->file_config)) view->file = TLFS_FILE_MISSING;
      else {
        const lfs_soff_t size = lfs_file_size(&ld->lfs, &ld->file);
        TlfsSource source = {0, file_read, size > 0 ? (uint32_t)size : 0u};
        view->file_bytes = source.bytes;
        static const uint32_t from_source[] = {TLFS_FILE_VALID, TLFS_FILE_SIZE, TLFS_FILE_IO, TLFS_FILE_HEADER, TLFS_FILE_DIRECTORY, TLFS_FILE_CHECKSUM};
        const TlfsSourceResult r = size < 0 ? TLFS_SOURCE_IO : tlfs_source_probe(&source, TLFS_LAYOUT_PACK_MAX, p, &found);
        view->file = (uint32_t)r < sizeof from_source / sizeof from_source[0] ? from_source[r] : TLFS_FILE_IO;
        if (view->file == TLFS_FILE_VALID && view->cache == TLFS_CACHE_OK + 1u) {
          TlfsSource copy = tlfs_cache_source(&cache);
          const int same = found.checksum == cached.checksum ? tlfs_source_equal(&source, &copy, p, q) : 0;   // bytes, not CRCs
          if (same < 0) view->file = TLFS_FILE_IO;
          view->state = same > 0 ? TLFS_READY : TLFS_CACHED_NEW_WAITS;
        }
        lfs_file_close(&ld->lfs, &ld->file);
      }
    }
    lfs_unmount(&ld->lfs);
  }
  if (view->cache == TLFS_CACHE_OK + 1u) {
    view->words = flash_window(TLFS_LAYOUT_DATA_START);
    view->bytes = cached.bytes; view->checksum = cached.checksum;
    if (view->file != TLFS_FILE_VALID) view->state = view->file <= TLFS_FILE_MISSING ? TLFS_CACHED_NO_SOURCE : TLFS_CACHED_SOURCE_BAD;
  } else view->state = TLFS_NONE;
  view->flash_reads = ld->reads; view->flash_read_bytes = ld->read_bytes;
  ld = 0;                                                               // the work memory is the caller's again

  view->us = (cycles() - from) / CPU_MHZ;
  line("  file:  ", tlfs_device_file_why(view->file));
  line("  cache: ", tlfs_device_cache_why(view->cache));
  line("  ", tlfs_device_why(view->state));
  print("  "); print_number(view->us / 1000u, 1); print(" ms, "); print_number(view->flash_read_bytes / 1024u, 1);
  line(" KB read, nothing written", "");
  return view->state;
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
