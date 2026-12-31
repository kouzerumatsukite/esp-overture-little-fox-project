#include "renderer-choice.h"
// External artwork banks use physical addresses independent of the MMU.
#pragma once
#include "board.h"
extern uint32_t detail_phase;
#if TLFS_FIELD_RENDERER
#else
#ifndef ART_CACHE_BYTES
#define ART_CACHE_BYTES 128
#endif
#ifndef ART_BATCH_READ
#define ART_BATCH_READ 1
#endif
#if ART_CACHE_BYTES!=128 && ART_CACHE_BYTES!=256 && ART_CACHE_BYTES!=512
#error "ART_CACHE_BYTES must be 128, 256 or 512"
#endif
// Host tests use the original individual reads, including injected failure
// boundaries. On LX106 a single bounded IRAM routine handles the same chunks.
static inline int detail_read_words(uint32_t from,volatile uint32_t *to,unsigned bytes) {
#if defined(__XTENSA__) && ART_BATCH_READ
  return flash_read_words_batched(from,to,bytes);
#else
  uint32_t block[64];
  while(bytes){
    unsigned n=bytes>256u?256u:bytes;
    if(flash_read(from,block,n))return 1;
    for(unsigned i=0;i<n/4u;++i)*to++=block[i];
    bytes-=n;from+=n;
  }
  return 0;
#endif
}
#endif

static inline uint32_t art_flash_slot(uint32_t address, uint32_t slot) {
#if ST_RGBA || DOUBLE_ART
  // Indexed texels can start at any byte within a mapped word.
  if (address < FLASH_MAPPED) return *flash_window(address & ~3u);
#endif
#if TLFS_FIELD_RENDERER
  // Direct mapped, four 128-byte lines. SPIRead works with aligned words.
  static uint32_t cache[4][32], tags[4];
  const uint32_t line = address & ~127u;
  if (tags[slot] != line) {
    tags[slot] = 0;
    if (flash_read(line, cache[slot], 128)) return 0;
    tags[slot] = line;
  }
  return cache[slot][(address >> 2) & 31];
}

static inline uint32_t art_flash_word(uint32_t address) {
  return art_flash_slot(address, (address >> 7) & 3u);
#else
  // Four independent phase lines. Enlarged stage lines are in word-only
  // IRAM, so they do not borrow from the tightly bounded DRAM stack.
#if defined(__XTENSA__) && DOUBLE_ART && ART_CACHE_BYTES>128
  static uint32_t cache[4][ART_CACHE_BYTES/4] __attribute__((section(".spare")));
#else
  static uint32_t cache[4][ART_CACHE_BYTES/4];
#endif
  static uint32_t tags[4];
  const uint32_t line=address&~(ART_CACHE_BYTES-1u);
  if(tags[slot]!=line) {
    tags[slot]=0;
#if defined(__XTENSA__) && DOUBLE_ART && ART_CACHE_BYTES>128
    if(detail_read_words(line,cache[slot],ART_CACHE_BYTES))return 0;
#else
    if(flash_read(line,cache[slot],ART_CACHE_BYTES))return 0;
#endif
    tags[slot]=line;
  }
  return cache[slot][(address>>2)&(ART_CACHE_BYTES/4-1u)];
}

static inline uint32_t art_flash_word(uint32_t address) {
  return art_flash_slot(address, (address / ART_CACHE_BYTES) & 3u);
#endif
}

static inline uint32_t detail_texel(uint32_t base, uint32_t area, uint32_t offset,
                                    uint32_t phase) {
  uint32_t i = phase * area + offset;
  const uint32_t packed = base >> 31;
  const uint32_t address = (base & 0x7fffffffu) + (i >> packed);
  // Adjacent native pixels alternate between four distant planes.
  // A separate line per plane avoids collisions on aligned crop sizes.
#if DOUBLE_ART
  const uint32_t word = art_flash_slot(address, phase & 3u);
#else
  const uint32_t word = art_flash_word(address);
#endif
  const uint32_t byte = (word >> (8 * (address & 3))) & 255;
  return packed ? 240u | ((byte >> (4 * (i & 1))) & 15) : byte;
}

