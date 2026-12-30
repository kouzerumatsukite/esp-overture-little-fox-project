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

// Compose in separate channels, quantize only the result. Never perform
// light/alpha arithmetic on the packed byte itself.
static inline int rgb332_clamp(int x){return x<0?0:x>255?255:x;}
static inline uint32_t rgb332_pack(int r,int g,int b){
  return ((uint32_t)(rgb332_clamp(r)*7+127)/255u)<<5 |
         ((uint32_t)(rgb332_clamp(g)*7+127)/255u)<<2 |
         (uint32_t)(rgb332_clamp(b)*3+127)/255u;
}
static inline uint32_t rgb332_gray(int x){return rgb332_pack(x,x,x);}
static inline int rgb332_r(uint32_t c){return (int)((c>>5)*255u/7u);}
static inline int rgb332_g(uint32_t c){return (int)(((c>>2)&7u)*255u/7u);}
static inline int rgb332_b(uint32_t c){return (int)((c&3u)*85u);}
static inline uint32_t rgb565_gray(int v){
  const uint32_t c=(uint32_t)rgb332_clamp(v);
  return ((c*31u+127u)/255u)<<11|((c*63u+127u)/255u)<<5|(c*31u+127u)/255u;
}
static inline int rgb332_lerp(int a,int b,int n,int d){return a+(b-a)*n/d;}
static inline uint32_t rgb332_mix(uint32_t a,uint32_t b,int n,int d){
  return rgb332_pack(rgb332_lerp(rgb332_r(a),rgb332_r(b),n,d),
                     rgb332_lerp(rgb332_g(a),rgb332_g(b),n,d),
                     rgb332_lerp(rgb332_b(a),rgb332_b(b),n,d));
}
static inline uint32_t rgb332_toward_gray(uint32_t a,int b,int n,int d){
  return rgb332_pack(rgb332_lerp(rgb332_r(a),b,n,d),
                     rgb332_lerp(rgb332_g(a),b,n,d),
                     rgb332_lerp(rgb332_b(a),b,n,d));
}
static inline uint32_t rgb332_scale(uint32_t a,int light){
  return rgb332_pack(rgb332_r(a)*light/256,rgb332_g(a)*light/256,rgb332_b(a)*light/256);
}
static inline uint32_t rgb332_add(uint32_t a,int light){
  return rgb332_pack(rgb332_r(a)+light,rgb332_g(a)+light,rgb332_b(a)+light);
}
static inline uint32_t rgb332_avg4(uint32_t a,uint32_t b,uint32_t c,uint32_t d){
  return rgb332_pack((rgb332_r(a)+rgb332_r(b)+rgb332_r(c)+rgb332_r(d))/4,
                     (rgb332_g(a)+rgb332_g(b)+rgb332_g(c)+rgb332_g(d))/4,
                     (rgb332_b(a)+rgb332_b(b)+rgb332_b(c)+rgb332_b(d))/4);
}
static inline int rgb332_lit(int v,int light,int white){
  return rgb332_clamp(rgb332_lerp(v,255,white,255)*light/256);
}
// sample: RGB565 in the upper halfword, A4:index4 in the low byte.
static inline uint32_t rgb332_paint(uint32_t old,uint32_t sample,int light,int white,int opacity){
  const int a=(int)((sample>>4)&15u)*opacity;
  if(!a)return old;
  const uint32_t p=sample>>16;
  return rgb332_pack(
    rgb332_lerp(rgb332_r(old),rgb332_lit((int)((p>>11)*255u/31u),light,white),a,3840),
    rgb332_lerp(rgb332_g(old),rgb332_lit((int)(((p>>5)&63u)*255u/63u),light,white),a,3840),
    rgb332_lerp(rgb332_b(old),rgb332_lit((int)((p&31u)*255u/31u),light,white),a,3840));
}
