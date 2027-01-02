// What the scenes draw with, and the ways from one scene to the next. Included once, by the scenes of a demo.
#pragma once
#include "scenes.h"
#include "movie.h"
#define UNUSED __attribute__((unused))
#if COLOR_ART
#include "color888.h"
#define PIX_GRAY(v) rgb888_gray(v)
#define PIX_SCALE(p,k) rgb888_scale(p,k)
#define PIX_ADD(p,v) rgb888_add(p,v)
#define PIX_MIX_GRAY(p,v,a,d) rgb888_toward_gray(p,v,a,d)
#define PIX_MIX(p,v,a,d) rgb888_mix(p,v,a,d)
#define PIX_AVG4(a,b,c,d) rgb888_avg4(a,b,c,d)
#else
#define PIX_GRAY(v) (v)
#define PIX_SCALE(p,k) ((p)*(k)>>8)
#define PIX_ADD(p,v) clip((p)+(v))
#define PIX_MIX_GRAY(p,v,a,d) ((p)+((int32_t)(v)-(int32_t)(p))*(a)/(d))
#define PIX_MIX(p,v,a,d) PIX_MIX_GRAY(p,v,a,d)
#define PIX_AVG4(a,b,c,d) (((a)+(b)+(c)+(d))>>2)
#endif
// In the studio, the page can draw along with the original art: everything that is a picture or a plain box is told to it (studio/full.js).
// What only changes light, such as mist or rays, it takes from the small picture. On the chip none of this exists.
#ifdef LIVE
extern uint32_t hi_on;
void hi_image(const void *art, uint32_t part, uint32_t frame, int32_t sx, int32_t sy, int32_t sw, int32_t sh, int32_t dx, int32_t dy, int32_t dw, int32_t dh, int32_t light, int32_t see, uint32_t flags);   // d.. in 1/256 dots. flags: 1 mirrored, 2 in CutieDot's colours
void hi_clip(int32_t x0, int32_t y0, int32_t x1, int32_t y1);
void hi_box(int32_t x0, int32_t y0, int32_t x1, int32_t y1, int32_t top, int32_t bottom);
void hi_group(int32_t light);                             // from here on everything has this light, until -1: much faster than one by one
void hi_lamp(int32_t cx, int32_t cy, int32_t r, int32_t dark); void hi_dim(int32_t level);
void hi_zoom(int32_t size); void hi_done(void); void hi_keep(uint32_t which); void hi_mix(void);
#define HI(...) do { if (hi_on) { __VA_ARGS__; } } while (0)
#else
#define HI(...) do {} while (0)
#endif
// ---- Little helpers --------------------------------------------------------------------------
static inline int32_t sn(uint32_t a) { return (int32_t)sine_words[a & 1023u]; }   // 1024 = once around, +-16384
static inline int32_t cs(uint32_t a) { return sn(a + 256u); }
static inline uint32_t byte_at(const uint32_t *words, uint32_t i) { return words[i >> 2] >> ((i & 3u) * 8u) & 255u; }
static inline int32_t clip(int32_t v) { return v < 0 ? 0 : v > 255 ? 255 : v; }
static inline int32_t most(int32_t a, int32_t b) { return a > b ? a : b; }
static inline int32_t least(int32_t a, int32_t b) { return a < b ? a : b; }
static inline int32_t size_of(int32_t a) { return a < 0 ? -a : a; }
UNUSED static uint32_t hash(uint32_t x, uint32_t y) { uint32_t h = x * 374761393u + y * 668265263u; h = (h ^ h >> 13) * 1274126177u; return h ^ h >> 16; }
UNUSED static int32_t fades(uint32_t age, int32_t length) { return (int32_t)age < length ? 255 * (length - (int32_t)age) / length : 0; }   // 255 at first, 0 after length
static inline int32_t smooth(int32_t x) { return x <= 0 ? 0 : x >= 256 ? 256 : x * x * (768 - 2 * x) >> 16; }   // 0 to 256, slow at both ends

