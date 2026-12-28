// Flash layouts for the movie loader (R4 prototype, see loader/README.md and docs/content-loader.md).
// Physical flash offsets, half-open [start, end). These tables are the one place that names them:
// build.sh reads MOVIE_Ln_FIRMWARE_END from here for its linker check, and the PC tools use the same table.
// Nothing here is guessed at run time: a chip that does not match a layout exactly is left alone.
#pragma once
#include <stdint.h>

#define MOVIE_SECTOR 4096u                 // the flash erases in 4 KiB sectors
#define MOVIE_MAPPED 0x100000u             // only the first MiB is visible at 0x40200000

// Layout 1: the standalone player of docs/content-loader.md. Its firmware must stay below 256 KiB,
// so today's all-in-one demo (about 800 KB) can never use it; the build refuses to link it.
#define MOVIE_L1_CAPACITY      0x400000u
#define MOVIE_L1_FIRMWARE_END  0x040000u
#define MOVIE_L1_CACHE_START   0x040000u
#define MOVIE_L1_CACHE_END     0x100000u
#define MOVIE_L1_FS_START      0x200000u
#define MOVIE_L1_FS_END        0x3F8000u
#define MOVIE_L1_FS_BLOCK      4096u

// Layout 2: a trial for R4 only. The all-in-one demo keeps its place and the cache is the 128 KiB
// at the end of the mapped MiB, enough for tracker songs but not for a whole movie.
#define MOVIE_L2_CAPACITY      0x400000u
#define MOVIE_L2_FIRMWARE_END  0x0E0000u
#define MOVIE_L2_CACHE_START   0x0E0000u
#define MOVIE_L2_CACHE_END     0x100000u
#define MOVIE_L2_FS_START      0x200000u
#define MOVIE_L2_FS_END        0x3F8000u
#define MOVIE_L2_FS_BLOCK      4096u

// Both: the LittleFS place and block size of Minespclone's no-SDK adapter (504 blocks of 4 KiB), with
// 0x100000..0x200000 and the last 32 KiB (EEPROM and RF calibration on many boards) never read or written.

typedef struct {
  uint32_t id, capacity;                   // capacity: the JEDEC size this layout is for, exactly
  uint32_t firmware_end;                   // the program image must end at or before this
  uint32_t cache_start, cache_end;         // the active-pack slot: one metadata sector, then the pack
  uint32_t fs_start, fs_end, fs_block;     // the LittleFS partition and its block size
} MovieLayout;

#define MOVIE_LAYOUT_ROW(n) {n, MOVIE_L##n##_CAPACITY, MOVIE_L##n##_FIRMWARE_END, MOVIE_L##n##_CACHE_START, MOVIE_L##n##_CACHE_END, \
  MOVIE_L##n##_FS_START, MOVIE_L##n##_FS_END, MOVIE_L##n##_FS_BLOCK}

// The layout with this number, or 0.
const MovieLayout *movie_layout(uint32_t id);

enum {
  LAYOUT_OK, LAYOUT_UNKNOWN, LAYOUT_CAPACITY, LAYOUT_SHAPE, LAYOUT_OVERLAP, LAYOUT_NOT_MAPPED, LAYOUT_IMAGE, LAYOUT_FS_GEOMETRY
};
// Checks a layout against the chip (its JEDEC capacity, 0 = unknown) and the end of the program image.
// Every boundary is checked on its own, without sums that could wrap. LAYOUT_OK or why not.
uint32_t movie_layout_check(const MovieLayout *layout, uint32_t capacity, uint32_t image_end);
const char *movie_layout_why(uint32_t result);
