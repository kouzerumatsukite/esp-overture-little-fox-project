// The chip side of R4, read only. See tlfs-device.h and loader/README.md.
//
// The LittleFS part is adapted from the ESP32 Macro Tracker's esp8266/src/files.c (MIT, Copyright (c) 2026
// Kouzerumatsukite, commit 5f189b650c52f3bdb3439735efddc416096087ad): the bounded read-only mount with 64-byte
// caches, the partition-bounded block reader and the bounded folder walk. Changed: one explicit partition and exact
// block geometry instead of fixed candidates and superblock-reported sizes, one selected movie (a file or a folder)
// instead of a song search, no scratch copy, and the movie checks of engine/tlfs-source.c and engine/tlfs-cache.c
// instead of ESPTB ones.
#include "board.h"
#include "littlefs/lfs.h"
#include "tlfs-cache.h"
#include "tlfs-device.h"
#if MOVIE_COPY
#include "movie.h"
#include "stage-model.h"
#endif
#pragma GCC optimize ("no-tree-loop-distribute-patterns")   // no strlen() inside strlen()

#ifndef LFS_READONLY
#error "the loader links LittleFS read-only: build lfs.c with -DLFS_READONLY"
#endif
#define CACHE 64u                          // LittleFS read and cache size, as in the tracker
#define PATH 128u
#define PIECES (TLFS_SOURCE_MAX_SECTIONS + 1u)   // head.tlfs, then one file per section
#define WALK 256u                          // folder entries looked at, at most
#define HEAD_MAX 4096u                     // head.tlfs: the header, the directory and any padding before the first section

typedef struct {uint32_t at, bytes, tag;} Piece;   // where a folder file lies in the movie it joins into; tag 0 = head.tlfs
typedef struct {
  lfs_t lfs;
  struct lfs_config config;
  struct lfs_file_config file_config;
  lfs_file_t file;
  lfs_dir_t dir;
  struct lfs_info info;
  uint32_t reads, read_bytes, file_at;
  uint32_t us, last;                                 // the clock of the CPU turns over every 27 seconds, so every read adds what has passed
  uint32_t cache[3][CACHE / 4u], lookahead[2];
  uint32_t scratch[TLFS_READ_CHUNK / 4u], other[TLFS_READ_CHUNK / 4u], bounce[TLFS_READ_CHUNK / 4u];
  Piece piece[PIECES];
  uint32_t pieces, open_piece, folder_length;        // open_piece: which piece's file is open, PIECES = none
  char path[PATH];
#if MOVIE_COPY
  TlfsStageWork stage;
  const TlfsSource *movie;                           // what is being looked at or copied
  uint32_t from, to, work, moved;                    // the part of the bar that this step has, and how far it is, in bytes read
  uint32_t part, drawn;                              // of the bar, 0 to 256; and when it was drawn
  uint32_t names, names_many, name_next, name_start, name_end;   // the list of names in the movie, how many are passed, and where its section lies
  char name[44];
#endif
} Loader;
static Loader *ld;

static void tick(void) { const uint32_t now = cycles(), passed = (now - ld->last) / CPU_MHZ; ld->us += passed; ld->last += passed * CPU_MHZ; }
uint32_t tlfs_device_work_bytes(void) { return sizeof(Loader); }

// ---- Physical flash, inside one region only, aligned reads of at most 256 bytes ----------------
typedef struct {uint32_t start, end;} Region;
static int region_read(void *ctx, uint32_t at, void *to, uint32_t n) {
  const Region *r = ctx;
  if (at < r->start || at > r->end || n > r->end - at || n > TLFS_READ_CHUNK) return 0;
  if ((at & 3u) || (n & 3u)) return 0;
  void *into = ((uintptr_t)to & 3u) ? (void *)ld->bounce : to;   // flash_read wants a word-aligned buffer
  ++ld->reads; ld->read_bytes += n; tick();
  if (flash_read(at, into, n)) return 0;
  if (into != to) { uint8_t *d = to; const uint8_t *s = into; for (uint32_t i = 0; i < n; ++i) d[i] = s[i]; }
  return 1;
}