#if TLFS_FIELD_RENDERER
#if DOUBLE_ART
// Borrow the transition buffer between scene changes. Each crop contains
// four planes of one-byte indices, so its area is also its size in words.
static struct { uint32_t base, start, words; } resident[24];
static unsigned residents, next_word;
static inline void detail_clear(void) { residents = next_word = 0; }

static inline const uint32_t *detail_acquire(uint32_t base, unsigned words,
                                      uint32_t *storage, unsigned capacity) {
  if (!base || !words || (base >> 31)) return 0;
  if (base < FLASH_MAPPED)
    return words <= (FLASH_MAPPED-base)/4 ? flash_window(base) : 0;
  if (!storage || words > capacity) return 0;
  for (unsigned i = 0; i < residents; ++i)
    if (resident[i].base == base && resident[i].words == words)
      return storage + resident[i].start;

  if (next_word + words > capacity) next_word = 0;
  // Invalidate overlaps before writing, even if a later SPI read fails.
  for (unsigned i = 0; i < residents;) {
    if (resident[i].start < next_word + words &&
        resident[i].start + resident[i].words > next_word)
      resident[i] = resident[--residents];
    else ++i;
  }
  // SPIRead needs DRAM. The borrowed IRAM only permits aligned word stores.
  volatile uint32_t *dst = storage + next_word;
  for (unsigned i = 0; i < words;) {
    uint32_t block[64];
    unsigned n = words-i < 64 ? words-i : 64;
    if (flash_read(base + 4*i, block, 4*n)) return 0;
    for (unsigned j = 0; j < n; ++j) dst[i++] = block[j];
    demo_poll();
  }
  if (residents == sizeof resident / sizeof *resident)
    resident[0] = resident[--residents];
  resident[residents].base = base;
  resident[residents].start = next_word;
  resident[residents++].words = words;
  next_word += words;
  return storage + next_word - words;
}
#endif
#else
#if DOUBLE_ART
// Borrow the transition buffer between scene changes. Each crop contains
// four planes of one-byte indices, so its area is also its size in words.
static struct { uint32_t base, start, words; } resident[24];
static unsigned residents, next_word;
static inline void detail_clear(void) { residents = next_word = 0; }

static inline const uint32_t *detail_acquire(uint32_t base, unsigned words,
                                      uint32_t *storage, unsigned capacity) {
  if (!base || !words || (base >> 31)) return 0;
  if (base < FLASH_MAPPED)
    return words <= (FLASH_MAPPED-base)/4 ? flash_window(base) : 0;
  if (!storage || words > capacity) return 0;
  for (unsigned i = 0; i < residents; ++i)
    if (resident[i].base == base && resident[i].words == words)
      return storage + resident[i].start;

  if (next_word + words > capacity) next_word = 0;
  // Invalidate overlaps before writing, even if a later SPI read fails.
  for (unsigned i = 0; i < residents;) {
    if (resident[i].start < next_word + words &&
        resident[i].start + resident[i].words > next_word)
      resident[i] = resident[--residents];
    else ++i;
  }
  // SPIRead needs DRAM. The borrowed IRAM only permits aligned word stores.
  volatile uint32_t *dst = storage + next_word;
  for(unsigned i=0;i<words;) {
#if ART_BATCH_READ
    unsigned limit=256; // <=1 KiB before restoring cache and polling audio
#else
    unsigned limit=64;
#endif
    unsigned n=words-i<limit?words-i:limit;
    if(detail_read_words(base+4*i,dst+i,4*n))return 0;
    i+=n;demo_poll();
  }
  if (residents == sizeof resident / sizeof *resident)
    resident[0] = resident[--residents];
  resident[residents].base = base;
  resident[residents].start = next_word;
  resident[residents++].words = words;
  next_word += words;
  return storage + next_word - words;
}
#endif
#endif
