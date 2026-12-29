// tlfs-device.c on the PC, against a whole pretended 4 MiB flash chip. Driven by loader/test/device.mjs.
//   device-test IMAGE [cap=N] [image_end=N] [path=P] [work=BYTES] [mutate=WHAT]
// prints one JSON line with what tlfs_device_boot() found. Whatever it is asked, it fails (exit 3 to 6) if a byte
// of the chip changed, if flash was read outside the LittleFS partition and the cache slot, if the mapped window
// was asked for anything but the movie's start, or if the loader needs more than the probe's 4 KiB of work memory.
// Nothing here can write or erase: a loader that called flash_write or an erase would not link.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "board.h"
#include "tlfs-cache.h"
#include "tlfs-device.h"

#define CHIP 0x400000u
static uint8_t *chip;
static uint32_t capacity = CHIP, image_end = 0x30000u;
volatile uint32_t test_registers[0x400];
uint32_t cycles(void) { static uint32_t c; return c += 1600u; }
void uart_pump(void) {}
uint32_t uart_waiting(void) { return 0; }
void print(const char *s) { fputs(s, stderr); }
void print_number(uint32_t n, uint32_t digits) { fprintf(stderr, "%0*u", (int)digits, n); }
uint32_t flash_capacity(void) { return capacity; }
uint32_t flash_free(void) { return image_end; }
int flash_read(uint32_t from, void *to, uint32_t bytes) {
  if (from % 4u || bytes % 4u || (uintptr_t)to % 4u || from > CHIP || bytes > CHIP - from) return 1;
  const int fs = from >= TLFS_LAYOUT_FS_START && bytes <= TLFS_LAYOUT_FS_END - from;
  const int slot = from >= TLFS_LAYOUT_CACHE_START && bytes <= TLFS_LAYOUT_CACHE_END - from;
  if (!fs && !slot) { fprintf(stderr, "\nread outside the partition and the cache at 0x%x\n", from); exit(4); }
  memcpy(to, chip + from, bytes);
  return 0;
}
const uint32_t *flash_window(uint32_t at) {
  if (at != TLFS_LAYOUT_DATA_START) { fprintf(stderr, "\nmapped window asked for 0x%x\n", at); exit(5); }
  return (const uint32_t *)(void *)(chip + at);
}

static uint32_t le(const uint8_t *p) { return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24; }
static void put(uint8_t *p, uint32_t v) { for (int i = 0; i < 4; ++i) p[i] = (uint8_t)(v >> 8 * i); }
static void fix_header(uint8_t *h) {                    // as engine/tlfs-cache.c does
  uint32_t crc = 0xffffffffu;
  for (unsigned i = 0; i < TLFS_CACHE_MARKER_OFFSET; ++i) {
    crc ^= (i >= 24u && i < 28u) ? 0u : h[i];
    for (unsigned b = 0; b < 8; ++b) crc = (crc >> 1) ^ (0xedb88320u & (0u - (crc & 1u)));
  }
  put(h + 24, ~crc);
}
static void mutate(const char *what) {
  uint8_t *h = chip + TLFS_LAYOUT_CACHE_START, *movie = chip + TLFS_LAYOUT_DATA_START;
  const uint32_t n = le(h + 16);
  if (!strcmp(what, "commit-erased")) put(h + 60, 0xffffffffu);                   // cut off before the last write
  else if (!strcmp(what, "commit-partial")) put(h + 60, 0xffff0000u | (TLFS_CACHE_COMMIT & 0xffffu));   // cut off during it
  else if (!strcmp(what, "header-reserved")) { h[40] = 1; fix_header(h); }
  else if (!strcmp(what, "header-crc")) h[25] ^= 1;
  else if (!strcmp(what, "header-layout")) { put(h + 12, 2); fix_header(h); }
  else if (!strcmp(what, "length")) { put(h + 16, n + 4u); fix_header(h); }
  else if (!strcmp(what, "length-huge")) { put(h + 16, TLFS_LAYOUT_PACK_MAX + 4u); fix_header(h); }
  else if (!strcmp(what, "movie-byte")) movie[n / 2u] ^= 4;
  else if (!strcmp(what, "movie-checksum")) { put(h + 20, le(h + 20) ^ 1u); fix_header(h); }
  else if (!strcmp(what, "fs-superblocks")) {           // both copies of the superblock gone
    memset(chip + TLFS_LAYOUT_FS_START + 8u, 0, 8u);
    memset(chip + TLFS_LAYOUT_FS_START + TLFS_DEVICE_FS_BLOCK + 8u, 0, 8u);
  } else { fprintf(stderr, "no mutation %s\n", what); exit(2); }
}

int main(int argc, char **argv) {
  if (argc < 2) { fprintf(stderr, "see the top of device-test.c\n"); return 2; }
  chip = malloc(CHIP); memset(chip, 255, CHIP);
  FILE *f = fopen(argv[1], "rb");
  if (!f || fread(chip, 1, CHIP, f) != CHIP) return 2;
  fclose(f);
  const char *path = 0;
  uint32_t work_bytes = 4096u;
  for (int i = 2; i < argc; ++i) {
    if (!strncmp(argv[i], "cap=", 4)) capacity = strtoul(argv[i] + 4, 0, 0);
    else if (!strncmp(argv[i], "image_end=", 10)) image_end = strtoul(argv[i] + 10, 0, 0);
    else if (!strncmp(argv[i], "path=", 5)) path = argv[i] + 5;
    else if (!strncmp(argv[i], "work=", 5)) work_bytes = strtoul(argv[i] + 5, 0, 0);
    else if (!strncmp(argv[i], "mutate=", 7)) mutate(argv[i] + 7);
    else { fprintf(stderr, "unknown argument %s\n", argv[i]); return 2; }
  }
  if (tlfs_device_work_bytes() > 4096u) { fprintf(stderr, "the loader needs %u bytes, more than the probe's 4096\n", tlfs_device_work_bytes()); return 6; }
  uint8_t *before = malloc(CHIP);
  memcpy(before, chip, CHIP);
  static uint32_t work[2048];
  memset(work, 0xA5, sizeof work);
  TlfsDeviceView v;
  tlfs_device_boot(path, work, work_bytes, &v);
  if (memcmp(before, chip, CHIP)) { fprintf(stderr, "the chip changed\n"); return 3; }
  const uint32_t at = v.words ? (uint32_t)((const uint8_t *)v.words - chip) : 0;
  printf("{\"parts\":%u,\"changed\":%u,\"refused\":\"%s\",", v.parts, v.changed, v.refused);
  printf("\"state\":%u,\"chip\":%u,\"file\":%u,\"cache\":%u,\"movie_at\":%u,\"bytes\":%u,\"checksum\":%u,\"file_bytes\":%u,\"reads\":%u,\"read_bytes\":%u,\"work\":%u}\n",
    v.state, v.chip, v.file, v.cache, at, v.bytes, v.checksum, v.file_bytes, v.flash_reads, v.flash_read_bytes, tlfs_device_work_bytes());
  free(before); free(chip);
  return 0;
}
