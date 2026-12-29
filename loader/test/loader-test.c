// The movie loader on the PC, against a whole pretended flash chip. Driven by loader/test/run.sh.
//   loader-test guards                              layout guard cases; exits 0 when all pass
//   loader-test IMAGE LAYOUT [cap=N] [image_end=N] [path=P] [mutate=WHAT] [work=BYTES]
// prints one JSON line with what movie_boot_with() found. Whatever it is asked, it fails (exit 3..6) if the
// loader changed a byte of the chip, read flash outside the layout's LittleFS partition, looked outside
// the cache slot through the mapped window, or used more work memory than the picture buffer it borrows.
// There is no flash_write or flash_erase here at all: a loader that called one would not link.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "board.h"
#include "movie_loader.h"
#include "pack_cache.h"

#define MAX_CHIP 0x1000000u
#define W_H_BYTES (128u * 48u)                 // engine/main.c's picture buffer px, which the chip lends the loader
static uint32_t *chip, chip_bytes, capacity = 0x400000u, image_end = 0xC8000u;
static const MovieLayout *layout;
volatile uint32_t test_registers[0x400];
uint32_t cycles(void) { static uint32_t c; return c += 1600u; }
void uart_pump(void) {}
uint32_t uart_waiting(void) { return 0; }
void print(const char *s) { fputs(s, stderr); }
void print_number(uint32_t n, uint32_t digits) { fprintf(stderr, "%0*u", (int)digits, n); }
uint32_t flash_capacity(void) { return capacity; }
uint32_t flash_free(void) { return image_end; }
int flash_read(uint32_t from, void *to, uint32_t bytes) {
  if (from % 4u || bytes % 4u || (uintptr_t)to % 4u || from > chip_bytes || bytes > chip_bytes - from) return 1;
  if (!layout || from < layout->fs_start || bytes > layout->fs_end - from) { fprintf(stderr, "\nread outside the partition at 0x%x\n", from); exit(4); }
  memcpy(to, (char *)chip + from, bytes);
  return 0;
}
const uint32_t *flash_window(uint32_t at) {
  if (!layout || at < layout->cache_start || at >= layout->cache_end) { fprintf(stderr, "\nmapped look outside the cache at 0x%x\n", at); exit(5); }
  return chip + at / 4u;
}

