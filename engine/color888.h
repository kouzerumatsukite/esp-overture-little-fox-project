// RGB565 palette entries and panel pixels. Compose in 0x00RRGGBB.
#pragma once
#include <stdint.h>
static inline int rgb888_clamp(int x){return x<0?0:x>255?255:x;}
static inline uint32_t rgb888_pack(int r,int g,int b){
  return (uint32_t)rgb888_clamp(r)<<16 | (uint32_t)rgb888_clamp(g)<<8 | rgb888_clamp(b);
}
static inline uint32_t rgb888_gray(int x){return rgb888_clamp(x)*0x10101u;}
static inline int rgb888_r(uint32_t c){return (c>>16)&255;}
static inline int rgb888_g(uint32_t c){return (c>>8)&255;}
static inline int rgb888_b(uint32_t c){return c&255;}
// Quantize red and blue together in two 16-bit lanes. For these bounded
// numerators floor(n/255) = (n + 1 + (n >> 8)) >> 8, without division.
static inline uint16_t rgb888_quantize565(uint32_t c, unsigned bias) {
  uint32_t rb=(c&0xff00ffu)*31u+bias*0x10001u;
  uint32_t g=((c>>8)&255u)*63u+bias;
  rb+=0x10001u+((rb>>8)&0xff00ffu);
  g+=1u+(g>>8);
  return ((rb>>13)&0xf800u) | ((g>>3)&0x7e0u) | ((rb>>8)&31u);
}
static inline uint16_t rgb888_to565(uint32_t c){
  return rgb888_quantize565(c,127);
}
// Center the 16 ordered thresholds in their bins. The endpoints stay
// exact and every channel uses the same rank at a given picture position.
static inline uint16_t rgb888_bayer565(uint32_t c, unsigned x, unsigned y) {
  static const uint8_t rank[16] = {
     0,  8,  2, 10,
    12,  4, 14,  6,
     3, 11,  1,  9,
    15,  7, 13,  5
  };
  const int bias = 247 - 16 * rank[(y & 3)*4 + (x & 3)];
  return rgb888_quantize565(c,bias);
}
static inline uint16_t rgb565_gray(int v){return rgb888_to565(rgb888_gray(v));}
static inline uint32_t rgb565_to888(uint32_t c){
  return rgb888_pack((c>>11)*255u/31u,((c>>5)&63u)*255u/63u,(c&31u)*255u/31u);
}
static inline int rgb888_lerp(int a,int b,int n,int d){return a+(b-a)*n/d;}
static inline uint32_t rgb888_mix(uint32_t a,uint32_t b,int n,int d){
  return rgb888_pack(rgb888_lerp(rgb888_r(a),rgb888_r(b),n,d),
                     rgb888_lerp(rgb888_g(a),rgb888_g(b),n,d),
                     rgb888_lerp(rgb888_b(a),rgb888_b(b),n,d));
}
static inline uint32_t rgb888_toward_gray(uint32_t a,int b,int n,int d){
  return rgb888_pack(rgb888_lerp(rgb888_r(a),b,n,d),
                     rgb888_lerp(rgb888_g(a),b,n,d),
                     rgb888_lerp(rgb888_b(a),b,n,d));
}
static inline uint32_t rgb888_scale(uint32_t a,int light){
  return rgb888_pack(rgb888_r(a)*light/256,rgb888_g(a)*light/256,rgb888_b(a)*light/256);
}
static inline uint32_t rgb888_add(uint32_t a,int light){
  return rgb888_pack(rgb888_r(a)+light,rgb888_g(a)+light,rgb888_b(a)+light);
}
static inline uint32_t rgb888_avg4(uint32_t a,uint32_t b,uint32_t c,uint32_t d){
  return rgb888_pack((rgb888_r(a)+rgb888_r(b)+rgb888_r(c)+rgb888_r(d))/4,
                     (rgb888_g(a)+rgb888_g(b)+rgb888_g(c)+rgb888_g(d))/4,
                     (rgb888_b(a)+rgb888_b(b)+rgb888_b(c)+rgb888_b(d))/4);
}
static inline int rgb888_lit(int v,int light,int white){
  return rgb888_clamp(rgb888_lerp(v,255,white,255)*light/256);
}
#if ST_PALETTE == 2
static inline uint32_t a2i6_texel(uint32_t c, const uint32_t *palette) {
  const uint32_t alpha = c >> 6;
  return alpha ? (alpha * 0x55000000u) | palette[c & 63] : 0;
}
#endif
#if ST_RGBA || ST_PALETTE
#define SAMPLE_OPAQUE 0xff000000u
static inline uint32_t rgb888_paint(uint32_t old,uint32_t sample,int light,int white,int opacity){
  const int a=(int)(sample>>24)*opacity;
  if(!a)return old;
  if(a==255*256 && light==256 && !white)return sample&0xffffffu;
  return rgb888_pack(
    rgb888_lerp(rgb888_r(old),rgb888_lit(rgb888_r(sample),light,white),a,255*256),
    rgb888_lerp(rgb888_g(old),rgb888_lit(rgb888_g(sample),light,white),a,255*256),
    rgb888_lerp(rgb888_b(old),rgb888_lit(rgb888_b(sample),light,white),a,255*256));
}
#else
// sample: RGB565 in the upper halfword, A4:index4 in the low byte.
static inline uint32_t rgb888_paint(uint32_t old,uint32_t sample,int light,int white,int opacity){
  const int a=(int)((sample>>4)&15u)*opacity;
  if(!a)return old;
  const uint32_t p=sample>>16;
  if(a==3840 && light==256 && !white)return rgb565_to888(p);
  return rgb888_pack(
    rgb888_lerp(rgb888_r(old),rgb888_lit((int)((p>>11)*255u/31u),light,white),a,3840),
    rgb888_lerp(rgb888_g(old),rgb888_lit((int)(((p>>5)&63u)*255u/63u),light,white),a,3840),
    rgb888_lerp(rgb888_b(old),rgb888_lit((int)((p&31u)*255u/31u),light,white),a,3840));
}
#endif
