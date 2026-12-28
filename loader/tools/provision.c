// Makes the flash contents for a pre-provisioned movie, on the PC: a LittleFS partition image with the
// selected file in it, and the matching active-pack cache (pack_cache.h). It writes files only; it never
// talks to a board. Build:  gcc -O2 -Iloader loader/tools/provision.c loader/layout.c loader/esptb.c loader/littlefs/lfs.c loader/littlefs/lfs_util.c -o provision
//
//   provision --layout N --out PREFIX [--file PACK] [--path /movies/overture.espmovie]
//             [--cache PACK | --no-cache] [--cache-path P] [--cache-layout N] [--block 4096] [--no-fs]
//             [--firmware demo.bin] [--full] [--unchecked]
//
// PREFIX-littlefs.bin belongs at the layout's LittleFS start, PREFIX-cache.bin at its cache start.
// --full (or --firmware) also writes PREFIX-flash.bin, the whole chip: the firmware at 0, the cache, the
// partition, 0xFF everywhere else, for an emulator. --cache defaults to the same pack as --file.
// --unchecked lets a pack through that the player would refuse (any bytes at all for --file), and --block/--cache-layout/--cache-path
// make deliberately wrong images: those are for the loader's tests only.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "esptb.h"
#include "layout.h"
#include "littlefs/lfs.h"
#include "pack_cache.h"

static uint8_t *region;
static uint32_t block_size;
static int rd(const struct lfs_config *c, lfs_block_t b, lfs_off_t o, void *to, lfs_size_t n) { (void)c; memcpy(to, region + b * block_size + o, n); return 0; }
static int wr(const struct lfs_config *c, lfs_block_t b, lfs_off_t o, const void *from, lfs_size_t n) { (void)c; memcpy(region + b * block_size + o, from, n); return 0; }
static int er(const struct lfs_config *c, lfs_block_t b) { (void)c; memset(region + b * block_size, 255, block_size); return 0; }
static int sy(const struct lfs_config *c) { (void)c; return 0; }
static void need(int result, const char *what) { if (result < 0) { fprintf(stderr, "LittleFS: %s failed (%d)\n", what, result); exit(2); } }
static void fail(const char *why) { fprintf(stderr, "provision: %s\n", why); exit(1); }

static uint32_t *load(const char *path, uint32_t *bytes) {
  FILE *f = fopen(path, "rb");
  if (!f) fail("cannot open a pack file");
  fseek(f, 0, SEEK_END); const long n = ftell(f); fseek(f, 0, SEEK_SET);
  if (n < 0 || n > 0x400000) fail("pack file too big");
  uint32_t *words = calloc(1, (size_t)n + 4u);
  if (fread(words, 1, (size_t)n, f) != (size_t)n) fail("cannot read a pack file");
  fclose(f);
  *bytes = (uint32_t)n;
  return words;
}
static int word_of(void *ctx, uint32_t i, uint32_t *out) { *out = ((const uint32_t *)ctx)[i]; return 1; }
static void check(const uint32_t *words, uint32_t bytes, uint32_t room, int unchecked, int raw) {
  if (raw) return;                                                      // a deliberately odd LittleFS file
  if (!bytes || bytes % 4u) fail("a pack is whole 32-bit words");
  if (bytes > room) fail("the pack does not fit this layout's cache slot");
  if (unchecked) return;
  if (words[0] == MOVIE_MAGIC) fail("ESPMovie packs are not accepted until the R2 reader exists");
  if (words[0] != ESPTB_MAGIC || !esptb_valid(word_of, (void *)words, bytes / 4u)) fail("the pack is not a valid ESPTB song");
}
static void save(const char *prefix, const char *suffix, const void *data, uint32_t bytes) {
  char name[1024];
  snprintf(name, sizeof name, "%s-%s.bin", prefix, suffix);
  FILE *f = fopen(name, "wb");
  if (!f || fwrite(data, 1, bytes, f) != bytes || fclose(f)) fail("cannot write an output file");
  printf("%s  %u bytes\n", name, bytes);
}