UNUSED static void fill(DemoPixel *px, uint32_t v) { HI(hi_box(0, 0, W, H, (int32_t)v, (int32_t)v)); for (uint32_t i = 0; i < W * H; ++i) { px[i] = (DemoPixel)PIX_GRAY(v); if (!(i & 255u)) demo_poll(); }  HI(hi_done()); }
UNUSED static void sky(DemoPixel *px, int32_t top, int32_t bottom, int32_t rows) {
  for (int32_t y = 0; y < H; ++y) {
    const DemoPixel v = (DemoPixel)PIX_GRAY(top + (bottom - top) * least(y, rows) / rows);
    if (y & 1) demo_poll();
    for (int32_t x = 0; x < W; ++x) *px++ = v;
  }
}
UNUSED static void add(DemoPixel *px, int32_t x, int32_t y, int32_t v) { if (x >= 0 && x < W && y >= 0 && y < H) px[y * W + x] = (DemoPixel)PIX_ADD(px[y * W + x],v); }
UNUSED static void box(DemoPixel *px, int32_t x0, int32_t y0, int32_t x1, int32_t y1, uint32_t v) {
#if SCENE_STRIPS
  if (demo_recording()) { demo_box(x0,y0,x1,y1,PIX_GRAY(v)); return; }
#endif
  HI(if (x1 - x0 > 60) hi_box(x0, y0, x1, y1, (int32_t)v, (int32_t)v));   // small ones are letters and eyes
  for (int32_t y = most(y0, 0); y < least(y1, H); ++y) for (int32_t x = most(x0, 0); x < least(x1, W); ++x) px[y * W + x] = (DemoPixel)PIX_GRAY(v);
  HI(if (x1 - x0 > 60) hi_done());
}
UNUSED static void glow(DemoPixel *px, int32_t cx, int32_t cy, int32_t r, int32_t power) {
  const int32_t rr = r * r, k = 65536 / rr;
  for (int32_t y = most(cy - r, 0); y <= least(cy + r, H - 1); ++y, demo_poll()) for (int32_t x = most(cx - r, 0); x <= least(cx + r, W - 1); ++x) {
    const int32_t left = rr - (x - cx) * (x - cx) - (y - cy) * (y - cy);
    if (left <= 0) continue;
    const int32_t q = left * k >> 8;                    // 0 to 256
    px[y * W + x] = (DemoPixel)PIX_ADD(px[y * W + x],(q * q >> 8) * power / 256);
  }
}
// A disc with a soft edge.
UNUSED static void disc(DemoPixel *px, int32_t cx, int32_t cy, int32_t r, int32_t v) {
  for (int32_t y = most(cy - r, 0); y <= least(cy + r, H - 1); ++y) for (int32_t x = most(cx - r, 0); x <= least(cx + r, W - 1); ++x) {
    const int32_t in = r * r - (x - cx) * (x - cx) - (y - cy) * (y - cy);
    if (in <= 0) continue;
    const int32_t a = least(in * 128 / r, 256);
    DemoPixel *p = &px[y * W + x]; *p = (DemoPixel)PIX_MIX_GRAY(*p,v,a,256);
  }
}
// w x h bytes, cover in the high half and light in the low half. zoom 256 = as drawn; x and y are its middle.
UNUSED static void sprite(DemoPixel *px, const uint32_t *words, uint32_t first, int32_t w, int32_t h, int32_t x, int32_t y, int32_t zoom, int32_t light) {
  const int32_t dw = w * zoom >> 8, dh = h * zoom >> 8, step = 65536 / zoom;
  x -= dw / 2; y -= dh / 2;
  for (int32_t j = most(0, -y); j < dh && y + j < H; ++j) {
    const uint32_t line = first + (uint32_t)(least(j * step >> 8, h - 1) * w);
    demo_poll();
    DemoPixel *out = &px[(y + j) * W];
    for (int32_t i = most(0, -x); i < dw && x + i < W; ++i) {
      const uint32_t c = byte_at(words, line + (uint32_t)least(i * step >> 8, w - 1));
      if (c < 16u) continue;
      const int32_t v = clip((int32_t)(c & 15u) * 17 * light >> 8), was = out[x + i];
      out[x + i] = (DemoPixel)PIX_MIX_GRAY(was,v,(int32_t)(c >> 4),15);
    }
  }
}
UNUSED static uint32_t text_width(const char *text) { uint32_t n = 0; for (; *text; ++text) n += title_font[*text - 32][1] >> 24; return n; }
UNUSED static void text(DemoPixel *px, const char *t, int32_t x, int32_t y, int32_t zoom, int32_t v) {   // with a dark edge
  for (int32_t pass = 0; pass < 2; ++pass) {
    int32_t at = x;
    for (const char *c = t; *c; ++c) {
      const uint32_t *glyph = title_font[*c - 32];
      for (int32_t i = 0; i < (int32_t)(glyph[1] >> 24); ++i, at += zoom)
        for (int32_t r = 0; r < 8; ++r) if (glyph[i >> 2] >> ((i & 3) * 8 + r) & 1u) {
          if (pass) box(px, at, y + r * zoom, at + zoom, y + (r + 1) * zoom, (uint32_t)v);
          else box(px, at - 1, y + r * zoom - 1, at + zoom + 1, y + (r + 1) * zoom + 1, 0);
        }
    }
    demo_poll();
  }
}
UNUSED static void stars(DemoPixel *px, uint32_t ms, int32_t move, int32_t rows, int32_t light) {
  for (uint32_t i = 0; i < 44u; ++i) {
    const uint32_t h = hash(i, 77u);
    const int32_t y = (int32_t)(h >> 8 & 63u);
    if (y >= rows) continue;
    const int32_t twinkle = 160 + (sn((ms >> 1) + h) >> 7);
    add(px, (int32_t)((h & 127u) - (uint32_t)move) & 127, y, twinkle * light >> 8);
  }
}
UNUSED static void moon(DemoPixel *px, int32_t x, int32_t y, int32_t r) {
  glow(px, x, y, r * 3, 90);
  disc(px, x, y, r, 235);
  disc(px, x - r / 3, y - r / 4, r / 4 + 1, 190); disc(px, x + r / 3, y + r / 3, r / 3, 200); disc(px, x + r / 4, y - r / 2, r / 6 + 1, 200);
}
UNUSED static void dim(DemoPixel *px, int32_t level) { HI(hi_dim(level)); if (level < 256) for (uint32_t i = 0; i < W * H; ++i) { px[i] = (DemoPixel)PIX_SCALE(px[i],level); if (!(i & 127u)) demo_poll(); }  HI(hi_done()); }
UNUSED static void flash(DemoPixel *px, int32_t v) { if (v > 0) for (uint32_t i = 0; i < W * H; ++i) { px[i] = (DemoPixel)PIX_MIX_GRAY(px[i],255,v,256); if (!(i & 127u)) demo_poll(); } }

