// The active-pack cache: what lies in the cache slot of a layout (layout.h). Defined in R4 so that the
// R5 writer has an exact target; in R4 the player only reads it, and only the PC tool writes it into a file.
//
// The slot's first sector holds a 64-byte header (16 little-endian words); the pack itself starts on the
// next sector and is an exact copy of the selected LittleFS file. The rest of both is 0xFF.
//
//   word  0  magic          "OVPC" (0x4350564F)
//   word  1  version        1
//   word  2  layout         the layout number it was made for (layout.h); another layout's cache is ignored
//   word  3  header bytes   64
//   word  4  data offset    from the start of the slot: 4096
//   word  5  pack bytes     the file's length; a multiple of 4, not 0, fits in the slot
//   word  6  pack crc32     CRC-32/ISO-HDLC of the pack bytes
//   word  7  pack kind      1 = ESPTB song (the R4 fixtures), 2 = ESPMovie (not accepted until R2),
//                           3 = a movie folder: a table of its files, then each file on a sector of its own
//   word  8  path crc32     CRC-32 of the LittleFS path it was copied from, without the zero
//   words 9-13              0
//   word 14  header crc32   CRC-32 of words 0..13
//   word 15  commit         exactly 0x314D4F43 ("COM1"), programmed last
//
// For a movie folder (kind 3) the pack is a part table in one sector, then the parts:
//   table word 0 "OVPT" (0x5450564F), word 1 count (1..64), word 2 table bytes (4096), then per part 12 words:
//   name (32 bytes, zero-padded, at most 31 characters, sorted, no two alike), offset from the pack's start
//   (on a sector, after the table, in order, apart), bytes (a multiple of 4, not 0), CRC-32, kind (1 or 2).
// Each part is an exact copy of one file of the folder, so a changed file changes only its own sectors.
//
// An erased (0xFFFFFFFF) or partly programmed commit word, any other value anywhere above, or a pack that
// fails its CRC or its own structural check means: no valid cache. Metadata never names flash addresses.
#pragma once
#include <stdint.h>

#define PACK_MAGIC        0x4350564Fu
#define PACK_VERSION      1u
#define PACK_HEADER_BYTES 64u
#define PACK_DATA_OFFSET  4096u
#define PACK_COMMIT       0x314D4F43u
#define PACK_KIND_ESPTB   1u
#define PACK_KIND_MOVIE   2u
#define PACK_KIND_FOLDER  3u
#define PART_MAGIC        0x5450564Fu
#define PART_MAX          64u
#define PART_NAME         32u              // bytes, with the zero
#define PART_WORDS        12u              // words per entry: name, offset, bytes, crc, kind
#define PART_TABLE_BYTES  4096u
enum {PART_T_MAGIC, PART_T_COUNT, PART_T_BYTES, PART_T_HEAD};
enum {PART_E_OFFSET = PART_NAME / 4u, PART_E_BYTES, PART_E_CRC, PART_E_KIND};
_Static_assert(PART_T_HEAD * 4u + PART_MAX * PART_WORDS * 4u <= PART_TABLE_BYTES, "the part table fits its sector");
enum {PACK_W_MAGIC, PACK_W_VERSION, PACK_W_LAYOUT, PACK_W_HEADER, PACK_W_OFFSET, PACK_W_BYTES, PACK_W_CRC, PACK_W_KIND, PACK_W_PATH,
  PACK_W_HEADER_CRC = 14, PACK_W_COMMIT = 15, PACK_WORDS = 16};

#define ESPTB_MAGIC 0x54505345u            // "ESPT", the first word of a tracker song file
#define MOVIE_MAGIC 0x564D5345u            // "ESMV", the first word of an ESPMovie (docs/espmovie-format.md)

// CRC-32/ISO-HDLC (reflected 0xEDB88320, start and end ~0): 0xCBF43926 for "123456789".
// Start with crc = 0, pass the result back in for the next piece. A nibble table keeps it small.
static inline uint32_t pack_crc_word(uint32_t crc, uint32_t word, uint32_t bytes) {
  static const uint32_t table[16] = {0x00000000u, 0x1DB71064u, 0x3B6E20C8u, 0x26D930ACu, 0x76DC4190u, 0x6B6B51F4u, 0x4DB26158u, 0x5005713Cu,
    0xEDB88320u, 0xF00F9344u, 0xD6D6A3E8u, 0xCB61B38Cu, 0x9B64C2B0u, 0x86D3D2D4u, 0xA00AE278u, 0xBDBDF21Cu};
  crc = ~crc;
  for (uint32_t i = 0; i < bytes; ++i, word >>= 8) {
    crc ^= word & 255u;
    crc = (crc >> 4) ^ table[crc & 15u];
    crc = (crc >> 4) ^ table[crc & 15u];
  }
  return ~crc;
}
// Whole little-endian words (all of a pack is whole words): from RAM or from the mapped flash.
static inline uint32_t pack_crc_words(uint32_t crc, const uint32_t *words, uint32_t count) {
  while (count--) crc = pack_crc_word(crc, *words++, 4u);
  return crc;
}
static inline uint32_t pack_crc_text(const char *s) {
  uint32_t crc = 0;
  for (; *s; ++s) crc = pack_crc_word(crc, (uint8_t)*s, 1u);
  return crc;
}
