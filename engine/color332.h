// Compact true-color canvas helpers. No extra frame storage or palette lookup.
// RGB332 is a fixed 256-color space, not grayscale tinted at the panel.
#pragma once
#include <stdint.h>
static inline uint32_t rgb332_to565(uint32_t c) {
  const uint32_t r=c>>5,g=(c>>2)&7u,b=c&3u;
  return ((r<<2|r>>1)<<11) | ((g*9u)<<5) | (b<<3|b<<1|b>>1);
}
static inline uint32_t rgb332_interp(uint32_t a,uint32_t b,uint32_t c,uint32_t d,uint32_t fx,uint32_t fy) {
  const uint32_t p=a*(256u-fx)+b*fx,q=c*(256u-fx)+d*fx;
  return (p*(256u-fy)+q*fy+32768u)>>16;
}
static inline uint32_t rgb332_bilinear565(uint32_t a,uint32_t b,uint32_t c,uint32_t d,uint32_t fx,uint32_t fy) {
  a=rgb332_to565(a);b=rgb332_to565(b);c=rgb332_to565(c);d=rgb332_to565(d);
  return rgb332_interp(a>>11,b>>11,c>>11,d>>11,fx,fy)<<11 |
         rgb332_interp((a>>5)&63u,(b>>5)&63u,(c>>5)&63u,(d>>5)&63u,fx,fy)<<5 |
         rgb332_interp(a&31u,b&31u,c&31u,d&31u,fx,fy);
}
