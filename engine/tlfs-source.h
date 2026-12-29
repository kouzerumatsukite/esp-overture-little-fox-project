// Read-only TLFS source preflight, independent of rendering and the filesystem.
// The source must remain immutable until the caller is finished with it.
#pragma once
#include <stdint.h>

#define TLFS_READ_CHUNK 256u
#define TLFS_SOURCE_MAX_SECTIONS 32u

typedef int (*TlfsReadAt)(void *ctx, uint32_t offset, void *dst, uint32_t bytes);
// read_at returns 1 only for an exact read, 0 for any I/O error or short read.
typedef struct { void *ctx; TlfsReadAt read_at; uint32_t bytes; } TlfsSource;
typedef struct { uint32_t bytes, checksum, sections; } TlfsSourceInfo;
typedef enum {
  TLFS_SOURCE_OK, TLFS_SOURCE_SIZE, TLFS_SOURCE_IO, TLFS_SOURCE_HEADER,
  TLFS_SOURCE_DIRECTORY, TLFS_SOURCE_CHECKSUM
} TlfsSourceResult;

// Preflight only: header, directory, section prefixes, complete CRCs.
// Does NOT validate nested records, songs, roles or player resource limits.
// No source writes, allocations, mapped pointers or published playback state.
// scratch must be at least TLFS_READ_CHUNK bytes, not shared with read_at.
// info is left untouched on failure. max_bytes is a caller-supplied bound.
TlfsSourceResult tlfs_source_probe(const TlfsSource *src, uint32_t max_bytes,
                                  uint8_t scratch[TLFS_READ_CHUNK], TlfsSourceInfo *info);
