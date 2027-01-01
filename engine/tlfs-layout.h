// PROVISIONAL 4 MiB TLFS geometry, for read-only host checks only.
// Not a partition table for legacy builds. No erase/write permission implied.
#pragma once
#include <stdint.h>
#define TLFS_LAYOUT_FLASH_BYTES 0x400000u
#define TLFS_LAYOUT_SECTOR      0x001000u
#define TLFS_LAYOUT_FW_END      0x040000u
#define TLFS_LAYOUT_CACHE_START TLFS_LAYOUT_FW_END
#define TLFS_LAYOUT_DATA_START  (TLFS_LAYOUT_CACHE_START+TLFS_LAYOUT_SECTOR)
#define TLFS_LAYOUT_MAPPED_END  0x100000u   // the CPU looks at the first MiB directly; what lies behind it is read in small pieces
#define TLFS_LAYOUT_CACHE_END   0x200000u
#define TLFS_LAYOUT_FS_START    0x200000u
#define TLFS_LAYOUT_FS_END      0x3f8000u
#define TLFS_LAYOUT_PACK_MAX    (TLFS_LAYOUT_CACHE_END-TLFS_LAYOUT_DATA_START)
// All of a movie but the dots of its far pictures (the section DOTS, which comes last) must lie before this
#define TLFS_LAYOUT_NEAR_MAX    (TLFS_LAYOUT_MAPPED_END-TLFS_LAYOUT_DATA_START)
_Static_assert(TLFS_LAYOUT_NEAR_MAX==782336u && TLFS_LAYOUT_PACK_MAX==1830912u, "candidate capacity");
_Static_assert(TLFS_LAYOUT_FS_END<=TLFS_LAYOUT_FLASH_BYTES, "filesystem bounds");
_Static_assert(TLFS_LAYOUT_CACHE_END<=TLFS_LAYOUT_FS_START, "cache and FS overlap");
// fw_end is the verified physical exclusive end of the complete firmware image,
// not a mapped address. This does not establish ownership of the cache.
static inline int tlfs_layout_candidate_fits(uint32_t flash_bytes, uint32_t fw_end,
                                             uint32_t pack_bytes) {
  return flash_bytes==TLFS_LAYOUT_FLASH_BYTES && fw_end>0u &&
    fw_end<=TLFS_LAYOUT_FW_END && pack_bytes>=64u && !(pack_bytes&3u) &&
    pack_bytes<=TLFS_LAYOUT_PACK_MAX;
}
