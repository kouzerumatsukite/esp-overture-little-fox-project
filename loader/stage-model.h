// R5 host transaction model only. No ESP8266 flash adapter or build integration.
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
} TlfsStageFlash;

// MUST check complete nested movie semantics from this exact immutable source.
// A preflight CRC check alone is NOT sufficient. No device implementation yet.
typedef int (*TlfsStageSemantic)(void *ctx, const TlfsSource *src);
typedef struct {
  uint32_t erased, programmed, reused;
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
