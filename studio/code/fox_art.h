// Draws a scene of the Fox studio with the pictures that were exported with it. Whole numbers only, pictures stay in flash.
// It fills a piece of the screen at a time, so a big TFT needs only a few rows of memory:
//
//   static uint16_t rows[320 * 16];                       // TFT, RGB565. For an OLED: uint8_t, a shade from 0 to 255
//   for (int y = 0; y < 240; y += 16) {
//     fox_paint(&play, &walk_art, millis_of_this_picture, rows, y, 16);
//     send(rows, y, 16);
//   }
//
// Nearest by default. Optional BILINEAR=1 or AA=2 samples transformed packed artwork without enlarging the framebuffer.
// For an OLED, fox_shade() makes 1 to 4 bits of a shade, dithered as in the preview.
// MIT licence, as the rest of this repository.
#ifndef FOX_ART_H
#define FOX_ART_H
#include "fox_scene.h"
#if COLOR_ART
#include "color888.h"
#endif
#ifndef FOX_FLASH
#if defined(ESP8266) && defined(ARDUINO)
#include <pgmspace.h>
#define FOX_FLASH PROGMEM
#else
#define FOX_FLASH                                          // on an ESP8266 without Arduino: __attribute__((section(".irom0.text"))), or what your linker calls it
#endif
#endif
#ifdef __cplusplus
extern "C" {
#endif
typedef struct { uint32_t at; fox_u16 w, h; fox_i16 ox, oy; } FoxPic;            // where its bytes start, its size, and its joint
typedef struct { const uint32_t *cells; const fox_u16 *kinds; fox_u16 w, h; fox_u8 layers, wide, up, down, side; } FoxTiles;
typedef struct { fox_i16 pic; int32_t wide; } FoxBig;                             // a single picture, and after how much way it repeats, 1/256 dot
typedef struct { fox_i16 pic; fox_u16 from, letters; int32_t high, top; } FoxWords;
typedef struct {
  const uint32_t *pixels; const FoxPic *pic; const uint32_t *placed; const fox_u16 *steps, *rig_from; const FoxTiles *tiles; const FoxBig *big;
  const FoxWords *words; const fox_u16 *ends; const fox_u16 *palette; fox_u8 back, fine, halves;   // halves: two dots a byte
} FoxArt;

// Optional: pictures whose dots lie somewhere else, for example in the part of the flash that an ESP8266 cannot look at directly. Their `at`
// has the highest bit, and uint32_t FOX_FAR(uint32_t word) gives the words of that other place. Define it before this file is included.
#define FOX_FAR_AT 0x80000000u
#ifndef FOX_SEEN
#define FOX_SEEN(art, pic) ((void)0)                       // called for every word of dots that is read: a program on the PC can count them
#endif
#ifdef FOX_FAR
#define FOX_IS_FAR(p) ((p)->at >> 31)
#define FOX_AT(p) ((p)->at & ~FOX_FAR_AT)
#define FOX_DOTS(px, far, word) ((far) ? FOX_FAR(word) : (px)[word])
#else
#define FOX_IS_FAR(p) 0u
#define FOX_AT(p) ((p)->at)
#define FOX_DOTS(px, far, word) ((void)(far), (px)[word])
#endif
// All of it is read as whole words: the flash of an ESP8266 allows nothing else
static inline uint32_t fox_byte_(const uint32_t *w, uint32_t i) { return w[i >> 2] >> ((i & 3) * 8) & 255u; }
static inline uint8_t fox_shade(uint8_t light, int x, int y, uint8_t bits) {        // 0 to 2^bits - 1
  static const uint8_t order[4][4] = {{248, 120, 216, 88}, {56, 184, 24, 152}, {200, 72, 232, 104}, {8, 136, 40, 168}};
  const uint32_t n = (1u << bits) - 1u, v = ((uint32_t)light * light * n / 254u + order[y & 3][x & 3]) >> 8; return (uint8_t)(v > n ? n : v);
}
typedef struct { const FoxArt *a; void *to; int32_t w, top, rows; } FoxPen_;
typedef struct { int32_t stop, row, high, top; } FoxCut_;                           // for words that appear letter by letter
static inline int32_t fox_sin_(int32_t r) {                                          // 1/16 degree -> 1/32768
  static const fox_u16 q[92] = {0,572,1144,1715,2286,2856,3425,3993,4560,5126,5690,6252,6813,7371,7927,8481,9032,9580,10126,10668,11207,11743,12275,12803,13328,13848,14365,14876,15384,15886,16384,16877,17364,17847,18324,18795,19261,19720,20174,20622,21063,21498,21926,22348,22763,23170,23571,23965,24351,24730,25102,25466,25822,26170,26510,26842,27166,27482,27789,28088,28378,28660,28932,29197,29452,29698,29935,30163,30382,30592,30792,30983,31164,31336,31499,31651,31795,31928,32052,32166,32270,32365,32449,32524,32588,32643,32688,32723,32748,32763,32768,32763};
  // Keep the exported header standalone. Normalize with unsigned
  // magnitude, not a direct cast of negative angles to uint32_t.
  const uint32_t u=(uint32_t)r, m=(r<0?0u-u:u)%5760u;
  r=(int32_t)(r<0&&m?5760u-m:m);
  const int neg = r >= 2880; if (neg) r -= 2880; if (r > 1440) r = 2880 - r;
  const int32_t i = r >> 4, v = q[i] + (((int32_t)q[i + 1] - q[i]) * (r & 15)) / 16; return neg ? -v : v;
}
// Standalone packed artwork (both grayscale and RGB565). A zero index is
// transparent, so blend premultiplied channels, never interpolate palette
// indices or read transparent pixels as black. Kept out of default builds.
#ifndef BILINEAR
#define BILINEAR 0
#endif
#ifndef AA
#define AA 0
#endif
#if SERIAL_CONTROL
#include "filter.h"
#define FOX_LINEAR (filter_mode & FILTER_LINEAR)
#define FOX_AA (filter_mode & FILTER_AA)
#else
#define FOX_LINEAR BILINEAR
#define FOX_AA AA
#endif
#if BILINEAR || AA || SERIAL_CONTROL
typedef struct { uint32_t a, r, g, b; } FoxFilter_;
static inline void fox_tap_(const FoxPen_ *pen, const FoxPic *p, const FoxCut_ *cut, uint8_t white, FoxFilter_ *s, int32_t u, int32_t v, uint32_t w) {
  if (!w || u < 0 || v < 0 || u >= (int32_t)p->w || v >= (int32_t)p->h) return;
  if (cut) { const int32_t row = (v * 256 - cut->top) / cut->high; if (row > cut->row || (row == cut->row && u >= cut->stop)) return; }
  const uint32_t i = FOX_AT(p) + (uint32_t)v * p->w + (uint32_t)u, far = FOX_IS_FAR(p); const FoxArt *a = pen->a; FOX_SEEN(a, p);
  uint32_t c = a->halves ? FOX_DOTS(a->pixels, far, i >> 3) >> ((i & 7u) * 4u) & 15u : FOX_DOTS(a->pixels, far, i >> 2) >> ((i & 3u) * 8u) & 255u;
  if (!c) return;
  s->a += w;
  if (a->halves) c = (c-1u)*18u + ((c-1u)>>2);
#if COLOR_ART
  const uint32_t col = a->palette ? rgb565_to888(a->palette[c]) : rgb888_gray(c);
  s->r += rgb888_lit(rgb888_r(col),256,white)*w;
  s->g += rgb888_lit(rgb888_g(col),256,white)*w;
  s->b += rgb888_lit(rgb888_b(col),256,white)*w;
#else
  if (!a->palette) { c += ((255u-c)*white+127u)/255u; s->r += c*w; }
  else {
    const uint32_t col = a->palette[c], r=col>>11, g=(col>>5)&63u, b=col&31u;
    s->r += (r+((31u-r)*white+127u)/255u)*w;
    s->g += (g+((63u-g)*white+127u)/255u)*w;
    s->b += (b+((31u-b)*white+127u)/255u)*w;
  }
#endif
}
static inline void fox_sample_(const FoxPen_ *g, const FoxPic *p, const FoxCut_ *cut, uint8_t white, FoxFilter_ *s, int32_t u, int32_t v) {
  if (!FOX_LINEAR) {
    fox_tap_(g,p,cut,white,s,u>>16,v>>16,256u);
    return;
  }
  if (u < -65536 || v < -65536 || (int64_t)u > (int64_t)p->w*65536+65536 || (int64_t)v > (int64_t)p->h*65536+65536) return;
  u-=32768; v-=32768; const int32_t x=u>>16,y=v>>16;
  const uint32_t f=((uint32_t)u>>12)&15u,k=((uint32_t)v>>12)&15u;
  fox_tap_(g,p,cut,white,s,x,y,(16u-f)*(16u-k)); fox_tap_(g,p,cut,white,s,x+1,y,f*(16u-k));
  fox_tap_(g,p,cut,white,s,x,y+1,(16u-f)*k); fox_tap_(g,p,cut,white,s,x+1,y+1,f*k);

}
static inline uint32_t fox_mix_channel_(uint32_t old,uint32_t sum,uint32_t cover,uint32_t alpha) {
  const int32_t delta=(int32_t)sum-(int32_t)(old*cover);
  return (uint32_t)((int32_t)old+delta*(int32_t)alpha/(256*256*(FOX_AA?4:1)));
}
#endif
// One picture through the matrix m: 1/65536 pixel of the screen for a pixel of the picture
static inline void fox_blit_(const FoxPen_ *g, const FoxPic *p, const int64_t *m, uint32_t alpha, const FoxCut_ *cut, uint8_t white) {
  FOX_POLL();
  const int64_t det = m[0] * m[3] - m[1] * m[2]; if (det > -65536 && det < 65536) return;
  int64_t x0 = INT64_MAX, x1 = INT64_MIN, y0 = INT64_MAX, y1 = INT64_MIN;
  for (int k = 0; k < 4; k++) {
    const int64_t u = (k & 1 ? p->w : 0) - p->ox, v = (k & 2 ? p->h : 0) - p->oy, x = m[0] * u + m[2] * v + m[4], y = m[1] * u + m[3] * v + m[5];
    if (x < x0) x0 = x;
    if (x > x1) x1 = x;
    if (y < y0) y0 = y;
    if (y > y1) y1 = y;
  }
  if (FOX_LINEAR) {
    const int64_t pad_x = ((m[0]<0?-m[0]:m[0])+(m[2]<0?-m[2]:m[2]))/2;
    const int64_t pad_y = ((m[1]<0?-m[1]:m[1])+(m[3]<0?-m[3]:m[3]))/2;
    x0-=pad_x; x1+=pad_x; y0-=pad_y; y1+=pad_y;
  }
  int64_t l = x0 >> 16, r = (x1 >> 16) + 1, t = y0 >> 16, b = (y1 >> 16) + 1;
  if (l < 0) l = 0;
  if (r > g->w) r = g->w;
  if (t < g->top) t = g->top;
  if (b > g->top + g->rows) b = g->top + g->rows;
  if (l >= r || t >= b) return;
  const int32_t du = (int32_t)(m[3] * 4294967296LL / det), dv = (int32_t)(-m[1] * 4294967296LL / det), eu = (int32_t)(-m[2] * 4294967296LL / det), ev = (int32_t)(m[0] * 4294967296LL / det);
  const int64_t dx = l * 65536 + 32768 - m[4], dy = t * 65536 + 32768 - m[5];
  int64_t U = ((du * dx + eu * dy) >> 16) + (int64_t)p->ox * 65536, V = ((dv * dx + ev * dy) >> 16) + (int64_t)p->oy * 65536;
  const uint32_t w = (uint32_t)p->w << 16, h = (uint32_t)p->h << 16; const uint32_t *px = g->a->pixels; const fox_u16 *pal = g->a->palette; const uint32_t halves = g->a->halves;
  const uint32_t base = FOX_AT(p), far = FOX_IS_FAR(p); uint32_t have = UINT32_MAX, four = 0;
  for (int64_t y = t; y < b; y++, U += eu, V += ev) {
    FOX_POLL();
    if (U < -2000000000LL || U > 2000000000LL || V < -2000000000LL || V > 2000000000LL) continue;
    int32_t u = (int32_t)U, v = (int32_t)V, n = (int32_t)(r - l); const uint32_t at = (uint32_t)((y - g->top) * g->w + l);
#if !BILINEAR && !AA && !SERIAL_CONTROL
    if (!dv && (uint32_t)v >= h) continue;
#endif
#if COLOR_ART
    uint32_t *rgb = (uint32_t *)g->to + at;
    for (; n; n--, u += du, v += dv, rgb++) {
#else
    uint8_t *o8 = (uint8_t *)g->to + at; uint16_t *o16 = (uint16_t *)g->to + at;
    for (; n; n--, u += du, v += dv, o8++, o16++) {
#endif
#if BILINEAR || AA || SERIAL_CONTROL
      // Keep exact, aligned texels sharp, even when AA and bilinear are on.
      if ((FOX_LINEAR || FOX_AA) && ((du != 65536 && du != -65536) || dv || eu || (ev != 65536 && ev != -65536) || ((u & 65535) != 32768) || ((v & 65535) != 32768))) {
        if ((int64_t)u < -1073741824LL || (int64_t)u > 1073741824LL || (int64_t)v < -1073741824LL || (int64_t)v > 1073741824LL) continue;
#if COLOR_ART
        if (!(n & 15)) FOX_POLL();
#endif
        FoxFilter_ sum={0,0,0,0};
        if (FOX_AA) {
          const int32_t dx1=du/4, dy1=dv/4, dx2=eu/4, dy2=ev/4;
          fox_sample_(g,p,cut,white,&sum,u-dx1-dx2,v-dy1-dy2);
          fox_sample_(g,p,cut,white,&sum,u+dx1-dx2,v+dy1-dy2);
          fox_sample_(g,p,cut,white,&sum,u-dx1+dx2,v-dy1+dy2);
          fox_sample_(g,p,cut,white,&sum,u+dx1+dx2,v+dy1+dy2);
        } else fox_sample_(g,p,cut,white,&sum,u,v);
        if (sum.a) {
          const uint32_t a=alpha>=255u?256u:alpha;
#if COLOR_ART
          const uint32_t old=*rgb;
          *rgb=rgb888_pack(fox_mix_channel_(rgb888_r(old),sum.r,sum.a,a),
                                   fox_mix_channel_(rgb888_g(old),sum.g,sum.a,a),
                                   fox_mix_channel_(rgb888_b(old),sum.b,sum.a,a));
#else
          if (!pal) *o8=(uint8_t)fox_mix_channel_(*o8,sum.r,sum.a,a);
          else { const uint32_t old=*o16; *o16=(uint16_t)(fox_mix_channel_(old>>11,sum.r,sum.a,a)<<11 | fox_mix_channel_((old>>5)&63u,sum.g,sum.a,a)<<5 | fox_mix_channel_(old&31u,sum.b,sum.a,a)); }
#endif
        }
        continue;
      }
#endif
      if ((uint32_t)u >= w || (uint32_t)v >= h) continue;
      const uint32_t i = base + (uint32_t)(v >> 16) * p->w + (uint32_t)(u >> 16);
      uint32_t c;
      if (halves) { if (i >> 3 != have) { have = i >> 3; four = FOX_DOTS(px, far, have); FOX_SEEN(g->a, p); } c = four >> ((i & 7) * 4) & 15u; if (!c) continue; c = (c - 1u) * 18u + ((c - 1u) >> 2); }
      else { if (i >> 2 != have) { have = i >> 2; four = FOX_DOTS(px, far, have); FOX_SEEN(g->a, p); } c = four >> ((i & 3) * 8) & 255u; if (!c) continue; }
      if (cut) { const int32_t row = ((v >> 8) - cut->top) / cut->high; if (row > cut->row || (row == cut->row && (u >> 16) >= cut->stop)) continue; }
      if (!pal && white) c += ((255u - c) * white + 127u) / 255u;
      const uint32_t color = pal ? (uint32_t)pal[c] : 0;
#if !COLOR_ART
      uint32_t lit = color;
      if (pal && white) { const uint32_t r = color >> 11, g = (color >> 5) & 63u, b = color & 31u; lit = (r + ((31u-r)*white+127u)/255u) << 11 | (g + ((63u-g)*white+127u)/255u) << 5 | (b + ((31u-b)*white+127u)/255u); }
#endif
#if COLOR_ART
      const uint32_t col=pal?rgb565_to888(color):rgb888_gray(c);
      const uint32_t source=pal && white ? rgb888_toward_gray(col,255,white,255) : col;
      *rgb=alpha>=255 ? source : rgb888_mix(*rgb,source,(int)alpha,256);
#else
      if (!pal) *o8 = (uint8_t)(alpha >= 255 ? (int32_t)c : *o8 + ((((int32_t)c - *o8) * (int32_t)alpha) >> 8));
      else if (alpha >= 255) *o16 = (uint16_t)lit;
      else {
        const uint32_t q = alpha >> 3, f = (lit | lit << 16) & 0x07E0F81Fu, k = ((uint32_t)*o16 | (uint32_t)*o16 << 16) & 0x07E0F81Fu, z = (k + (((f - k) * q) >> 5)) & 0x07E0F81Fu;
        *o16 = (uint16_t)(z | z >> 16);
      }
#endif
    }
  }
}
static inline void fox_sprite_(const FoxSprite *s, void *user) {
  const FoxPen_ *g = (const FoxPen_ *)user; const FoxArt *a = g->a; int64_t e[6], m[6];
  const int64_t c = (int64_t)fox_sin_(s->turn + 1440) * s->size / 256, n = (int64_t)fox_sin_(s->turn) * s->size / 256;         // 1/32768 pixel for a dot
  e[0] = s->mirror ? -c : c; e[1] = s->mirror ? -n : n; e[2] = -n; e[3] = c; e[4] = (int64_t)s->x * 256; e[5] = (int64_t)s->y * 256;
#ifdef FOX_DEMO
  if (s->kind >= FOX_ART) { FOX_DEMO(g->to, s); return; }   // the demo draws these itself
#endif
  if (s->kind == FOX_RIG) {
    const uint32_t f = (uint32_t)a->rig_from[s->what] + (uint32_t)s->frame;
    for (uint32_t i = a->steps[f]; i < (uint32_t)a->steps[f + 1]; i++) {
      const uint32_t *q = a->placed + i * 4, w0 = q[0], w1 = q[1], w2 = q[2], w3 = q[3]; const int64_t A = (int16_t)w0, B = (int16_t)(w0 >> 16), C = (int16_t)w1, E = (int16_t)(w1 >> 16), X = (int16_t)w2, Y = (int16_t)(w2 >> 16);
      m[0] = (e[0] * A + e[2] * B) >> 11; m[1] = (e[1] * A + e[3] * B) >> 11; m[2] = (e[0] * C + e[2] * E) >> 11; m[3] = (e[1] * C + e[3] * E) >> 11;
      m[4] = e[4] + ((e[0] * X + e[2] * Y) >> 5); m[5] = e[5] + ((e[1] * X + e[3] * Y) >> 5);
      fox_blit_(g, a->pic + (w3 & 0xFFFFu), m, (w3 >> 16) * s->visible / 255u, NULL, s->white);
    }
    return;
  }
  for (int i = 0; i < 4; i++) m[i] = e[i] * 2 / a->fine;
  if (s->kind == FOX_MAP) {
    const FoxTiles *t = a->tiles + s->what; if (!t->layers) return;
    // which cells can be seen: the corners of the window, taken back into the map
    const int64_t det = e[0] * e[3] - e[1] * e[2]; if (det > -32768 && det < 32768) return;
    int32_t x0 = INT32_MAX, x1 = INT32_MIN, y0 = INT32_MAX, y1 = INT32_MIN;
    for (int k = 0; k < 4; k++) {
      const int64_t dx = (k & 1 ? (int64_t)g->w * 65536 : 0) - e[4], dy = ((int64_t)g->top + (k & 2 ? g->rows : 0)) * 65536 - e[5];
      const int32_t u = (int32_t)(((e[3] * dx - e[2] * dy) / (det >> 15)) >> 20), v = (int32_t)(((e[0] * dy - e[1] * dx) / (det >> 15)) >> 20);
      if (u < x0) x0 = u;
      if (u > x1) x1 = u;
      if (v < y0) y0 = v;
      if (v > y1) y1 = v;
    }
    x0 -= t->side; x1 += t->side; y0 -= t->down; y1 += t->up;
    if (x0 < 0) x0 = 0;
    if (y0 < 0) y0 = 0;
    if (x1 >= (int32_t)t->w) x1 = (int32_t)t->w - 1;
    if (y1 >= (int32_t)t->h) y1 = (int32_t)t->h - 1;
    for (uint32_t l = 0; l < (uint32_t)t->layers; l++) for (int32_t y = y0; y <= y1; y++) for (int32_t x = x0; x <= x1; x++) {
      const uint32_t i = (l * t->h + (uint32_t)y) * t->w + (uint32_t)x; uint32_t k = t->wide ? fox_byte_(t->cells, i * 2) | fox_byte_(t->cells, i * 2 + 1) << 8 : fox_byte_(t->cells, i);
      if (!k) continue;
      const int flip = t->wide ? k >> 15 : k >> 7; k = (k & (t->wide ? 0x7FFFu : 0x7Fu)) - 1u; const int32_t X = (x + flip) * 16, Y = y * 16;
      int64_t q[6] = {flip ? -m[0] : m[0], flip ? -m[1] : m[1], m[2], m[3], e[4] + (e[0] * X + e[2] * Y) * 2, e[5] + (e[1] * X + e[3] * Y) * 2};
      fox_blit_(g, a->pic + t->kinds[k], q, s->visible, NULL, s->white);
    }
    return;
  }
  m[4] = e[4]; m[5] = e[5];
  if (s->kind == FOX_TEXT) {
    const FoxWords *w = a->words + s->item; if (w->pic < 0 || !s->letters) return;
    if (s->letters < 0 || s->letters >= (int32_t)w->letters) { fox_blit_(g, a->pic + w->pic, m, s->visible, NULL, s->white); return; }
    const uint32_t end = a->ends[w->from + s->letters - 1]; const FoxCut_ cut = {(int32_t)(end & 4095u), (int32_t)(end >> 12), w->high, w->top}; fox_blit_(g, a->pic + w->pic, m, s->visible, &cut, s->white); return;
  }
  const FoxBig *b = a->big + s->what; if (b->pic < 0) return;
  if (!s->repeats) { fox_blit_(g, a->pic + b->pic, m, s->visible, NULL, s->white); return; }
  const int64_t sx = e[0] * b->wide / 128, sy = e[1] * b->wide / 128, step = sx < 0 ? -sx : sx; if (step < 65536) return;
  int64_t i = (sx > 0 ? -e[4] : e[4] - (int64_t)g->w * 65536) / step - 1; const int64_t last = i + (int64_t)g->w * 65536 / step + 3;
  for (; i <= last; i++) { m[4] = ((e[4] + sx * i + 8192) >> 14) * 16384; m[5] = ((e[5] + sy * i + 8192) >> 14) * 16384; fox_blit_(g, a->pic + b->pic, m, s->visible, NULL, s->white); }
}
// Draws `rows` rows from `top` on into `to`: uint16_t with a palette, uint8_t without
static inline void fox_paint(const FoxPlayer *p, const FoxArt *a, uint32_t now, void *to, int16_t top, int16_t rows) {
  const FoxPen_ g = {a, to, (int32_t)p->scene->w, top, rows}; const uint32_t n = (uint32_t)p->scene->w * (uint32_t)rows;
#if COLOR_ART
  const uint32_t bg=a->palette ? rgb565_to888(a->palette[0]) : rgb888_gray(a->back);
  for(uint32_t i=0;i<n;++i){((uint32_t *)to)[i]=bg;if(!(i&255u))FOX_POLL();}
#else
  if (a->palette) for (uint32_t i = 0; i < n; i++) { ((uint16_t *)to)[i] = (uint16_t)a->palette[0]; if (!(i & 255u)) FOX_POLL(); }
  else if (!((uintptr_t)to & 3u) && !(n & 3u)) for (uint32_t i = 0; i < n / 4u; i++) { ((uint32_t *)to)[i] = (uint32_t)a->back * 0x01010101u; if (!(i & 255u)) FOX_POLL(); }   // four dots at once
  else for (uint32_t i = 0; i < n; i++) { ((uint8_t *)to)[i] = (uint8_t)a->back; if (!(i & 255u)) FOX_POLL(); }
#endif
  fox_draw(p, now, fox_sprite_, (void *)(uintptr_t)&g);
}
#ifdef __cplusplus
}
#endif
#endif
