// External artwork banks use physical addresses independent of the MMU.
#pragma once
#include "board.h"
extern uint32_t detail_phase;

static inline uint32_t art_flash_word(uint32_t address) {
#if ST_RGBA
  // RGBA words are aligned. Check each one so crops can straddle 1 MiB.
  if (address < FLASH_MAPPED) return *flash_window(address);
#endif
  // Direct mapped, four 128-byte lines. SPIRead works with aligned words.
  static uint32_t cache[4][32], tags[4];
  const uint32_t line = address & ~127u, slot = (address >> 7) & 3u;
  if (tags[slot] != line) {
    tags[slot] = 0;
    if (flash_read(line, cache[slot], 128)) return 0;
    tags[slot] = line;
  }
  return cache[slot][(address >> 2) & 31];
}

static inline uint32_t detail_texel(uint32_t base, uint32_t area, uint32_t offset,
                                    uint32_t phase) {
  uint32_t i = phase * area + offset;
  const uint32_t packed = base >> 31;
  const uint32_t address = (base & 0x7fffffffu) + (i >> packed);
  const uint32_t byte = (art_flash_word(address) >> (8 * (address & 3))) & 255;
  return packed ? 240u | ((byte >> (4 * (i & 1))) & 15) : byte;
}
