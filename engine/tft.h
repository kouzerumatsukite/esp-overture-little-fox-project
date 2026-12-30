// The demo on a colour TFT instead of the SSD1306: an ILI9341 or an ST7735 on the ESP8266's HSPI, chosen when it is built
// (TFT=ili9341 ./build.sh). The picture is the same one the OLED gets, 128 x 48 shades and 16 rows of words above them,
// in colour and bigger. See tft.c for the wiring.
#pragma once
#include <stdint.h>
#include "scenes.h"
#ifndef TFT_COLOR
#define TFT_COLOR 0
#endif
#if TFT_COLOR != 0 && TFT_COLOR != 1
#error "TFT_COLOR must be 0 or 1"
#endif

#define TFT_ILI9341 1
#define TFT_ST7735 2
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

#if TFT_COLOR
// True-color picture submission, same aligned W*H byte buffer as luma.
// This is a display sink, not a decoder for a color movie package.
void tft_show_rgb332(const uint8_t *px, uint32_t rows[16][4]);
#endif

#ifndef __XTENSA__
void tft_wire(const uint8_t *bytes, uint32_t count, uint32_t data);   // PC tests: what went to the panel. data = 0 for a command
#endif