// ---- From one scene to the next --------------------------------------------------------------
// Both go on moving meanwhile: the old one is drawn first and waits in instruction RAM, one RGB888 pixel or four luma pixels per word.
static uint32_t old[PICTURE_WORDS] SPARE;
#if MOVIE                                                 // while nothing changes into something else, the far pictures of a movie may use it
#define LEND_OLD(yes) ((yes) ? movie_far_room(old, PICTURE_WORDS) : movie_far_room(0, 0))
#else
#define LEND_OLD(yes) ((void)0)
#endif
#ifndef OLD_HALF                                          // on the chip: one step of 31 may be lost for half a second. The PC stays exact, unless movie_as_chip
#if MOVIE && COLOR_ART && (defined(__XTENSA__) || defined(MOVIE_TRACK))
#define OLD_HALF 1
#else
#define OLD_HALF 0
#endif
#endif
#if OLD_HALF
static uint32_t old_half;                                 // it waits in half of the room, as RGB565: the other half is for squares
#endif
#if MOVIE_DOUBLE
extern int strip_big, strip_top, strip_step;
#endif
static inline DemoPixel was_at(uint32_t i) {
#if OLD_HALF
  if (old_half) return rgb565_to888(old[i >> 1] >> (i & 1u) * 16u & 0xFFFFu);
#endif
#if COLOR_ART
  return old[i];
#else
  return byte_at(old, i);
#endif
}
static inline DemoPixel was(int32_t x, int32_t y) { return was_at((uint32_t)(y * W + x)); }
enum {NONE, FALL, TILES, IRIS, PAW, RISE, DISSOLVE, MIRRORS, STAR, WIPE, BLEND};
typedef struct { uint8_t kind, rows; } Change;          // eight rows are a beat
UNUSED static void change(DemoPixel *px, uint32_t kind, int32_t p, int32_t edge) {   // p: 0 = the old scene, 256 = the new one; WIPE is new left of the edge
  const int32_t e = smooth(p), d = e * H >> 8;
  if (kind == FALL) {
    for (int32_t y = H - 1; y >= 0; --y) {
      for (int32_t x = 0; x < W; ++x) px[y * W + x] = (DemoPixel)(y < H - d ? was(x, y + d) : px[(y - H + d) * W + x]);
      demo_poll();
    }
    return;
  }
  if (kind == RISE) {
    for (int32_t y = 0; y < H; ++y) {
      const int32_t mist = most(0, 16 - size_of(y - d)) * (128 - size_of(e - 128)) / 9;   // 0 to 227
      for (int32_t x = 0; x < W; ++x) {
        const int32_t v = y >= d ? was(x, y - d) : px[(y + H - d) * W + x];
        px[y * W + x] = (DemoPixel)(
#if COLOR_ART
          PIX_MIX_GRAY(v,235,mist,256)
#else
          v + ((235 - v) * mist >> 8)
#endif
        );
      }
      demo_poll();
    }
    return;
  }
  const int32_t round = p * p * 78 >> 16, star = p * p * 74 >> 16, zoom = 20 + (p * p >> 5);
  int32_t nx[5], ny[5];
  for (uint32_t k = 0; k < 5u; ++k) { nx[k] = sn(k * 1024u / 5u + (uint32_t)p); ny[k] = cs(k * 1024u / 5u + (uint32_t)p); }
#if MOVIE_DOUBLE
  const int32_t first = strip_big ? strip_top / 2 : 0, end = strip_big ? first + 12 * strip_step : H;
#else
  const int32_t first = 0, end = H;
#endif
  for (int32_t y = first; y < end; ++y) for (int32_t x = 0; x < W; ++x) {
    if ((x & 31) == 0) demo_poll();
    const int32_t dx = x - 64, dy = y - 24;
    int32_t m = 256, shine = 0;                         // how much of the new scene, and light on the edge
    switch (kind) {
      case TILES: { const int32_t in = p * 5 / 8 - (x >> 4) * 9 - (y >> 4) * 9; m = clip((in - size_of((x & 15) - 8) * 2 - size_of((y & 15) - 8) * 2) * 64); break; }
      case IRIS: { const int32_t in = round * round - dx * dx - dy * dy; m = clip(in * 128 / (round + 1)); shine = 220 - size_of(in) * 50 / (round + 1); break; }
      case PAW: {
        const int32_t u = 32 + dx * 64 / zoom, v = 40 + dy * 64 / zoom;
        const int32_t in = u > 3 && u < 60 && v > 3 && v < 60 ? (int32_t)byte_at(paw_tile, (uint32_t)(v * 64 + u)) : 255;
        m = clip((190 - in) * 3); shine = in > 45 && in < 190 ? 160 : 0; break;
      }
      case DISSOLVE: m = clip((p * 5 / 4 - (int32_t)(hash((uint32_t)x, (uint32_t)y) & 255u)) * 5); break;
      case MIRRORS: { const int32_t in = p * 3 / 2 - (int32_t)(hash((uint32_t)x >> 3, (uint32_t)y >> 3) & 255u); m = in < 0 ? 0 : 255; shine = in < 0 ? 0 : 180 - in * 2; break; }
      case STAR: {
        int32_t third = 1 << 20, least_one = 1 << 20;   // inside a star = behind at least four of its five lines
        for (uint32_t k = 0; k < 5u; ++k) {
          const int32_t in = star * 16 + ((dx * nx[k] + dy * ny[k]) >> 10);
          if (in < least_one) { third = least_one; least_one = in; } else if (in < third) third = in;
        }
        m = clip(third * 16); shine = 220 - size_of(third) * 5; break;
      }
      case WIPE: m = clip((edge - x) * 40); break;
      default: m = p;
    }
#if MOVIE_DOUBLE
    if (strip_big) {
      const uint32_t row = strip_step == 2 ? (uint32_t)(y - first) : (uint32_t)(y - first) * 2u;
      for (uint32_t k = 0; k < (strip_step == 2 ? 2u : 4u); ++k) {
        const uint32_t i = (row + (k >> 1)) * 2u * W + (uint32_t)x * 2u + (k & 1u); DemoPixel *const o = px + i;
        if (m < 255) { const int32_t a = was_at(i); *o = (DemoPixel)(PIX_MIX(a, *o, m, 256)); }
        if (shine > 0) *o = (DemoPixel)PIX_ADD(*o, shine);
      }
      continue;
    }
#endif
    DemoPixel *o = &px[y * W + x];
    if (m < 255) { const int32_t a = was(x, y); *o = (DemoPixel)(
#if COLOR_ART
      PIX_MIX(a,*o,m,256)
#else
      a + ((*o - a) * m >> 8)
#endif
    ); }
    if (shine > 0) *o = (DemoPixel)PIX_ADD(*o,shine);
  }
}
