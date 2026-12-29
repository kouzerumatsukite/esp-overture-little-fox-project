// Makes the flash contents of a pre-provisioned chip for the R4 probe, on the PC. It writes files only; it never
// talks to a board. Build (see loader/README.md):
//   gcc -O2 -Iengine -Iloader loader/tools/provision.c engine/tlfs-source.c engine/tlfs-cache.c loader/littlefs/lfs.c loader/littlefs/lfs_util.c -o provision
//
//   provision --out PREFIX [--file MOVIE | --folder DIR] [--path /movies/overture.tlfsmovie] [--cache MOVIE | --no-cache]
//             [--uncommitted] [--block 4096] [--no-fs] [--empty-folder] [--firmware tlfs-probe.bin] [--unchecked]
//
// PREFIX-littlefs.bin belongs at 0x200000 and PREFIX-cache.bin at 0x040000 (TLFC header, movie at 0x041000);
// PREFIX-flash.bin is the whole 4 MiB chip with the firmware at 0 and 0xFF everywhere else, for an emulator.
// --folder copies every file of a folder on this PC (a movie folder from loader/tools/split-movie.mjs, as it is,
// subfolders as empty folders) to the path. --cache defaults to the same movie as --file. --uncommitted leaves the
// commit marker erased, --empty-folder puts an empty folder at the path instead of a file, and --block and --unchecked make deliberately wrong images: those
// are for the loader's tests only. Do not flash these to a board you care about.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <dirent.h>
#include <sys/stat.h>
#include "littlefs/lfs.h"
#include "tlfs-cache.h"
#include "tlfs-device.h"

static uint8_t *region;
static uint32_t block_size;
static int rd(const struct lfs_config *c, lfs_block_t b, lfs_off_t o, void *to, lfs_size_t n) { (void)c; memcpy(to, region + b * block_size + o, n); return 0; }
static int wr(const struct lfs_config *c, lfs_block_t b, lfs_off_t o, const void *from, lfs_size_t n) { (void)c; memcpy(region + b * block_size + o, from, n); return 0; }
static int er(const struct lfs_config *c, lfs_block_t b) { (void)c; memset(region + b * block_size, 255, block_size); return 0; }
static int sy(const struct lfs_config *c) { (void)c; return 0; }
static void need(int result, const char *what) { if (result < 0) { fprintf(stderr, "LittleFS: %s failed (%d)\n", what, result); exit(2); } }
static void fail(const char *why) { fprintf(stderr, "provision: %s\n", why); exit(1); }

static uint8_t *load(const char *path, uint32_t *bytes) {
  FILE *f = fopen(path, "rb");
  if (!f) fail("cannot open an input file");
  fseek(f, 0, SEEK_END); const long n = ftell(f); fseek(f, 0, SEEK_SET);
  if (n < 0 || n > 0x400000) fail("input file too big");
  uint8_t *b = calloc(1, (size_t)n + 4u);
  if (fread(b, 1, (size_t)n, f) != (size_t)n) fail("cannot read an input file");
  fclose(f);
  *bytes = (uint32_t)n;
  return b;
}
typedef struct {const uint8_t *p; uint32_t n;} Mem;
static int mem_read(void *ctx, uint32_t at, void *to, uint32_t n) { const Mem *m = ctx; if (at > m->n || n > m->n - at) return 0; memcpy(to, m->p + at, n); return 1; }
static TlfsSourceInfo movie_info(const uint8_t *p, uint32_t n, int unchecked) {
  Mem m = {p, n};
  TlfsSource s = {&m, mem_read, n};
  uint8_t scratch[TLFS_READ_CHUNK];
  TlfsSourceInfo info = {n, 0, 0};
  if (tlfs_source_probe(&s, TLFS_LAYOUT_PACK_MAX, scratch, &info) != TLFS_SOURCE_OK) {
    if (!unchecked) fail("the movie does not pass the TLFS preflight (or is bigger than the cache slot)");
    info = (TlfsSourceInfo){n, n >= 56u ? (uint32_t)p[52] | (uint32_t)p[53] << 8 | (uint32_t)p[54] << 16 | (uint32_t)p[55] << 24 : 0u, 0};
  }
  return info;
}
static void save(const char *prefix, const char *suffix, const void *data, uint32_t bytes) {
  char name[1024];
  snprintf(name, sizeof name, "%s-%s.bin", prefix, suffix);
  FILE *f = fopen(name, "wb");
  if (!f || fwrite(data, 1, bytes, f) != bytes || fclose(f)) fail("cannot write an output file");
  printf("%s  %u bytes\n", name, bytes);
}