// ---- LittleFS, read-only, inside the layout's partition only ---------------------------------
static int read_block(const struct lfs_config *c, lfs_block_t block, lfs_off_t offset, void *to, lfs_size_t size) {
  const uint32_t blocks = (TLFS_LAYOUT_FS_END - TLFS_LAYOUT_FS_START) / c->block_size;
  if (block >= blocks || offset > c->block_size || size > c->block_size - offset || (offset & 3u) || (size & 3u) || ((uintptr_t)to & 3u))
    return LFS_ERR_IO;
  ++ld->reads; ld->read_bytes += size; tick();
  return flash_read(TLFS_LAYOUT_FS_START + block * c->block_size + offset, to, size) ? LFS_ERR_IO : 0;
}
static uint32_t mount(void) {
  ld->config = (struct lfs_config){.read = read_block, .read_size = CACHE, .prog_size = CACHE, .cache_size = CACHE,
    .block_size = TLFS_DEVICE_FS_BLOCK, .block_count = (TLFS_LAYOUT_FS_END - TLFS_LAYOUT_FS_START) / TLFS_DEVICE_FS_BLOCK,   // exact
    .block_cycles = -1, .lookahead_size = sizeof ld->lookahead,
    .read_buffer = ld->cache[0], .prog_buffer = ld->cache[1], .lookahead_buffer = ld->lookahead};
  return !lfs_mount(&ld->lfs, &ld->config);
}
static uint32_t open_file(const char *path) {
  ld->file_config = (struct lfs_file_config){.buffer = ld->cache[2]};
  ld->file_at = 0;
  return !lfs_file_opencfg(&ld->lfs, &ld->file, path, LFS_O_RDONLY, &ld->file_config);
}
// Bytes of the open file at `at`: reads are mostly in order, so seek only when they are not.
static uint32_t file_bytes_at(uint32_t at, void *to, uint32_t n) {
  if (at != ld->file_at && lfs_file_seek(&ld->lfs, &ld->file, (lfs_soff_t)at, LFS_SEEK_SET) != (lfs_soff_t)at) { ld->file_at = 0xFFFFFFFFu; return 0; }
  if (lfs_file_read(&ld->lfs, &ld->file, to, n) != (lfs_ssize_t)n) { ld->file_at = 0xFFFFFFFFu; return 0; }
  ld->file_at = at + n;
  return 1;
}
#if MOVIE_COPY
// ---- What the screen says meanwhile ------------------------------------------------------------
#ifndef TFT
#define BAR_US 300000u                                  // a picture on the OLED takes three planes, and the copy waits for it
#else
#define BAR_US 100000u
#endif
static void bar(uint32_t now) {
  if (!now && (cycles() - ld->drawn) / CPU_MHZ < BAR_US) return;
  ld->drawn = cycles();
  screen_loading("Loading...", ld->name, ld->part);
}
static void say(const char *name) { uint32_t i = 0; for (; name[i] && i < sizeof ld->name - 1u; ++i) ld->name[i] = name[i]; ld->name[i] = 0; }
static void step(const char *name, uint32_t to, uint32_t work) {        // the bar goes on from where it is, up to `to`, while `work` bytes are read
  ld->from = ld->part; ld->to = to > ld->part ? to : ld->part; ld->work = work | 1u; ld->moved = 0;
  say(name); bar(1);
}
static void moved(uint32_t n) {
  ld->moved += n;
  if (ld->to <= ld->from) return;
  const uint32_t at = ld->moved < ld->work ? ld->moved : ld->work, part = ld->from + (at >> 4) * (ld->to - ld->from) / ((ld->work >> 4) + 1u);
  if (part > ld->part) { ld->part = part; bar(0); }
}
#else
#define moved(n) ((void)0)
#endif
static int file_read(void *ctx, uint32_t at, void *to, uint32_t n) { (void)ctx; moved(n); return file_bytes_at(at, to, n); }

