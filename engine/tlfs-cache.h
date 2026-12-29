// TLFC v1: metadata for a fixed TLFS active-pack cache. Host reference only.
#pragma once
#include "tlfs-source.h"
#include "tlfs-layout.h"
#define TLFS_CACHE_MAGIC 0x43464c54u // TLFC
#define TLFS_CACHE_VERSION 1u
#define TLFS_CACHE_HEADER_BYTES 64u
#define TLFS_CACHE_LAYOUT_ID 1u
#define TLFS_CACHE_COMMIT 0x54494d43u // CMIT
#define TLFS_CACHE_MARKER_OFFSET 60u

typedef enum {
  TLFS_CACHE_OK, TLFS_CACHE_GEOMETRY, TLFS_CACHE_IO,
  TLFS_CACHE_METADATA, TLFS_CACHE_UNCOMMITTED, TLFS_CACHE_CONTENT
} TlfsCacheResult;
typedef struct {
  TlfsSource flash; // complete physical flash image, immutable throughout probe
  uint32_t bytes; // set only on successful probe
} TlfsCache;

// Encode a metadata record for host fixtures. Marker is erased (0xffffffff)
// unless committed is nonzero. Does not perform or authorize any flash writes.
int tlfs_cache_header(uint8_t header[TLFS_CACHE_HEADER_BYTES],
                      const TlfsSourceInfo *info, int committed);
// Caller supplies verified physical firmware end and physical flash size in
// flash.bytes; this does not establish partition ownership. No dynamic memory.
// cache/info remain unchanged on failure. Successful probe is envelope-only;
// mapped movie_open() must still validate full semantics before playback.
TlfsCacheResult tlfs_cache_probe(const TlfsSource *flash, uint32_t fw_end,
                                uint8_t scratch[TLFS_READ_CHUNK],
                                TlfsCache *cache, TlfsSourceInfo *info);
// Adapt the fixed slot to a source. cache must remain alive and immutable.
TlfsSource tlfs_cache_source(TlfsCache *cache);
// Exact comparison, not CRC equality: 1 equal, 0 different, -1 I/O/argument error.
// Both sources must be stable. Two caller-provided, non-overlapping buffers.
int tlfs_source_equal(const TlfsSource *a, const TlfsSource *b,
                      uint8_t first[TLFS_READ_CHUNK], uint8_t second[TLFS_READ_CHUNK]);