static int guards(void) {
  const MovieLayout *one = movie_layout(1), *two = movie_layout(2);
  int bad = 0;
#define EXPECT(l, cap, end, want) do { const uint32_t got = movie_layout_check(l, cap, end); \
    if (got != (want)) { fprintf(stderr, "guard %s cap=0x%x end=0x%x: %u, wanted %u\n", #l, (unsigned)(cap), (unsigned)(end), got, (unsigned)(want)); bad = 1; } } while (0)
  EXPECT(one, 0x400000u, 0x30000u, LAYOUT_OK);
  EXPECT(two, 0x400000u, 0xC8000u, LAYOUT_OK);
  EXPECT(two, 0x400000u, 0xE0000u, LAYOUT_OK);                          // exactly at the end of its room
  EXPECT(one, 0x400000u, 0xC8000u, LAYOUT_IMAGE);                       // today's all-in-one image on layout 1
  EXPECT(two, 0x400000u, 0xE1000u, LAYOUT_IMAGE);
  EXPECT(two, 0x400000u, 0, LAYOUT_IMAGE);
  for (uint32_t cap = 0x100000u; cap <= 0x1000000u; cap <<= 1) if (cap != 0x400000u) { EXPECT(one, cap, 0x30000u, LAYOUT_CAPACITY); EXPECT(two, cap, 0xC8000u, LAYOUT_CAPACITY); }
  EXPECT(two, 0, 0xC8000u, LAYOUT_CAPACITY);                            // unknown JEDEC id
  EXPECT((const MovieLayout *)0, 0x400000u, 0xC8000u, LAYOUT_UNKNOWN);
  EXPECT(movie_layout(3), 0x400000u, 0xC8000u, LAYOUT_UNKNOWN);
  MovieLayout l = *two;
  l.cache_start += 4u;                    EXPECT(&l, 0x400000u, 0xC8000u, LAYOUT_SHAPE);      // not on a sector
  l = *two; l.fs_end = 0x401000u;         EXPECT(&l, 0x400000u, 0xC8000u, LAYOUT_SHAPE);      // past the chip
  l = *two; l.fs_end = 0xFFFFF000u;       EXPECT(&l, 0x400000u, 0xC8000u, LAYOUT_SHAPE);      // would wrap in a sum
  l = *two; l.cache_end = l.cache_start + 4096u; EXPECT(&l, 0x400000u, 0xC8000u, LAYOUT_SHAPE); // no room behind the header
  l = *two; l.cache_end = l.cache_start;  EXPECT(&l, 0x400000u, 0xC8000u, LAYOUT_SHAPE);
  l = *two; l.firmware_end = 0xE1000u;    EXPECT(&l, 0x400000u, 0xC8000u, LAYOUT_OVERLAP);    // firmware into the cache
  l = *two; l.fs_start = 0xF0000u;        EXPECT(&l, 0x400000u, 0xC8000u, LAYOUT_OVERLAP);    // LittleFS into the cache
  l = *two; l.cache_start = 0x100000u; l.cache_end = 0x120000u; l.fs_start = 0x200000u; EXPECT(&l, 0x400000u, 0xC8000u, LAYOUT_NOT_MAPPED);
  l = *two; l.fs_block = 8192u; l.fs_end = 0x3F9000u; EXPECT(&l, 0x400000u, 0xC8000u, LAYOUT_FS_GEOMETRY);
  l = *two; l.fs_block = 3000u;           EXPECT(&l, 0x400000u, 0xC8000u, LAYOUT_FS_GEOMETRY);
  l = *two; l.fs_end = l.fs_start + 4096u; EXPECT(&l, 0x400000u, 0xC8000u, LAYOUT_FS_GEOMETRY);
  fprintf(stderr, bad ? "layout guards: FAILED\n" : "layout guards: all passed\n");
  return bad;
}

static void fix_header(uint32_t *h) { h[PACK_W_HEADER_CRC] = pack_crc_words(0, h, PACK_W_HEADER_CRC); }
static void fix_pack(uint32_t *h) { h[PACK_W_CRC] = pack_crc_words(0, h + PACK_DATA_OFFSET / 4u, h[PACK_W_BYTES] / 4u); fix_header(h); }
static void mutate(const char *what) {
  uint32_t *h = chip + layout->cache_start / 4u, *data = h + PACK_DATA_OFFSET / 4u, n = h[PACK_W_BYTES];
  if (!strcmp(what, "cache-bit")) data[n / 8u] ^= 0x100u;                                         // a flipped bit, CRC now wrong
  else if (!strcmp(what, "cache-bit-crc")) { data[n / 8u] ^= 0x100u; h[PACK_W_CRC] = pack_crc_words(0, data, n / 4u); fix_header(h); }
  else if (!strcmp(what, "commit-erased")) h[PACK_W_COMMIT] = 0xFFFFFFFFu;                         // cut off before the last write
  else if (!strcmp(what, "commit-partial")) h[PACK_W_COMMIT] = 0xFFFF0000u | (PACK_COMMIT & 0xFFFFu);   // cut off during it
  else if (!strcmp(what, "header-reserved")) h[10] = 1u;
  else if (!strcmp(what, "header-crc")) h[PACK_W_HEADER_CRC] ^= 1u;
  else if (!strcmp(what, "cache-too-long")) { h[PACK_W_BYTES] = layout->cache_end - layout->cache_start - PACK_DATA_OFFSET + 4u; fix_header(h); }
  else if (!strcmp(what, "cache-odd-length")) { h[PACK_W_BYTES] = n - 2u; fix_header(h); }
  else if (!strcmp(what, "cache-movie-kind")) { h[PACK_W_KIND] = PACK_KIND_MOVIE; fix_header(h); }
  // A movie folder's cache: only its own checks may catch these, the pack CRC is made right again.
  else if (!strcmp(what, "part-bit")) { uint32_t *e = data + PART_T_HEAD; data[e[PART_E_OFFSET] / 4u + e[PART_E_BYTES] / 8u] ^= 0x100u; fix_pack(h); }
  else if (!strcmp(what, "part-bit-crc")) { uint32_t *e = data + PART_T_HEAD, *p = data + e[PART_E_OFFSET] / 4u; p[e[PART_E_BYTES] / 8u] ^= 0x100u;
    e[PART_E_CRC] = pack_crc_words(0, p, e[PART_E_BYTES] / 4u); fix_pack(h); }
  else if (!strcmp(what, "table-same-name")) { memcpy(data + PART_T_HEAD + PART_WORDS, data + PART_T_HEAD, PART_NAME); fix_pack(h); }
  else if (!strcmp(what, "table-offset")) { data[PART_T_HEAD + PART_E_OFFSET] += 4u; fix_pack(h); }
  else if (!strcmp(what, "table-overlap")) { data[PART_T_HEAD + PART_WORDS + PART_E_OFFSET] = data[PART_T_HEAD + PART_E_OFFSET]; fix_pack(h); }
  else if (!strcmp(what, "table-count")) { data[PART_T_COUNT] = PART_MAX + 1u; fix_pack(h); }
  else if (!strcmp(what, "table-past-end")) { data[PART_T_HEAD + PART_E_BYTES] = n; fix_pack(h); }
  else if (!strcmp(what, "cache-wipe")) memset(h, 255, PACK_DATA_OFFSET);
  else if (!strcmp(what, "fs-superblocks")) {                           // both copies of the superblock gone
    memset((char *)chip + layout->fs_start + 8u, 0, 8u);
    memset((char *)chip + layout->fs_start + layout->fs_block + 8u, 0, 8u);
  } else { fprintf(stderr, "no mutation %s\n", what); exit(2); }
}

int main(int argc, char **argv) {
  if (argc == 2 && !strcmp(argv[1], "guards")) return guards();
  if (argc < 3) { fprintf(stderr, "see the top of loader-test.c\n"); return 2; }
  layout = movie_layout(strtoul(argv[2], 0, 0));
  if (!layout) { fprintf(stderr, "no layout %s\n", argv[2]); return 2; }
  chip = malloc(MAX_CHIP); memset(chip, 255, MAX_CHIP);
  FILE *f = fopen(argv[1], "rb");
  if (!f) return 2;
  chip_bytes = (uint32_t)fread(chip, 1, MAX_CHIP, f);
  fclose(f);
  const char *path = MOVIE_PATH;
  uint32_t work_bytes = W_H_BYTES;
  for (int i = 3; i < argc; ++i) {
    if (!strncmp(argv[i], "cap=", 4)) capacity = strtoul(argv[i] + 4, 0, 0);
    else if (!strncmp(argv[i], "image_end=", 10)) image_end = strtoul(argv[i] + 10, 0, 0);
    else if (!strncmp(argv[i], "path=", 5)) path = argv[i] + 5;
    else if (!strncmp(argv[i], "work=", 5)) work_bytes = strtoul(argv[i] + 5, 0, 0);
    else if (!strncmp(argv[i], "mutate=", 7)) mutate(argv[i] + 7);
    else { fprintf(stderr, "unknown argument %s\n", argv[i]); return 2; }
  }
  if (movie_work_bytes() > W_H_BYTES) { fprintf(stderr, "the loader needs %u bytes, more than the %u-byte picture it borrows\n", movie_work_bytes(), W_H_BYTES); return 6; }
  uint32_t *before = malloc(chip_bytes);
  memcpy(before, chip, chip_bytes);
  static uint32_t work[8192];
  memset(work, 0xA5, sizeof work);
  MovieView v;
  movie_boot_with(layout, path, work, work_bytes, &v);
  if (memcmp(before, chip, chip_bytes)) { fprintf(stderr, "the chip changed\n"); return 3; }
  const uint32_t at = v.pack ? (uint32_t)((const uint32_t *)v.pack - chip) * 4u : 0;
  printf("{\"parts\":%u,\"changed\":%u,\"refused\":\"%s\",", v.parts, v.changed, v.refused);
  { uint32_t b = 0; const uint32_t *p = movie_part(&v, "a overture.esptb", &b); printf("\"part_a\":%u,", p ? b : 0); }
  printf("\"state\":%u,\"source\":%u,\"cache\":%u,\"layout\":%u,\"pack_at\":%u,\"bytes\":%u,\"kind\":%u,\"source_bytes\":%u,\"flash_read\":%u,\"mapped_read\":%u,\"work\":%u}\n",
    v.state, v.source, v.cache, v.layout, at, v.bytes, v.kind, v.source_bytes, v.flash_read_bytes, v.mapped_read_bytes, movie_work_bytes());
  free(before); free(chip);
  return 0;
}
