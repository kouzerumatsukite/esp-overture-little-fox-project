// Native scanline composition. No allocation, no framebuffer, no panel state.
// A line contains 160 aligned words: left RGB565 pixel in low halfword.
// All source accesses are 32-bit for ESP8266 mapped flash / instruction RAM.
#pragma once
#include <stdint.h>
#define SCAN_W 320u
#define SCAN_H 240u
typedef struct { uint32_t pair[SCAN_W/2u]; } ScanLine;
_Static_assert(sizeof(ScanLine)==640u,"one native scanline");
typedef struct {
  const uint32_t *texels;   // dense row-major A4:index4, padded to a whole word
  const uint32_t *palette;  // sixteen RGB565 entries, two per word
  uint32_t w,h;
} ScanImage;
static inline uint32_t scan_get(const ScanLine *l,uint32_t x) {
  return (l->pair[x>>1]>>((x&1u)*16u))&65535u;
}
static inline void scan_put(ScanLine *l,uint32_t x,uint32_t c) {
  const uint32_t sh=(x&1u)*16u,m=65535u<<sh;
  l->pair[x>>1]=(l->pair[x>>1]&~m)|((c&65535u)<<sh);
}
static inline uint32_t scan_mix(uint32_t a,uint32_t b,uint32_t alpha) {
  if(!alpha)return a;
  if(alpha>=256u)return b;
  const uint32_t inv=256u-alpha;
  return (((((a>>11)*inv+(b>>11)*alpha+128u)>>8)&31u)<<11)|
         ((((((a>>5)&63u)*inv+((b>>5)&63u)*alpha+128u)>>8)&63u)<<5)|
         ((((a&31u)*inv+(b&31u)*alpha+128u)>>8)&31u);
}
static inline uint32_t scan_light(uint32_t c,uint32_t light) {
  if(light>=256u)return c;
  return (((c>>11)*light+128u)>>8)<<11 |
         ((((c>>5)&63u)*light+128u)>>8)<<5 |
         (((c&31u)*light+128u)>>8);
}
static inline void scan_clear(ScanLine *l,uint32_t c) {
  c&=65535u; c|=c<<16;
  for(uint32_t i=0;i<SCAN_W/2u;++i)l->pair[i]=c;
}
static inline void scan_span(ScanLine *l,int32_t x0,int32_t x1,uint32_t color,uint32_t alpha) {
  if(x0<0)x0=0;
  if(x1>(int32_t)SCAN_W)x1=SCAN_W;
  if(x0>=x1||!alpha)return;
  for(int32_t x=x0;x<x1;++x)
    scan_put(l,(uint32_t)x,scan_mix(scan_get(l,(uint32_t)x),color&65535u,alpha));
}
static inline uint32_t scan_byte(const uint32_t *p,uint32_t i) {
  return (p[i>>2]>>((i&3u)*8u))&255u;
}
// Draw one row of a scaled sprite. Coordinates are native panel pixels,
// rectangle [x,x+dw) × [y,y+dh). Sample at pixel centers, nearest for now.
// All dimensions are bounded so fixed-point stepping fits in 32 bits.
// One immutable source descriptor can be replayed on any scanline, in any
// order. The caller must freeze animation/camera/time for the whole frame.
static inline void scan_sprite(ScanLine *l,uint32_t row,const ScanImage *a,
    int32_t x,int32_t y,uint32_t dw,uint32_t dh,uint32_t mirror,
    uint32_t light,uint32_t opacity) {
  if(!a||!a->texels||!a->palette||!a->w||!a->h||
     a->w>4096u||a->h>4096u||!dw||!dh||dw>4096u||dh>4096u||
     x<-4096||x>4096||y<-4096||y>4096||row>=SCAN_H||!opacity)return;
  const int32_t ry=(int32_t)row-y;
  if(ry<0||(uint32_t)ry>=dh)return;
  const uint32_t sy=((2u*(uint32_t)ry+1u)*a->h)/(2u*dh);
  int32_t first=x<0?0:x,last=x+(int32_t)dw;
  if(last>(int32_t)SCAN_W)last=SCAN_W;
  if(first>=last)return;
  if(opacity>256u)opacity=256u;
  const uint32_t denom=2u*dw;
  uint32_t num=(2u*(uint32_t)(first-x)+1u)*a->w;
  for(int32_t i=first;i<last;++i,num+=2u*a->w) {
    uint32_t sx=num/denom;
    if(mirror)sx=a->w-1u-sx;
    const uint32_t t=scan_byte(a->texels,sy*a->w+sx);
    if(!(t>>4))continue;
    const uint32_t idx=t&15u;
    const uint32_t color=scan_light((a->palette[idx>>1]>>((idx&1u)*16u))&65535u,light);
    const uint32_t alpha=((t>>4)*opacity+7u)/15u;
    scan_put(l,(uint32_t)i,scan_mix(scan_get(l,(uint32_t)i),color,alpha));
  }
}
