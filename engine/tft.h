#include "renderer-choice.h"
// The demo on a colour TFT instead of the SSD1306: an ILI9341 or an ST7735 on the ESP8266's HSPI, chosen when it is built
// (TFT=ili9341 ./build.sh). The picture is the same one the OLED gets, 128 x 48 shades and 16 rows of words above them,
// in colour and bigger. See tft.c for the wiring.
#pragma once
#include <stdint.h>
#include "scenes.h"
#include "movie.h"
#ifndef TFT_COLOR
#define TFT_COLOR 0
#endif
#if TFT_COLOR != 0 && TFT_COLOR != 1
#error "TFT_COLOR must be 0 or 1"
#endif

#define TFT_ILI9341 1
#define TFT_ST7735 2
#ifndef TFT_MONITOR
#define TFT_MONITOR COLOR_ART
#endif
#if TFT_MONITOR
void tft_monitor(uint32_t fps, uint32_t draw, uint32_t display);
#endif
#if TLFS_FIELD_RENDERER
#if SCENE_STRIPS
// Submit strips in order. The caller can reuse its pixels immediately.
// Poll while composing the next strip. The final strip drains the bus.
uint8_t *tft_masks(void);
extern unsigned tft_updates;
void tft_scan_begin(unsigned mode,int refresh);
#endif
#if ST_STRIPS
void tft_st_classic(const uint32_t *px,uint32_t rows[16][4]);
void tft_st_begin(unsigned mode,int refresh,uint32_t rows[16][4]);
// Compact native mode may borrow the final ST_BATCH_WORDS of STRIP_WORDS.
// The two RGB888 compositor strips remain immediately reusable.
void tft_st_strip(uint32_t *px,uint32_t rows[16][4],unsigned first,int canvas);
#endif
#if DOUBLE_ART
void tft_strip(const uint32_t *px, uint32_t rows[16][4], unsigned y);
void tft_save_phase(const uint32_t *px, unsigned phase);
void tft_show_double(const uint32_t *px, uint32_t rows[16][4], unsigned phase);
#endif
#else
#if DOUBLE_ART
uint8_t *tft_masks(void);
void tft_strip(uint32_t *px, uint32_t rows[16][4], unsigned y);
#if ILI_STAGE
void tft_stage_strip(uint32_t *px, unsigned first, unsigned step);
void tft_stage_caption(uint32_t rows[16][4]);
#endif
void tft_save_phase(const uint32_t *px, unsigned phase);
void tft_show_double(const uint32_t *px, uint32_t rows[16][4], unsigned phase);
#endif
#endif
#ifndef TFT_NATIVE
#define TFT_NATIVE 0
#endif
#if TFT_NATIVE != 0 && TFT_NATIVE != 1
#error "TFT_NATIVE must be 0 or 1"
#endif
#if TFT_NATIVE && TFT != TFT_ILI9341
#error "Native strip sink currently supports the ILI9341 only"
#endif
#if TFT_NATIVE
#define TFT_NATIVE_W 320u
#define TFT_NATIVE_H 240u
#define TFT_NATIVE_ROWS 8u
// Begin one full-panel window; submit consecutive strips of 1..8 rows.
// Each aligned uint32_t contains two RGB565 pixels (left in low 16 bits).
// The strip is copied into existing transfer storage before returning, so the
// caller can compose the next strip while SPI sends this one. 1 = accepted.
// End succeeds only after all 240 rows have been submitted and flushed.
// Do not interleave legacy tft_show() with an incomplete native frame.
uint32_t tft_native_begin(void);
uint32_t tft_native_strip(const uint32_t *pairs, uint32_t y, uint32_t rows);
uint32_t tft_native_end(void);

#include "field.h"
// Configure while idle, then complete a progressive native refresh. Repeat
// that refresh after cancellation, legacy output or a change of policy.
// For seeks call cancel even between fields. No automatic deadline skipping.
// Pass the current audio tick on each begin. Freeze the scene at the returned
// tick, retaining the first snapshot through both coherent fields. Submit
// exactly parity, parity+2, ... using the same aligned pair layout as strips.
// End drains the bus. Fields and pairs have separate counters from tft_shown.
uint32_t tft_field_config(uint32_t policy, uint32_t first_parity);
uint32_t tft_field_begin(uint32_t parity, uint32_t audio_tick, uint32_t *snapshot_tick);
uint32_t tft_field_row(const uint32_t *pairs, uint32_t y);
uint32_t tft_field_end(void);
void tft_native_cancel(void);
extern uint32_t tft_fields, tft_pairs;
#endif
#if TFT == TFT_ST7735
#define TFT_NAME "ST7735"
#else
#define TFT_NAME "ILI9341"
#endif
#ifndef TFT_DC
#define TFT_DC 5                                        // GPIO5, D1. 4, 5 or 12
#endif
#ifndef TFT_RST
#define TFT_RST 4                                       // GPIO4, D2. -1: not wired, RST on 3V3
#endif
#define TFT_TEXT_(x) #x
#define TFT_TEXT(x) TFT_TEXT_(x)
#if TFT_RST < 0
#define TFT_PINS "DC GPIO" TFT_TEXT(TFT_DC) ", RST on 3V3"
#else
#define TFT_PINS "DC GPIO" TFT_TEXT(TFT_DC) ", RST GPIO" TFT_TEXT(TFT_RST)
#endif
#define TFT_LOOKS 3                                     // the colours of the shades: warm light, yellow and blue like the OLED, white

extern uint32_t tft_shown, tft_look;                    // pictures so far, and which colours
extern const char *const tft_look_names[TFT_LOOKS];
void tft_start(void);                                   // sets the panel up and makes it dark; takes about half a second
void tft_poll(void);                                    // never waits: sends the next 32 dots if the SPI is free
uint32_t tft_busy(void);                                // 1 while a picture is on its way
void tft_show(const uint8_t *px, uint32_t rows[16][4]); // keeps a copy and sends it. Waits, calling demo_poll(), until the last one is out
void tft_set_look(uint32_t look);
#if MOVIE_DOUBLE
void tft_big_begin(uint32_t rows[16][4], uint32_t field); // then the strips of a picture of 256 x 96 from demo_double(): 0 to 3, or two for a field
void tft_big_strip(const uint32_t *px, uint32_t strip);
#endif
#if MOVIE_COPY
void tft_loading(const char *title, const char *name, uint32_t part);   // before the show: a title, a bar (part of 256) and a name. title 0: dark
#endif

#if TFT_COLOR
// RGB888 uses W*H aligned 0x00RRGGBB words. Legacy RGB332 uses W*H bytes.
// This is a display sink, not a decoder for a color movie package.
#if COLOR_ART
extern uint32_t tft_dither; // latch once at the start of each picture
void tft_show_rgb888(const uint32_t *px, uint32_t rows[16][4]);
#endif
void tft_show_rgb332(const uint8_t *px, uint32_t rows[16][4]);
#endif

#ifndef __XTENSA__
void tft_wire(const uint8_t *bytes, uint32_t count, uint32_t data);   // PC tests: what went to the panel. data = 0 for a command
#endif
