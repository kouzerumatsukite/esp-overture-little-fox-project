// Optional artwork sampling. 4-bit or 8-bit coverage, fixed-point only.
// Filter mode bits are shared by firmware and the WebAssembly movie preview.
#pragma once
#include <stdint.h>
#ifndef BILINEAR
#define BILINEAR 0
#endif
#ifndef AA
#define AA 0
#endif
#if (BILINEAR != 0 && BILINEAR != 1) || (AA != 0 && AA != 2)
#error "BILINEAR must be 0 or 1; AA must be 0 or 2"
#endif
enum { FILTER_LINEAR = 1, FILTER_AA = 2 };
#define FILTER_DEFAULT ((BILINEAR ? FILTER_LINEAR : 0) | (AA ? FILTER_AA : 0))
#if SERIAL_CONTROL
extern uint32_t filter_mode;
#endif
// Accumulate premultiplied light, not straight luminance: transparent texels
// must not pull the colour towards black. Each sample contributes weight 256.
#if COLOR_ART
#include "color888.h"
typedef struct { uint32_t coverage, r, g, b; } FilterSum;
static inline void filter_add(FilterSum *s, uint32_t c, uint32_t weight, int32_t light, uint32_t white) {
#if ST_RGBA || ST_PALETTE
  const uint32_t a = (c >> 24) * weight;
  if (!a) return;
  s->coverage += a;
  s->r += a * rgb888_lit(rgb888_r(c), light, white);
  s->g += a * rgb888_lit(rgb888_g(c), light, white);
  s->b += a * rgb888_lit(rgb888_b(c), light, white);
}
static inline int filter_channel(int old, int sum, int coverage, int opacity, int samples) {
  // Four taps can require a 34-bit product, but only its top bits
  // matter. Split at bit 16, then use native unsigned word multiplies.
  // |delta|<=255*255*256*samples and opacity<=256.
  const int delta=sum-coverage*old;
  const uint32_t magnitude=(uint32_t)(delta<0?-delta:delta);
  const uint32_t scale=(unsigned)opacity;
  uint32_t step=(magnitude>>16)*scale+((magnitude&65535u)*scale>>16);
  if(samples==4)step>>=2;
  const int q=(int)div255_u16(step);
  return old+(delta<0?-q:q);
}
#else
  const uint32_t a = ((c >> 4) & 15u) * weight, p = c >> 16;
  if (!a) return;
  s->coverage += a;
  s->r += a * rgb888_lit((p >> 11) * 255u / 31u, light, white);
  s->g += a * rgb888_lit(((p >> 5) & 63u) * 255u / 63u, light, white);
  s->b += a * rgb888_lit((p & 31u) * 255u / 31u, light, white);
}
static inline int filter_channel(int old, int sum, int coverage, int opacity, int samples) {
  return old + (sum - coverage * old) * opacity / (15 * 256 * 256 * samples);
}
#endif
static inline uint32_t filter_finish(FilterSum s, uint32_t old, uint32_t opacity, uint32_t samples) {
  return rgb888_pack(filter_channel(rgb888_r(old), s.r, s.coverage, opacity, samples),
                     filter_channel(rgb888_g(old), s.g, s.coverage, opacity, samples),
                     filter_channel(rgb888_b(old), s.b, s.coverage, opacity, samples));
}
#else
typedef struct { uint32_t coverage, light; } FilterSum;
static inline void filter_add(FilterSum *s, uint32_t c, uint32_t weight, int32_t light, uint32_t white) {
  const uint32_t a = (c >> 4) * weight;
  if (!a) return;
  uint32_t v = c & 15u;
  v += ((15u - v) * white + 127u) / 255u;
  int32_t l = (int32_t)v * 17 * light >> 8;
  if (l > 255) l = 255;
  if (l < 0) l = 0;
  s->coverage += a;
  s->light += a * (uint32_t)l;
}
static inline uint8_t filter_finish(FilterSum s, uint8_t old, uint32_t opacity, uint32_t samples) {
  const int32_t d = (int32_t)s.light - (int32_t)(s.coverage * old);
  // For one or four samples the maximum numerator fits in signed 32 bits.
  return (uint8_t)(old + d * (int32_t)opacity / (int32_t)(15u * 256u * 256u * samples));
}
#endif
// Four-bit fractional weights: sum exactly 256. Source texel centers are at
// n+0.5; using a 4-bit fraction saves multiplies and supports negative coords.
static inline uint32_t filter_frac(int32_t center) { return ((uint32_t)center >> 12) & 15u; }