int main(int argc, char **argv) {
  const char *out = 0, *file = 0, *cache = 0, *from_folder = 0, *firmware = 0, *path = TLFS_DEVICE_PATH;
  uint32_t no_cache = 0, no_fs = 0, folder = 0, uncommitted = 0, unchecked = 0;
  block_size = TLFS_DEVICE_FS_BLOCK;
  for (int i = 1; i < argc; ++i) {
    const char *a = argv[i], *v = i + 1 < argc ? argv[i + 1] : 0;
#define VALUE(name) (!strcmp(a, name) && v && ++i)
    if (VALUE("--out")) out = v;
    else if (VALUE("--file")) file = v;
    else if (VALUE("--path")) path = v;
    else if (VALUE("--cache")) cache = v;
    else if (VALUE("--folder")) from_folder = v;
    else if (VALUE("--block")) block_size = strtoul(v, 0, 0);
    else if (VALUE("--firmware")) firmware = v;
    else if (!strcmp(a, "--no-cache")) no_cache = 1;
    else if (!strcmp(a, "--no-fs")) no_fs = 1;
    else if (!strcmp(a, "--empty-folder")) folder = 1;
    else if (!strcmp(a, "--uncommitted")) uncommitted = 1;
    else if (!strcmp(a, "--unchecked")) unchecked = 1;
    else { fprintf(stderr, "see the top of loader/tools/provision.c for the options\n"); return 1; }
  }
  if (!out) fail("--out PREFIX is needed");
  if (!cache && !no_cache) cache = file;
  const uint32_t fs_bytes = TLFS_LAYOUT_FS_END - TLFS_LAYOUT_FS_START, slot = TLFS_LAYOUT_CACHE_END - TLFS_LAYOUT_CACHE_START;

  // The partition: LittleFS with the movie file (or a folder) at the path.
  region = malloc(fs_bytes);
  memset(region, 255, fs_bytes);
  if (!no_fs) {
    if (block_size < 4096u || fs_bytes % block_size) fail("bad --block");
    static uint8_t read[256], prog[256], look[16], fcache[256];
    const struct lfs_config c = {.read = rd, .prog = wr, .erase = er, .sync = sy, .read_size = 256, .prog_size = 256, .cache_size = 256,
      .block_size = block_size, .block_count = fs_bytes / block_size, .block_cycles = 500, .lookahead_size = 16,
      .read_buffer = read, .prog_buffer = prog, .lookahead_buffer = look};
    static lfs_t lfs;
    need(lfs_format(&lfs, &c), "format"); need(lfs_mount(&lfs, &c), "mount");
    if (file || folder || from_folder) {
      char parent[512];
      snprintf(parent, sizeof parent, "%s", path);
      for (char *slash = parent + 1; (slash = strchr(slash, '/')); ++slash) { *slash = 0; const int r = lfs_mkdir(&lfs, parent); if (r && r != LFS_ERR_EXIST) need(r, "mkdir"); *slash = '/'; }
    }
    if (folder) need(lfs_mkdir(&lfs, path), "mkdir");
    else if (from_folder) {
      need(lfs_mkdir(&lfs, path), "mkdir");
      DIR *d = opendir(from_folder);
      if (!d) fail("cannot open the folder");
      for (struct dirent *e; (e = readdir(d));) {
        if (!strcmp(e->d_name, ".") || !strcmp(e->d_name, "..")) continue;
        char from[1024], to[1024]; struct stat st;
        snprintf(from, sizeof from, "%s/%s", from_folder, e->d_name); snprintf(to, sizeof to, "%s/%s", path, e->d_name);
        if (stat(from, &st)) continue;
        if (S_ISDIR(st.st_mode)) { need(lfs_mkdir(&lfs, to), "mkdir"); continue; }
        uint32_t bytes;
        uint8_t *data = load(from, &bytes);
        const struct lfs_file_config fc = {.buffer = fcache};
        lfs_file_t f;
        need(lfs_file_opencfg(&lfs, &f, to, LFS_O_WRONLY | LFS_O_CREAT | LFS_O_TRUNC, &fc), "open");
        if (lfs_file_write(&lfs, &f, data, bytes) != (lfs_ssize_t)bytes) fail("LittleFS write failed");
        need(lfs_file_close(&lfs, &f), "close");
        free(data);
      }
      closedir(d);
    }
    else if (file) {
      uint32_t bytes;
      uint8_t *movie = load(file, &bytes);
      movie_info(movie, bytes, unchecked);
      const struct lfs_file_config fc = {.buffer = fcache};
      lfs_file_t f;
      need(lfs_file_opencfg(&lfs, &f, path, LFS_O_WRONLY | LFS_O_CREAT | LFS_O_TRUNC, &fc), "open");
      if (lfs_file_write(&lfs, &f, movie, bytes) != (lfs_ssize_t)bytes) fail("LittleFS write failed");
      need(lfs_file_close(&lfs, &f), "close");
      free(movie);
    }
    need(lfs_unmount(&lfs), "unmount");
  }

  // The cache slot: the TLFC header (engine/tlfs-cache.c), then the movie on the next sector.
  uint8_t *slot_bytes = malloc(slot);
  memset(slot_bytes, 255, slot);
  if (cache) {
    uint32_t bytes;
    uint8_t *movie = load(cache, &bytes);
    if (bytes > TLFS_LAYOUT_PACK_MAX || (bytes & 3u) || bytes < 64u) fail("the cached movie does not fit the slot");
    const TlfsSourceInfo info = movie_info(movie, bytes, unchecked);
    if (!tlfs_cache_header(slot_bytes, &info, !uncommitted)) fail("no TLFC header for that movie");
    memcpy(slot_bytes + (TLFS_LAYOUT_DATA_START - TLFS_LAYOUT_CACHE_START), movie, bytes);
    free(movie);
  }
  save(out, "littlefs", region, fs_bytes);
  save(out, "cache", slot_bytes, slot);

  uint8_t *chip = malloc(TLFS_LAYOUT_FLASH_BYTES);
  memset(chip, 255, TLFS_LAYOUT_FLASH_BYTES);
  if (firmware) {
    uint32_t bytes;
    uint8_t *image = load(firmware, &bytes);
    if (bytes > TLFS_LAYOUT_FW_END) fail("the firmware reaches into the cache");
    memcpy(chip, image, bytes);
    free(image);
  }
  memcpy(chip + TLFS_LAYOUT_CACHE_START, slot_bytes, slot);
  memcpy(chip + TLFS_LAYOUT_FS_START, region, fs_bytes);
  save(out, "flash", chip, TLFS_LAYOUT_FLASH_BYTES);
  printf("LittleFS image at 0x%06X, cache at 0x%06X, movie at 0x%06X. This tool only wrote files.\n", TLFS_LAYOUT_FS_START, TLFS_LAYOUT_CACHE_START, TLFS_LAYOUT_DATA_START);
  free(region); free(slot_bytes); free(chip);
  return 0;
}
