// The pictures of the demo: plain C with whole numbers only, so the same file runs on the chip and on the PC.
#pragma once
#include <stdint.h>
#include "player.h"
#ifdef __XTENSA__
#define SPARE __attribute__((section(".spare")))        // the ESP8266's instruction RAM: whole words only
#else
#define SPARE
#endif
#if COLOR_ART
typedef uint32_t DemoPixel; // RGB888 in aligned words
#else
typedef uint8_t DemoPixel;
#endif
#define PICTURE_WORDS (W * H * sizeof(DemoPixel) / sizeof(uint32_t))
#define W 128
#define H 48                      // the blue part of a two-colour panel; the 16 yellow rows above it are the scroller
enum {HIT_KICK, HIT_SNARE, HIT_BASS, HIT_LEAD, HITS};
typedef struct {
  uint32_t ms;                    // since the song began
  uint32_t row256;                // where the song is, in rows * 256
  uint16_t since[HITS];           // ms since the last kick, snare, ... (at most 9999)
  uint8_t loud[HITS];             // how loud they are now, 0 to 255
  int16_t lead;                   // pitch of the tune
  uint16_t voice_since[16];       // the same for every voice
  uint8_t voice_loud[16];
} Sync;                             // one for every 10 ms of sound
#ifndef ST_BATCH_STRIPS
#define ST_BATCH_STRIPS 1
#endif
#ifndef ST_FAST_SPANS
#define ST_FAST_SPANS 1
#endif
#define ST_STRIPS (COLOR_ART && TFT == 2 && !MOVIE)
#define SCENE_STRIPS (DOUBLE_ART || ST_STRIPS)
#define CAMERA_STRIPS (ILI_FULLSCREEN || ST_STRIPS)
#if SCENE_STRIPS
#if ST_STRIPS
extern unsigned st_full;
#ifndef ST_VIEW_X
#define ST_VIEW_X 34
#endif
#if ST_VIEW_X < 0 || ST_VIEW_X > 68
#error "ST_VIEW_X must be 0..68"
#endif
#define STRIP_WIDTH (st_full ? 160 : 128)
#define STRIP_HEIGHT (st_full ? 128 : 48)
#define STRIP_ROWS 8
#define STRIP_WORDS (160*STRIP_ROWS*2)
#define ST_COMPACT_WORDS (W*STRIP_ROWS*2)
// Compact compositor uses two 128x8 RGB888 strips even in transitions.
// The remaining 512 words hold one wire-order 128x8 RGB565 strip.
#define ST_BATCH_WORDS (W*STRIP_ROWS/2)
#define OVERLAY_CENTER (st_full ? 35 : 1)
#else
#define STRIP_WIDTH 320
#define STRIP_STORAGE_ROWS 8
#define STRIP_WORDS (STRIP_WIDTH*STRIP_STORAGE_ROWS)
#define OVERLAY_CENTER 61
#ifndef ILI_FULLSCREEN
#define ILI_FULLSCREEN 0
#endif
#if ILI_FULLSCREEN
// Uniform 5:1 camera projection: the 4:3 viewport sees 64x48 authored dots.
// Leave source texture sampling in the native compositor, not the panel sink.
#ifndef ILI_VIEW_X
#define ILI_VIEW_X 32
#endif
#if ILI_VIEW_X < 0 || ILI_VIEW_X > 64
#error "ILI_VIEW_X must be 0..64"
#endif
#define STRIP_HEIGHT 240
#define STRIP_ROWS 4
#else
#define STRIP_HEIGHT 120
#define STRIP_ROWS 8
#endif
#endif
extern int strip_field; // -1 progressive, otherwise physical row parity
static inline int strip_span(void) { return STRIP_ROWS << (strip_field>=0); }
static inline int strip_first(int y) { return y+(strip_field==1); }
// The 120-row ILI viewport ends in a half strip when interlaced.
static inline int strip_count(int first) {
  int remaining=(STRIP_HEIGHT-first)>>(strip_field>=0);
  return remaining<STRIP_ROWS ? remaining : STRIP_ROWS;
}
int demo_plan(DemoPixel *px, const Sync *s, uint8_t *scratch);
void demo_strip(DemoPixel *px, int y);
int demo_recording(void);
void demo_box(int l,int t,int r,int b,uint32_t color);
void demo_background(uint32_t color);
void demo_fallback(void);
#endif
void demo_picture(DemoPixel *px, const Sync *s);        // W * H pixels (luma or RGB888)
void demo_scroller(uint32_t rows[16][4], const Sync *s);
void demo_poll(void);             // called every now and then while drawing; sound and display need a hand
typedef struct { int32_t x, y, start, speed, size, turn, visible, mirror, value[4]; } Heard;   // what a trigger was fired with: dots, frames, percent, degrees, and its own arguments
void demo_hook(DemoPixel *px, uint32_t hook, uint32_t age, const Heard *a);   // a trigger of a scene that the code hears, `age` ms after it was fired. Hooks: studio/layers.js
extern const uint32_t sine_words[], paw_tile[];
