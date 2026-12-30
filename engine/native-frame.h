// Host N2 prototype. All times are milliseconds on one audio timeline.
// A scene segment spans one linear camera move. The producer projects the
// camera through each layer's depth at both endpoints, in panel pixels.
#pragma once
#include "scanline.h"

#define NATIVE_COMMANDS 16u
typedef struct {
  ScanImage image;
  int32_t x, y;                      // top left, before camera motion
  uint32_t w, h, mirror, light, opacity;
} NativeSprite;
typedef struct {
  NativeSprite sprite;
  int32_t dx, dy;                     // total motion over the segment
  uint32_t on, off;                   // absolute visibility gate [on,off)
} NativeLayer;
typedef struct {
  const NativeLayer *layers;          // back to front
  uint32_t count, start, end, background;
} NativeSegment;

typedef struct {
  NativeSprite sprite;
  uint32_t first, limit;              // clipped panel row interval
} NativeCommand;
typedef struct {
  uint32_t ms, background, count;
  NativeCommand commands[NATIVE_COMMANDS];
} NativeFrame;

// Pass a zero-initialized or previously prepared frame. Reset on explicit
// seek/loop. Failed preparation preserves the last good picture. Input and
// output must be disjoint. Only texel/palette storage is borrowed: trusted,
// aligned, immutable #29 arrays kept alive through the last replay.
// Never prepare into a frame still being replayed.
int native_frame_prepare(NativeFrame *frame, const NativeSegment *segment, uint32_t audio_ms);
int native_frame_row(const NativeFrame *frame, uint32_t y, ScanLine *line);
