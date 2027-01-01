// The copy of a movie into its cache, as one transaction (R5). The PC tests run it against a simulated chip that loses its
// power at every point; loader/tlfs-device.c runs the same code on the ESP8266 when it is built with MOVIE_COPY=1.
#pragma once
#include "tlfs-cache.h"

// The callbacks must be synchronous: 1 means success, any other value means
// stop. A failed mutation may have partially or fully reached flash.
// Authorization must come from the caller's independently verified layout,
// ownership and quiescence; a TLFM/TLFC header cannot authorize writes.
typedef struct {
  TlfsSource flash;
  int (*erase_sector)(void *ctx, uint32_t physical_offset);
  int (*program)(void *ctx, uint32_t physical_offset, const void *src, uint32_t bytes);
  uint32_t fw_end;
  int authorized;
  // May be 0. Called before every sector of the movie (`at` bytes of it are done) and, with at = its length, when only
  // the last comparison is left. For a progress bar: it must not touch the flash, and the source is free to read.
  void (*progress)(void *ctx, uint32_t at);
} TlfsStageFlash;

// MUST check complete nested movie semantics from this exact immutable source.
// A preflight CRC check alone is NOT sufficient. No device implementation yet.
typedef int (*TlfsStageSemantic)(void *ctx, const TlfsSource *src);
typedef struct {
  uint32_t erased, programmed, reused, kept;   // kept: sectors that held the right bytes already
} TlfsStageStats;
typedef struct {
  _Alignas(4) uint8_t first[TLFS_READ_CHUNK], second[TLFS_READ_CHUNK];
} TlfsStageWork;
typedef enum {
  TLFS_STAGE_OK, TLFS_STAGE_REUSED, TLFS_STAGE_DENIED, TLFS_STAGE_GEOMETRY,
  TLFS_STAGE_SOURCE, TLFS_STAGE_SEMANTIC, TLFS_STAGE_IO, TLFS_STAGE_VERIFY
} TlfsStageResult;

// Run at most once per cold boot/explicit stopped activation. No retries.
// Source remains immutable and disjoint from the owned cache until return.
// Stats count successful callback operations only, even on failure. A valid
// committed new cache may exist after a reported I/O failure at the final
// marker; the next complete cache probe is authoritative. A single slot does
// not retain the old movie once the metadata sector has been erased.
TlfsStageResult tlfs_stage_model(const TlfsStageFlash *target,
    const TlfsSource *src, TlfsStageSemantic semantic, void *semantic_ctx,
    TlfsStageWork *work, TlfsStageStats *stats);