int main(int argc, char **argv) {
  const char *out = 0, *file = 0, *cache = 0, *firmware = 0, *path = "/movies/overture.espmovie", *cache_path = 0;
  uint32_t layout_id = 0, cache_layout = 0, no_cache = 0, no_fs = 0, full = 0, unchecked = 0;
  block_size = 0;
  for (int i = 1; i < argc; ++i) {
    const char *a = argv[i], *v = i + 1 < argc ? argv[i + 1] : 0;
#define VALUE(name) (!strcmp(a, name) && v && ++i)
    if (VALUE("--layout")) layout_id = strtoul(v, 0, 0);
    else if (VALUE("--out")) out = v;
    else if (VALUE("--file")) file = v;
    else if (VALUE("--path")) path = v;
    else if (VALUE("--cache")) cache = v;
    else if (VALUE("--cache-path")) cache_path = v;
    else if (VALUE("--cache-layout")) cache_layout = strtoul(v, 0, 0);
    else if (VALUE("--block")) block_size = strtoul(v, 0, 0);
    else if (VALUE("--firmware")) firmware = v;
    else if (!strcmp(a, "--no-cache")) no_cache = 1;
    else if (!strcmp(a, "--no-fs")) no_fs = 1;
    else if (!strcmp(a, "--full")) full = 1;
    else if (!strcmp(a, "--unchecked")) unchecked = 1;
    else { fprintf(stderr, "see the top of loader/tools/provision.c for the options\n"); return 1; }
  }
  const MovieLayout *l = movie_layout(layout_id);
  if (!l || !out) fail("--layout 1|2 and --out PREFIX are needed");
  if (!block_size) block_size = l->fs_block;
  if (!cache && !no_cache) cache = file;
  const uint32_t room = l->cache_end - l->cache_start - PACK_DATA_OFFSET, fs_bytes = l->fs_end - l->fs_start;

  // The partition.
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
    if (file) {
      uint32_t bytes;
      uint32_t *words = load(file, &bytes);
      check(words, bytes, room, unchecked, unchecked);
      char folder[512];
      snprintf(folder, sizeof folder, "%s", path);
      for (char *slash = folder + 1; (slash = strchr(slash, '/')); ++slash) { *slash = 0; const int r = lfs_mkdir(&lfs, folder); if (r && r != LFS_ERR_EXIST) need(r, "mkdir"); *slash = '/'; }
      const struct lfs_file_config fc = {.buffer = fcache};
      lfs_file_t f;
      need(lfs_file_opencfg(&lfs, &f, path, LFS_O_WRONLY | LFS_O_CREAT | LFS_O_TRUNC, &fc), "open");
      if (lfs_file_write(&lfs, &f, words, bytes) != (lfs_ssize_t)bytes) fail("LittleFS write failed");
      need(lfs_file_close(&lfs, &f), "close");
      free(words);
    }
    need(lfs_unmount(&lfs), "unmount");
  }

  // The cache slot.
  const uint32_t slot = l->cache_end - l->cache_start;
  uint8_t *cache_bytes = malloc(slot);
  memset(cache_bytes, 255, slot);
  if (cache) {
    uint32_t bytes;
    uint32_t *words = load(cache, &bytes), *h = (uint32_t *)cache_bytes;
    check(words, bytes, room, unchecked, 0);
    memcpy(cache_bytes + PACK_DATA_OFFSET, words, bytes);
    memset(h, 0, PACK_HEADER_BYTES);
    h[PACK_W_MAGIC] = PACK_MAGIC; h[PACK_W_VERSION] = PACK_VERSION; h[PACK_W_LAYOUT] = cache_layout ? cache_layout : l->id;
    h[PACK_W_HEADER] = PACK_HEADER_BYTES; h[PACK_W_OFFSET] = PACK_DATA_OFFSET; h[PACK_W_BYTES] = bytes;
    h[PACK_W_CRC] = pack_crc_words(0, words, bytes / 4u);
    h[PACK_W_KIND] = words[0] == MOVIE_MAGIC ? PACK_KIND_MOVIE : PACK_KIND_ESPTB;
    h[PACK_W_PATH] = pack_crc_text(cache_path ? cache_path : path);
    h[PACK_W_HEADER_CRC] = pack_crc_words(0, h, PACK_W_HEADER_CRC);
    h[PACK_W_COMMIT] = PACK_COMMIT;                                     // last, as the R5 writer will do it
    free(words);
  }
  save(out, "littlefs", region, fs_bytes);
  save(out, "cache", cache_bytes, slot);

  if (full || firmware) {
    uint8_t *chip = malloc(l->capacity);
    memset(chip, 255, l->capacity);
    if (firmware) {
      uint32_t bytes;
      uint32_t *image = load(firmware, &bytes);
      if (bytes > l->firmware_end) fail("the firmware is bigger than this layout allows");
      memcpy(chip, image, bytes);
      free(image);
    }
    memcpy(chip + l->cache_start, cache_bytes, slot);
    memcpy(chip + l->fs_start, region, fs_bytes);
    save(out, "flash", chip, l->capacity);
    free(chip);
  }
  printf("LittleFS image at 0x%06X, cache at 0x%06X (layout %u). This tool only wrote files.\n", l->fs_start, l->cache_start, l->id);
  free(region); free(cache_bytes);
  return 0;
}
