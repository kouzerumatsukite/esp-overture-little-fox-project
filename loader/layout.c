// Partition guards for the movie loader. See layout.h.
#include "layout.h"

#define ALIGNED(x) (((x) & (MOVIE_SECTOR - 1u)) == 0u)
#define CHECK_ROW(n) \
  _Static_assert(ALIGNED(MOVIE_L##n##_FIRMWARE_END) && ALIGNED(MOVIE_L##n##_CACHE_START) && ALIGNED(MOVIE_L##n##_CACHE_END) && \
    ALIGNED(MOVIE_L##n##_FS_START) && ALIGNED(MOVIE_L##n##_FS_END), "layout " #n ": every boundary on a sector"); \
  _Static_assert(MOVIE_L##n##_FIRMWARE_END <= MOVIE_L##n##_CACHE_START && MOVIE_L##n##_CACHE_START + 2u * MOVIE_SECTOR <= MOVIE_L##n##_CACHE_END && \
    MOVIE_L##n##_CACHE_END <= MOVIE_MAPPED && MOVIE_L##n##_CACHE_END <= MOVIE_L##n##_FS_START && \
    MOVIE_L##n##_FS_START < MOVIE_L##n##_FS_END && MOVIE_L##n##_FS_END <= MOVIE_L##n##_CAPACITY, "layout " #n ": in order, apart, cache mapped"); \
  _Static_assert((MOVIE_L##n##_FS_END - MOVIE_L##n##_FS_START) % MOVIE_L##n##_FS_BLOCK == 0u, "layout " #n ": whole LittleFS blocks")
CHECK_ROW(1);
CHECK_ROW(2);

static const MovieLayout layouts[] = {MOVIE_LAYOUT_ROW(1), MOVIE_LAYOUT_ROW(2)};

const MovieLayout *movie_layout(uint32_t id) {
  for (uint32_t i = 0; i < sizeof layouts / sizeof layouts[0]; ++i) if (layouts[i].id == id) return &layouts[i];
  return 0;
}

uint32_t movie_layout_check(const MovieLayout *l, uint32_t capacity, uint32_t image_end) {
  if (!l) return LAYOUT_UNKNOWN;
  if (!capacity || capacity != l->capacity) return LAYOUT_CAPACITY;          // unknown or another chip: no guessing
  const uint32_t edges[] = {l->firmware_end, l->cache_start, l->cache_end, l->fs_start, l->fs_end};
  for (uint32_t i = 0; i < 5u; ++i) if (!ALIGNED(edges[i]) || edges[i] > capacity) return LAYOUT_SHAPE;
  if (l->cache_start >= l->cache_end || l->cache_end - l->cache_start < 2u * MOVIE_SECTOR || l->fs_start >= l->fs_end) return LAYOUT_SHAPE;
  if (l->firmware_end > l->cache_start || l->cache_end > l->fs_start) return LAYOUT_OVERLAP;  // firmware < cache < LittleFS
  if (l->cache_end > MOVIE_MAPPED) return LAYOUT_NOT_MAPPED;
  if (!image_end || image_end > l->firmware_end) return LAYOUT_IMAGE;           // the program would reach into the cache
  const uint32_t block = l->fs_block, span = l->fs_end - l->fs_start;
  if (block < MOVIE_SECTOR || block > 65536u || (block & (block - 1u)) || span % block || span / block < 2u) return LAYOUT_FS_GEOMETRY;
  return LAYOUT_OK;
}

const char *movie_layout_why(uint32_t result) {
  static const char *const why[] = {"ok", "no such layout in this firmware", "the flash chip is not the size this layout is for (or unknown)",
    "a boundary is not on a 4 KiB sector or lies outside the chip", "the regions overlap or are out of order",
    "the cache lies outside the mapped first MiB", "the program image reaches into the cache", "the LittleFS block size does not fit the partition"};
  return result < sizeof why / sizeof why[0] ? why[result] : "?";
}
