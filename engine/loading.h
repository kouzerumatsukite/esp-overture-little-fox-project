// The little picture before the show, while the player takes a movie from LittleFS: a title, a bar and a name.
// 128 x 64 dots, as the show; engine/tft.c and engine/grey.c put it on their screens. Columns of 8 dots, bit 0 on top, like the font.
#pragma once
#include <stdint.h>
#include "player.h"
#define LOADING_TITLE_Y 4u                                 // among the 16 rows of the words, where the story speaks
#define LOADING_BAR_Y 34u
#define LOADING_NAME_Y 47u
static void loading_columns(uint8_t columns[128], const char *text, uint32_t middle) {
  uint32_t n = 0;
  for (uint32_t i = 0; i < 128u; ++i) columns[i] = 0;
  for (uint32_t i = 0; text[i]; ++i) n += title_font[(uint32_t)(text[i] - 32)][1] >> 24;
  n = middle ? n < 128u ? (128u - n) / 2u : 0u : 2u;
  for (; *text; ++text) {
    const uint32_t *glyph = title_font[(uint32_t)(*text - 32)], wide = glyph[1] >> 24;
    for (uint32_t k = 0; k < wide && n < 128u; ++k) columns[n++] = (uint8_t)(glyph[k >> 2] >> ((k & 3u) * 8u));
  }
}
static uint8_t loading_bar(uint32_t x, uint32_t part) {    // a frame from 14 to 113, filled from the left
  if (x < 14u || x > 113u) return 0;
  if (x == 14u || x == 113u) return 0x7Eu;
  return x >= 16u && x <= 111u && x - 16u < part * 96u / 256u ? 0xBDu : 0x81u;
}