// ---- A movie folder ---------------------------------------------------------------------------
static uint32_t le(const uint8_t *p) { return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24; }
static uint32_t tag_good(uint32_t tag) {               // four of A-Z and 0-9: a file name on every system
  for (uint32_t i = 0; i < 4u; ++i, tag >>= 8) { const uint32_t c = tag & 255u; if (!((c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9'))) return 0; }
  return 1;
}
// ld->path = the folder, "/", and the file of piece i ("head.tlfs" or "TAG.tlfs").
static void piece_path(uint32_t i) {
  static const char head[] = "head.tlfs";
  char *p = ld->path + ld->folder_length;
  *p++ = '/';
  if (!ld->piece[i].tag) for (uint32_t k = 0; head[k]; ++k) *p++ = head[k];
  else { for (uint32_t k = 0, t = ld->piece[i].tag; k < 4u; ++k, t >>= 8) *p++ = (char)(t & 255u); *p++ = '.'; *p++ = 't'; *p++ = 'l'; *p++ = 'f'; *p++ = 's'; }
  *p = 0;
}
static uint32_t open_piece(uint32_t i) {
  if (ld->open_piece == i) return 1;
  if (ld->open_piece < PIECES) lfs_file_close(&ld->lfs, &ld->file);
  ld->open_piece = PIECES;
  piece_path(i);
  if (!open_file(ld->path)) return 0;
  ld->open_piece = i;
  return 1;
}
// The folder as one movie: each piece from its own file, zero bytes between them, as the packer writes them.
static int folder_read(void *ctx, uint32_t at, void *to, uint32_t n) {
  (void)ctx; moved(n);
  uint8_t *d = to;
  while (n) {
    uint32_t i = 0;
    while (i < ld->pieces && ld->piece[i].at + ld->piece[i].bytes <= at) ++i;
    if (i == ld->pieces || at < ld->piece[i].at) {     // a gap, or behind the last piece
      const uint32_t until = i == ld->pieces ? at + n : ld->piece[i].at, k = until - at < n ? until - at : n;
      for (uint32_t j = 0; j < k; ++j) d[j] = 0;
      d += k; at += k; n -= k;
      continue;
    }
    const uint32_t in = at - ld->piece[i].at, left = ld->piece[i].bytes - in, k = left < n ? left : n;
    if (!open_piece(i) || !file_bytes_at(in, d, k)) return 0;
    d += k; at += k; n -= k;
  }
  return 1;
}
static void refuse(TlfsDeviceView *v, const char *name) {
  for (uint32_t i = 0; i < sizeof v->refused - 1u && name[i]; ++i) v->refused[i] = name[i];
}
// Reads head.tlfs, builds the piece table from its directory, and checks that the folder holds exactly those
// files with exactly those lengths. Files starting with a dot are taken as uploads in progress and left out.
// TLFS_FILE_VALID here means only that the set is complete; the joined movie is checked afterwards.
static uint32_t look_at_folder(const char *path, TlfsDeviceView *v, uint32_t *bytes) {
  uint32_t length = 0;
  while (path[length]) ++length;
  if (length + 11u > PATH) return TLFS_FILE_FOLDER_SET;
  for (uint32_t i = 0; i < length; ++i) ld->path[i] = path[i];
  ld->folder_length = length;
  ld->pieces = 1; ld->piece[0] = (Piece){0, 0, 0}; ld->open_piece = PIECES;
  uint8_t *p = (uint8_t *)ld->scratch;
  if (!open_piece(0)) { refuse(v, "head.tlfs"); return TLFS_FILE_FOLDER_SET; }
  const lfs_soff_t head = lfs_file_size(&ld->lfs, &ld->file);
  if (head < 64 || head > (lfs_soff_t)HEAD_MAX || (head & 3) || !file_bytes_at(0, p, 64u)) { refuse(v, "head.tlfs"); return TLFS_FILE_HEADER; }
  const uint32_t movie = le(p + 12), count = le(p + 20);
  if (le(p) != 0x4d464c54u || le(p + 24) != 24u || !count || count > TLFS_SOURCE_MAX_SECTIONS || 64u + count * 24u > (uint32_t)head) {
    refuse(v, "head.tlfs"); return TLFS_FILE_HEADER;
  }
  uint32_t last = 64u + count * 24u;
  for (uint32_t i = 0; i < count; ++i) {
    if (!file_bytes_at(64u + i * 24u, p, 24u)) return TLFS_FILE_IO;
    const uint32_t tag = le(p), at = le(p + 8), n = le(p + 12);
    if (!tag_good(tag) || at < last || (at & 3u) || (n & 3u) || at > movie || n > movie - at) { refuse(v, "head.tlfs"); return TLFS_FILE_DIRECTORY; }
    for (uint32_t j = 1; j < ld->pieces; ++j) if (ld->piece[j].tag == tag) { refuse(v, "head.tlfs"); return TLFS_FILE_DIRECTORY; }
    ld->piece[ld->pieces++] = (Piece){at, n, tag};
    last = at + n;
  }
  ld->piece[0].bytes = (uint32_t)head;
  if (ld->piece[1].at != (uint32_t)head) { refuse(v, "head.tlfs"); return TLFS_FILE_DIRECTORY; }   // the head ends where the first section starts
  if (movie > TLFS_LAYOUT_PACK_MAX) return TLFS_FILE_SIZE;
  *bytes = movie;
  lfs_file_close(&ld->lfs, &ld->file); ld->open_piece = PIECES;

  // Exactly the listed files, each with its listed length; nothing else but uploads in progress.
  ld->path[length] = 0;
  lfs_dir_t *dir = &ld->dir;
  if (lfs_dir_open(&ld->lfs, dir, ld->path)) return TLFS_FILE_IO;
  uint32_t found = 0, walked = 0, result = TLFS_FILE_VALID;
  for (int got; result == TLFS_FILE_VALID && (got = lfs_dir_read(&ld->lfs, dir, &ld->info)) != 0;) {
    if (got < 0 || ++walked > WALK) { result = TLFS_FILE_IO; break; }
    const char *name = ld->info.name;
    if (name[0] == '.') continue;
    uint32_t i = 0, tag = 0, size = 0;
    while (name[size]) ++size;
    if (size == 9u && name[0] == 'h' && name[1] == 'e' && name[2] == 'a' && name[3] == 'd' && name[4] == '.' && name[5] == 't' && name[6] == 'l' && name[7] == 'f' && name[8] == 's') i = 0;
    else {
      if (size == 9u && name[4] == '.' && name[5] == 't' && name[6] == 'l' && name[7] == 'f' && name[8] == 's')
        tag = (uint32_t)(uint8_t)name[0] | (uint32_t)(uint8_t)name[1] << 8 | (uint32_t)(uint8_t)name[2] << 16 | (uint32_t)(uint8_t)name[3] << 24;
      for (i = 1; i < ld->pieces && (!tag || ld->piece[i].tag != tag); ++i) {}
      if (i == ld->pieces) { refuse(v, name); result = TLFS_FILE_FOLDER_SET; break; }   // a file the head does not list
    }
    if (ld->info.type != LFS_TYPE_REG || ld->info.size != ld->piece[i].bytes) { refuse(v, name); result = TLFS_FILE_FOLDER_SET; break; }
    ++found;
  }
  lfs_dir_close(&ld->lfs, dir);
  if (result == TLFS_FILE_VALID && found != ld->pieces) { refuse(v, "(a listed file)"); result = TLFS_FILE_FOLDER_SET; }   // one is missing
  v->parts = ld->pieces;
  return result;
}
// How many folder files differ from the same bytes of the cached movie (all of them when the lengths differ).
static uint32_t pieces_changed(const TlfsSource *copy, uint32_t movie) {
  uint8_t *p = (uint8_t *)ld->scratch, *q = (uint8_t *)ld->other;
  uint32_t changed = 0;
  for (uint32_t i = 0; i < ld->pieces; ++i) {
    const Piece *pc = &ld->piece[i];
    uint32_t same = copy->bytes == movie;
    for (uint32_t off = 0; same && off < pc->bytes; off += TLFS_READ_CHUNK) {
      const uint32_t n = pc->bytes - off < TLFS_READ_CHUNK ? pc->bytes - off : TLFS_READ_CHUNK;
      if (!folder_read(0, pc->at + off, p, n) || !copy->read_at(copy->ctx, pc->at + off, q, n)) { same = 0; break; }
      for (uint32_t k = 0; k < n; ++k) same &= p[k] == q[k];
    }
    changed += !same;
  }
  return changed;
}

#if MOVIE_COPY
// ---- A new movie: into the cache ---------------------------------------------------------------
static int copy_erase(void *ctx, uint32_t at) { (void)ctx; return !flash_movie_erase(at); }
static int copy_write(void *ctx, uint32_t at, const void *from, uint32_t n) { (void)ctx; return !flash_movie_write(at, from, n); }
// Names are for people only: a list that is missing or wrong just says nothing.
static uint32_t word(uint32_t at, uint32_t *v) { return ld->movie->read_at(ld->movie->ctx, at, v, 4u) == 1; }
static void find_names(void) {
  uint32_t count, e[6];
  ld->names = ld->names_many = 0;
  if (!word(20u, &count)) return;
  for (uint32_t i = 0; i < count && i < TLFS_SOURCE_MAX_SECTIONS; ++i) {
    if (ld->movie->read_at(ld->movie->ctx, 64u + i * 24u, e, sizeof e) != 1) return;
    if (e[0] != 0x454d414eu) continue;                                  // "NAME"
    if (e[3] < 16u || e[4] > (e[3] - 16u) / 8u) return;
    ld->names = e[2] + 16u; ld->names_many = e[4]; ld->name_start = e[2]; ld->name_end = e[2] + e[3];
    if (!ld->names_many || !word(ld->names, &ld->name_next)) ld->names_many = 0;
    return;
  }
}
static void name_at(uint32_t at) {                                      // the last thing that begins before `at`
  uint32_t found = 0;
  while (ld->names_many && ld->name_next < at) {
    found = ld->names; ld->names += 8u;
    if (!--ld->names_many || !word(ld->names, &ld->name_next)) ld->names_many = 0;
  }
  uint32_t text, w[sizeof ld->name / 4u];
  if (!found || !word(found + 4u, &text) || (text & 3u) || text < ld->name_start || text >= ld->name_end) return;
  uint32_t n = ld->name_end - text;
  if (n > sizeof w) n = sizeof w;
  if (ld->movie->read_at(ld->movie->ctx, text, w, n) != 1) return;
  for (uint32_t i = 0; i < n; ++i) {
    const uint32_t c = w[i >> 2] >> ((i & 3u) * 8u) & 255u;
    ld->name[i] = c < 32u || c > 126u || i == n - 1u ? 0 : (char)c;
    if (!ld->name[i]) break;
  }
}
static void copy_progress(void *ctx, uint32_t at) {
  (void)ctx;
  if (at >= ld->movie->bytes) { ld->part = 208; step("almost ready", 256, ld->movie->bytes); return; }
  if (!at) { ld->from = ld->part; ld->to = 0; find_names(); }           // from here on, the bar follows the copy
  const uint32_t from = ld->from;
  ld->part = from + (at >> 8) * (208u - from) / (ld->movie->bytes >> 8);
  if (at && (cycles() - ld->drawn) / CPU_MHZ < BAR_US) return;
  name_at(at + 4096u); bar(1);
  print("  "); print_number(ld->part * 100u / 256u, 1); print("% "); print(ld->name); print("\r\n"); uart_pump();
}
static int copy_check(void *ctx, const TlfsSource *source) {             // all that movie_open() asks, before anything is erased
  (void)ctx;
  const uint32_t bad = movie_check_source(source, (uint8_t *)ld->scratch, 0);
  if (bad) { print("  this player cannot play it: "); print(movie_error(bad)); print("\r\n"); }
  return !bad;
}
static uint32_t copy_in(const TlfsSource *source, const TlfsSource *flash, uint32_t image_end, TlfsDeviceView *view) {
  const TlfsStageFlash target = {*flash, copy_erase, copy_write, image_end, 1, copy_progress};
  TlfsStageStats stats;
  print("  a new movie, loading it\r\n");
  step("checking", 96, source->bytes * 4u + source->bytes / 2u);
  view->copy = (uint32_t)tlfs_stage_model(&target, source, copy_check, 0, &ld->stage, &stats);
  view->erased = stats.erased; view->written = stats.programmed;
  print(view->copy <= TLFS_STAGE_REUSED ? "  done\r\n" : "  FAILED\r\n");
  return view->copy <= TLFS_STAGE_REUSED;
}
#endif

// ---- Report ----------------------------------------------------------------------------------
const char *tlfs_device_why(uint32_t state) {
  static const char *const why[] = {"nothing bound", "the cache is an exact copy of the file", "the file is not there; the valid cache stays bound",
    "the file was refused; the valid cache stays bound", "a different valid file waits; this firmware does not copy, so the old cache stays bound",
    "the new movie is in the cache now", "the new movie could not be copied"};
  return state < sizeof why / sizeof why[0] ? why[state] : "?";
}
const char *tlfs_device_chip_why(uint32_t chip) {
  static const char *const why[] = {"4 MiB, the program ends before the cache", "the flash chip is not 4 MiB (or its size is unknown)",
    "the program reaches into the cache (the all-in-one demo is far too big for this layout)", "not enough work memory"};
  return chip < sizeof why / sizeof why[0] ? why[chip] : "?";
}
const char *tlfs_device_file_why(uint32_t file) {
  static const char *const why[] = {"not looked at", "no LittleFS with this layout's place and 4 KiB blocks", "not there",
    "a movie folder whose files do not match its head.tlfs (one missing, one extra, a wrong length, or a folder inside)",
    "empty, not whole words, or too big for the cache slot", "cannot be read",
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
  print(MOVIE_COPY ? "TLFS loader: " : "TLFS loader (R4, read only): "); print(path); print("\r\n");
  const uint32_t capacity = flash_capacity(), image_end = flash_free();
  if (!work || ((uintptr_t)work & 3u) || bytes < sizeof(Loader)) view->chip = TLFS_CHIP_WORK;
  else if (capacity != TLFS_LAYOUT_FLASH_BYTES) view->chip = TLFS_CHIP_CAPACITY;
  else if (!tlfs_layout_candidate_fits(capacity, image_end, 64u)) view->chip = TLFS_CHIP_IMAGE;
  if (view->chip != TLFS_CHIP_OK) { line("  refused: ", tlfs_device_chip_why(view->chip)); line("  ", tlfs_device_why(TLFS_NONE)); return TLFS_NONE; }
  ld = (Loader *)work;
  *ld = (Loader){.open_piece = PIECES, .last = from};
  uint8_t *p = (uint8_t *)ld->scratch, *q = (uint8_t *)ld->other;

#if MOVIE_COPY
  say(""); bar(1);
#endif
  // The cache slot: only its own region of the chip may be read.
  Region slot = {TLFS_LAYOUT_CACHE_START, TLFS_LAYOUT_CACHE_END};
  TlfsSource flash = {&slot, region_read, TLFS_LAYOUT_FLASH_BYTES};
  TlfsCache cache = {0};
  TlfsSourceInfo cached = {0}, found = {0};
  view->cache = (uint32_t)tlfs_cache_probe(&flash, image_end, p, &cache, &cached) + 1u;

  // The file, or the folder.
  if (!mount()) view->file = TLFS_FILE_NO_FS;
  else {
    TlfsSource source = {0};
    uint32_t opened = 0, folder = 0;
    if (lfs_stat(&ld->lfs, path, &ld->info)) view->file = TLFS_FILE_MISSING;
    else if (ld->info.type == LFS_TYPE_DIR) {
      folder = 1;
      uint32_t movie = 0;
      view->file = look_at_folder(path, view, &movie);
      if (view->file == TLFS_FILE_VALID) { source = (TlfsSource){0, folder_read, movie}; opened = 1; }
    } else if (!open_file(path)) view->file = TLFS_FILE_MISSING;
    else {
      const lfs_soff_t size = lfs_file_size(&ld->lfs, &ld->file);
      source = (TlfsSource){0, file_read, size > 0 ? (uint32_t)size : 0u};
      opened = 1;
      if (size < 0) { view->file = TLFS_FILE_IO; opened = 2; }
    }
    if (opened == 1) {
      view->file_bytes = source.bytes;
      static const uint32_t from_source[] = {TLFS_FILE_VALID, TLFS_FILE_SIZE, TLFS_FILE_IO, TLFS_FILE_HEADER, TLFS_FILE_DIRECTORY, TLFS_FILE_CHECKSUM};
#if MOVIE_COPY
      ld->movie = &source; step("", 64, source.bytes * 2u);
#endif
      const TlfsSourceResult r = tlfs_source_probe(&source, TLFS_LAYOUT_PACK_MAX, p, &found);
      view->file = (uint32_t)r < sizeof from_source / sizeof from_source[0] ? from_source[r] : TLFS_FILE_IO;
      if (view->file == TLFS_FILE_VALID && view->cache == TLFS_CACHE_OK + 1u) {
        TlfsSource copy = tlfs_cache_source(&cache);
#if MOVIE_COPY
        if (found.checksum == cached.checksum) step("", 256, source.bytes);
#endif
        const int same = found.checksum == cached.checksum ? tlfs_source_equal(&source, &copy, p, q) : 0;   // bytes, not CRCs
        if (same < 0) view->file = TLFS_FILE_IO;
        view->state = same > 0 ? TLFS_READY : TLFS_CACHED_NEW_WAITS;
        if (folder && same >= 0) view->changed = same > 0 ? 0 : pieces_changed(&copy, source.bytes);
      } else if (folder && view->file == TLFS_FILE_VALID) view->changed = ld->pieces;
#if MOVIE_COPY
      if (view->file == TLFS_FILE_VALID && view->state != TLFS_READY) {
        const uint32_t copied = copy_in(&source, &flash, image_end, view);
        view->cache = (uint32_t)tlfs_cache_probe(&flash, image_end, p, &cache, &cached) + 1u;   // what is there now, and nothing else, counts
        view->state = copied && view->cache == TLFS_CACHE_OK + 1u ? TLFS_COPIED : TLFS_COPY_FAILED;
      }
#endif
    }
    if (!folder && opened) lfs_file_close(&ld->lfs, &ld->file);
    if (folder && ld->open_piece < PIECES) lfs_file_close(&ld->lfs, &ld->file);
    lfs_unmount(&ld->lfs);
  }
  if (view->cache == TLFS_CACHE_OK + 1u) {
    view->words = flash_window(TLFS_LAYOUT_DATA_START);
    view->bytes = cached.bytes; view->checksum = cached.checksum;
    if (view->file != TLFS_FILE_VALID) view->state = view->file <= TLFS_FILE_MISSING ? TLFS_CACHED_NO_SOURCE : TLFS_CACHED_SOURCE_BAD;
  } else view->state = TLFS_NONE;
  tick(); view->us = ld->us;
  view->flash_reads = ld->reads; view->flash_read_bytes = ld->read_bytes;
  ld = 0;                                                               // the work memory is the caller's again

  line("  file:  ", tlfs_device_file_why(view->file));
  if (view->refused[0]) line("  refused: ", view->refused);
  if (view->parts) { print("  folder: "); print_number(view->parts, 1); print(" files, "); print_number(view->changed, 1); line(" differ from the cache", ""); }
  line("  cache: ", tlfs_device_cache_why(view->cache));
  line("  ", tlfs_device_why(view->state));
  print("  "); print_number(view->us / 1000u, 1); print(" ms, "); print_number(view->flash_read_bytes / 1024u, 1);
  if (view->erased) { print(" KB read, "); print_number(view->erased * 4u, 1); line(" KB of the cache rewritten", ""); }
  else line(" KB read, nothing written", "");
  return view->state;
}

// ---- What LittleFS needs from the C library (as in the tracker's files.c) ---------------------
#ifdef __XTENSA__
#if MOVIE_COPY
void *memmove(void *to, const void *from, size_t n) {
  uint8_t *d = to; const uint8_t *s = from;
  if (d < s) while (n--) *d++ = *s++;
  else while (n--) d[n] = s[n];
  return to;
}
#endif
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
