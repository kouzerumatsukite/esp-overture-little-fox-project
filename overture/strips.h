#include "renderer-choice.h"
#if TLFS_FIELD_RENDERER
// TFT strip renderer. During planning the upper part of the canvas
// holds immutable draw commands. The lower part becomes a native RGB strip.
// No panel writes until the entire plan fits and all effects are supported.
#pragma once
#include <stddef.h>
enum { SOLID, GRADIENT, SCALE, FADE, POINTS, IMAGE, GROUND_MAP, MIST_MAP, ADD_MAP, LAMP_MAP };
#else
// ILI9341 nearest renderer. During planning the upper part of the canvas
// holds immutable draw commands. The lower part becomes a native RGB strip.
// No panel writes until the entire plan fits and all effects are supported.
#pragma once
#include <stddef.h>
enum { SOLID, GRADIENT, SCALE, FADE, POINTS, IMAGE, GROUND_MAP, MIST_MAP, ADD_MAP, LAMP_MAP, EXT_GROUND, EXT_MIST };
#endif
typedef struct {
  int kind, l, t, r, b;
  int v, w, h, extra;
} Draw;
typedef struct {
  int u, v, du, dv;
  unsigned char source[offsetof(FilterImage, tag)]; // exclude transient row and flash caches
} Texture;
static unsigned char *commands;
#if TLFS_FIELD_RENDERER
enum { LIST_BYTES = (W*H - STRIP_WORDS)*sizeof(DemoPixel) };
#else
enum { LIST_BYTES = (W*H - 320*STRIP_STORAGE_ROWS)*sizeof(DemoPixel) };
#endif
static unsigned used, maps, available, batch;
static uint8_t *masks, *lights;
static uint8_t *plane(unsigned i) {
  return i<2 ? masks+i*W*H : commands+LIST_BYTES-(i-1)*W*H;
}

static int recording, rejected;
#if TLFS_FIELD_RENDERER
#if CAMERA_STRIPS
// The existing 24 KiB transition arena is IRAM on LX106: read and write
// snapshots as aligned words only, never as RGB scanlines or byte arrays.
static unsigned saved_used, new_end, saved_kind;
static unsigned theatre_end, saved_theatre_end;
static int theatre_scale, saved_theatre_scale;
// Screen-space titles and portraits preserve the authored horizontal layout.
static int screen_overlay; // 0 scene; otherwise 1 + panel Y origin
static int saved_progress;
static void reset_recording(void) {
  available=LIST_BYTES; lights=0; maps=used=batch=0; theatre_end=0; theatre_scale=256;
}
static int save_transition_plan(unsigned kind, int p) {
  if (rejected || !used || used+maps*W*H>sizeof old) return 0;
#if DOUBLE_ART
  detail_clear();
#endif
  volatile uint32_t *dest=old;
  for (unsigned i=0;i<used;i+=4) {
    uint32_t q; __builtin_memcpy(&q,commands+i,4); *dest++=q;
    if(!(i&255))demo_poll();
  }
  for (unsigned m=0;m<maps;++m) for (unsigned i=0;i<W*H;i+=4) {
    uint32_t q; __builtin_memcpy(&q,plane(m)+i,4); *dest++=q;
    if(!(i&255))demo_poll();
  }
  saved_used=used; saved_kind=kind; saved_progress=p;
  saved_theatre_end=theatre_end; saved_theatre_scale=theatre_scale;
  reset_recording();
  return 1;
}
static void plan_read(void *dst,unsigned at,unsigned bytes,int saved) {
  if (!saved) { __builtin_memcpy(dst,commands+at,bytes); return; }
  const volatile uint32_t *source=old+at/4;
  for (unsigned i=0;i<bytes;i+=4) {uint32_t q=*source++;__builtin_memcpy((uint8_t*)dst+i,&q,4);}
}
static unsigned saved_byte(unsigned at) {
  const volatile uint32_t *words=old;
  return (words[at>>2]>>(8*(at&3)))&255u;
}
static unsigned plan_byte(unsigned at,int saved) {
  return saved ? saved_byte(at) : commands[at];
}
#if ST_STRIPS
// The cover camera sees 60x48 authored dots on a 160x128 panel.
// Screen-space captions and actors instead fit the entire 128-dot width.
static int world_x(int x) { return st_full ? ST_VIEW_X+(6*x+3)/16 : x; }
static int world_y(int y) { return st_full ? (6*y+3)/16 : y; }
static int project_y(int y) { return st_full ? div3_signed(8*y+1) : y; }
static int camera_center(void) { return st_full ? div3_signed((64-ST_VIEW_X)*8) : 64; }
#else
static int world_x(int x) { return x/5+ILI_VIEW_X; }
static int world_y(int y) { return y/5; }
static int project_y(int y) { return y*5; }
static int camera_center(void) { return (64-ILI_VIEW_X)*5; }
#endif
static int theatre_x(int x,int scale) {
  const int center=camera_center();
  return center+(x-center)*scale/256;
}
static int theatre_y(int y,int scale) { return STRIP_HEIGHT+(y-STRIP_HEIGHT)*scale/256; }
static int theatre_source_y(int y,int scale) { return STRIP_HEIGHT+(y-STRIP_HEIGHT)*256/scale; }
static void record_theatre(int scale) {
  if (theatre_end) {demo_fallback();return;}
  theatre_end=used; theatre_scale=scale;
  lights=0;batch=0;
}
#endif
#else
#if ILI_FULLSCREEN
// The existing 24 KiB transition arena is IRAM on LX106: read and write
// snapshots as aligned words only, never as RGB scanlines or byte arrays.
static unsigned saved_used, new_end, saved_kind;
static unsigned theatre_end, saved_theatre_end;
static int theatre_scale, saved_theatre_scale;
// Screen-space titles and portraits preserve the authored horizontal layout.
static int screen_overlay; // 0 scene; otherwise 1 + panel Y origin
static int saved_progress;
static void reset_recording(void) {
  available=LIST_BYTES; lights=0; maps=used=batch=0; theatre_end=0; theatre_scale=256;
}
static int save_transition_plan(unsigned kind, int p) {
  if (rejected || !used || used+maps*W*H>sizeof old) return 0;
  detail_clear();
  volatile uint32_t *dest=old;
  for (unsigned i=0;i<used;i+=4) {
    uint32_t q; __builtin_memcpy(&q,commands+i,4); *dest++=q;
    if(!(i&255))demo_poll();
  }
  for (unsigned m=0;m<maps;++m) for (unsigned i=0;i<W*H;i+=4) {
    uint32_t q; __builtin_memcpy(&q,plane(m)+i,4); *dest++=q;
    if(!(i&255))demo_poll();
  }
  saved_used=used; saved_kind=kind; saved_progress=p;
  saved_theatre_end=theatre_end; saved_theatre_scale=theatre_scale;
  reset_recording();
  return 1;
}
static void plan_read(void *dst,unsigned at,unsigned bytes,int saved) {
  if (!saved) { __builtin_memcpy(dst,commands+at,bytes); return; }
  const volatile uint32_t *source=old+at/4;
  for (unsigned i=0;i<bytes;i+=4) {uint32_t q=*source++;__builtin_memcpy((uint8_t*)dst+i,&q,4);}
}
static unsigned saved_byte(unsigned at) {
  const volatile uint32_t *words=old;
  return (words[at>>2]>>(8*(at&3)))&255u;
}
static unsigned plan_byte(unsigned at,int saved) {
  return saved ? saved_byte(at) : commands[at];
}
static int theatre_x(int x,int scale) {
  const int center=ILI_EXACT ? STRIP_WIDTH/2 : (64-ILI_VIEW_X)*5;
  return center+(x-center)*scale/256;
}
static int theatre_y(int y,int scale) { const int cy=ILI_EXACT ? VIEW_Y+2*H : STRIP_HEIGHT;return cy+(y-cy)*scale/256; }
static int theatre_source_y(int y,int scale) {const int cy=ILI_EXACT ? VIEW_Y+2*H : STRIP_HEIGHT;return cy+(y-cy)*256/scale; }
static void record_theatre(int scale) {
  if (theatre_end) {demo_fallback();return;}
  theatre_end=used; theatre_scale=scale;
  lights=0;batch=0;
}
#endif
#endif
int demo_recording(void) { return recording; }
void demo_fallback(void) { rejected = 1; }
#define REQUIRE_CANVAS() do { if (recording) { demo_fallback(); return; } } while (0)
static void append_draw(const Draw *d, const Texture *image) {
  lights = 0;
  batch = 0;
  const unsigned bytes = sizeof *d + (image ? sizeof *image : 0);
  if (used + bytes > available) {
    demo_fallback();
    return;
  }
#if TLFS_FIELD_RENDERER
#if CAMERA_STRIPS
  Draw encoded=*d;
  if(screen_overlay)encoded.kind|=screen_overlay<<8;
  __builtin_memcpy(commands+used,&encoded,sizeof encoded);
#else
  __builtin_memcpy(commands+used, d, sizeof *d);
#endif
#else
#if ILI_FULLSCREEN
  Draw encoded=*d;
  if(screen_overlay)encoded.kind|=screen_overlay<<8;
  __builtin_memcpy(commands+used,&encoded,sizeof encoded);
#else
  __builtin_memcpy(commands+used, d, sizeof *d);
#endif
#endif
  used += sizeof *d;
  if (image) {
    __builtin_memcpy(commands+used, image, sizeof *image);
    used += sizeof *image;
  }
}
// Two 128x48 byte planes fit in the old horizontal-phase transfer buffer.
// Keep authored procedural effects on their original grid.
static uint8_t *record_map(int kind, int light) {
  if (kind==ADD_MAP && lights) return lights;
  // Additional maps grow down from the unused end of the command list.
  if (rejected) return 0;
  if (maps>=2) {
    if (used+sizeof(Draw)+W*H>available) { demo_fallback(); return 0; }
    available-=W*H;
  }
#if TLFS_FIELD_RENDERER
  Draw d={kind,0,0,STRIP_WIDTH,STRIP_HEIGHT,light,0,0,0};
#else
  Draw d={kind,ILI_EXACT?VIEW_X:0,ILI_EXACT?VIEW_Y:0,ILI_EXACT?VIEW_X+2*W:STRIP_WIDTH,ILI_EXACT?VIEW_Y+2*H:STRIP_HEIGHT,light,0,0,0};
#endif
  d.w=maps++;
  append_draw(&d,0);
  uint8_t *m=plane(d.w);
  // Mist assigns every byte; no need to clear it first. Other maps
  // keep a packed byte representation, cleared via aligned word stores.
  if(kind!=MIST_MAP) {
    _Static_assert((W*H)%512==0,"whole map blocks");
    if(!((uintptr_t)m&3u)) {
      uint8_t *aligned=__builtin_assume_aligned(m,4);
      const uint32_t zero=0;
      for(unsigned i=0;i<W*H;i+=512) {
        demo_poll();
        for(unsigned j=0;j<512;j+=4)
          __builtin_memcpy(aligned+i+j,&zero,4);
      }
    } else {
      for(unsigned i=0;i<W*H;++i){m[i]=0;if(!(i&511))demo_poll();}
    }
  }
  if (kind==ADD_MAP) lights=m;
  return m;
}
static void record_add(int x,int y,int v) {
  if ((unsigned)x>=W || (unsigned)y>=H || v<=0) return;
  // Sparse glints and fireflies interleave with sprites. Once both
  // transfer planes are occupied, store only the actual affected dots.
  if (!lights && maps>=2) {
    if (rejected) return;
    if (!batch) {
      Draw d={POINTS,0,0,STRIP_WIDTH,STRIP_HEIGHT,0,0,0,0};
      append_draw(&d,0);
      if (rejected) return;
      batch=used;
    }
    if (used+4>available) { demo_fallback(); return; }
    commands[used++]=x;
    commands[used++]=y;
    commands[used++]=least(v,255);
    ++used;
    unsigned count=used-batch;
    __builtin_memcpy(commands+batch-sizeof(Draw)+offsetof(Draw,v),&count,sizeof count);
    return;
  }
  uint8_t *m=record_map(ADD_MAP,0);
  if (m) m[y*W+x]=least(255,m[y*W+x]+v);
}
// First panel pixel whose center falls inside this authored edge.
static int edge_x(int x) {
#if TLFS_FIELD_RENDERER
#if ST_STRIPS
  if (!st_full) return x;
  return screen_overlay ? (5*x+1)/4 : least(160,most(0,div3_signed(8*(x-ST_VIEW_X)+1)));
#elif CAMERA_STRIPS
  return screen_overlay ? (5*x)/2 : least(STRIP_WIDTH,most(0,5*(x-ILI_VIEW_X)));
#else
  return (5*x)/2;
#endif
}
static int edge_y(int y) {
#if ST_STRIPS
  if (!st_full) return y;
  return screen_overlay ? (5*y+1)/4+screen_overlay-1 : project_y(y);
#elif CAMERA_STRIPS
  return screen_overlay ? (5*y)/2+screen_overlay-1 : 5*y;
#else
  return (5*y)/2;
#endif
}
static void rectangle(int kind, int l, int t, int r, int b, int v, int w, int h) {
  Draw d = {kind, edge_x(most(0,l)), edge_y(most(0,t)), edge_x(least(W,r)), edge_y(least(H,b)), v,w,h,t};
#else
#if ILI_EXACT
  return least(STRIP_WIDTH,most(0,VIEW_X+2*x));
#elif ILI_FULLSCREEN
  return screen_overlay ? (5*x)/2 : least(320,most(0,5*(x-ILI_VIEW_X)));
#else
  return (5*x)/2;
#endif
}
static int edge_y(int y) {
#if ILI_EXACT
  return least(STRIP_HEIGHT,most(0,VIEW_Y+2*y));
#elif ILI_FULLSCREEN
  return screen_overlay ? (5*y)/2+screen_overlay-1 : 5*y;
#else
  return (5*y)/2;
#endif
}
static void rectangle(int kind, int l, int t, int r, int b, int v, int w, int h) {
#if ILI_EXTENDED
  Draw d={kind,edge_x(l),edge_y(t),edge_x(r),edge_y(b),v,w,h,t};
  if((kind==SOLID || kind==GRADIENT || kind==SCALE || kind==FADE)&&l==0&&r==W){
    d.l=0;d.r=320;
    if(t==0&&b==H){d.t=0;d.b=240;}
    else if(b==H)d.b=240;
  }
#else
  Draw d = {kind, edge_x(most(0,l)), edge_y(most(0,t)), edge_x(least(W,r)), edge_y(least(H,b)), v,w,h,t};
#endif
#endif
  if (d.l < d.r && d.t < d.b) append_draw(&d, 0);
}
void demo_box(int l,int t,int r,int b,uint32_t color) { rectangle(SOLID,l,t,r,b,color,0,0); }
void demo_background(uint32_t color) { rectangle(SOLID,0,0,W,H,color,0,0); }
static void record_image(FilterImage *a, int dx, int dy, int dw, int dh, int light, int opacity,
                         int white, int l, int r, int t, int b) {
  Draw d = {IMAGE,edge_x(l),edge_y(t),edge_x(r),edge_y(b),light,opacity,white,0};
  if (d.l>=d.r || d.t>=d.b) return;
#if TLFS_FIELD_RENDERER
  // Q16 source steps and pixel-center origins for this camera.
  Texture q;
#if ST_STRIPS
  const int n=!st_full ? 1 : screen_overlay ? 5 : 8;
  const int m=!st_full ? 1 : screen_overlay ? 4 : 3;
  const int view=st_full && !screen_overlay ? ST_VIEW_X : 0;
  const int origin=screen_overlay ? screen_overlay-1 : 0;
#if ST_FAST_SPANS
  if (!st_full && dw==a->w*256) {
    q.du=65536; q.u=((2*d.l+1)*128-dx)*256;
  } else
#endif
  {
    q.du=((int64_t)a->w*16777216*m+n*dw-1)/(n*dw);
    q.u=(int64_t)((2*d.l+1)*128*m+(view*256-dx)*n)*a->w*65536/(n*dw);
  }
#if ST_FAST_SPANS
  if (!st_full && dh==a->h*256) {
    q.dv=65536; q.v=((2*(d.t-origin)+1)*128-dy)*256;
  } else
#endif
  {
    q.dv=((int64_t)a->h*16777216*m+n*dh-1)/(n*dh);
    q.v=(int64_t)((2*(d.t-origin)+1)*128*m-dy*n)*a->h*65536/(n*dh);
  }
#elif CAMERA_STRIPS
  if(screen_overlay){
    q.du=((int64_t)a->w*67108864+5LL*dw-1)/(5LL*dw);
    q.dv=((int64_t)a->h*67108864+5LL*dh-1)/(5LL*dh);
    q.u=((int64_t)((2*d.l+1)*512-10*dx)*a->w*65536)/(5LL*dw);
    q.v=((int64_t)((2*(d.t-screen_overlay+1)+1)*512-10*dy)*a->h*65536)/(5LL*dh);
  } else {
  q.du = ((int64_t)a->w * 33554432 + 5LL*dw-1) / (5LL*dw);
  q.dv = ((int64_t)a->h * 33554432 + 5LL*dh-1) / (5LL*dh);
  q.u = ((int64_t)((2*d.l+1+10*ILI_VIEW_X)*256-10*dx)*a->w*65536)/(5LL*dw);
  q.v = ((int64_t)((2*d.t+1)*256-10*dy)*a->h*65536)/(5LL*dh);
  }
#else
  q.du = ((int64_t)a->w * 67108864 + 5LL*dw-1) / (5LL*dw);
  q.dv = ((int64_t)a->h * 67108864 + 5LL*dh-1) / (5LL*dh);
  q.u = ((int64_t)((2*d.l+1)*512-10*dx)*a->w*65536)/(5LL*dw);
  q.v = ((int64_t)((2*d.t+1)*512-10*dy)*a->h*65536)/(5LL*dh);
#endif
  __builtin_memcpy(q.source, a, sizeof q.source);
  append_draw(&d, &q);
}
int demo_plan(DemoPixel *px, const Sync *s, uint8_t *scratch) {
#if !CAMERA_STRIPS
  if (filter_mode) return 0;
#endif
  commands = (unsigned char *)(px + STRIP_WORDS);
  available=LIST_BYTES;
  masks=scratch;
  lights=0;
  maps=used=rejected=batch=0;
#if CAMERA_STRIPS
  saved_kind=saved_used=new_end=saved_theatre_end=0;
  theatre_end=0; theatre_scale=saved_theatre_scale=256;screen_overlay=0;
#endif
#else
  // Q16 steps in the doubled texture, at 2.5 panel pixels per authored dot.
  Texture q;
#if ILI_EXACT
#if ILI_FAST_SPANS
  if(dw==a->w*256){q.du=65536;q.u=((2*(d.l-VIEW_X)+1)*128-2*dx)*256;}
  else
#endif
  {q.du=((int64_t)a->w*16777216+dw-1)/dw;
   q.u=((int64_t)((2*(d.l-VIEW_X)+1)*128-2*dx)*a->w*65536)/dw;}
#if ILI_FAST_SPANS
  if(dh==a->h*256){q.dv=65536;q.v=((2*(d.t-VIEW_Y)+1)*128-2*dy)*256;}
  else
#endif
  {q.dv=((int64_t)a->h*16777216+dh-1)/dh;
   q.v=((int64_t)((2*(d.t-VIEW_Y)+1)*128-2*dy)*a->h*65536)/dh;}
#elif ILI_FULLSCREEN
  if(screen_overlay){
    q.du=((int64_t)a->w*67108864+5LL*dw-1)/(5LL*dw);
    q.dv=((int64_t)a->h*67108864+5LL*dh-1)/(5LL*dh);
    q.u=((int64_t)((2*d.l+1)*512-10*dx)*a->w*65536)/(5LL*dw);
    q.v=((int64_t)((2*(d.t-screen_overlay+1)+1)*512-10*dy)*a->h*65536)/(5LL*dh);
  } else {
  q.du = ((int64_t)a->w * 33554432 + 5LL*dw-1) / (5LL*dw);
  q.dv = ((int64_t)a->h * 33554432 + 5LL*dh-1) / (5LL*dh);
  q.u = ((int64_t)((2*d.l+1+10*ILI_VIEW_X)*256-10*dx)*a->w*65536)/(5LL*dw);
  q.v = ((int64_t)((2*d.t+1)*256-10*dy)*a->h*65536)/(5LL*dh);
  }
#else
  q.du = ((int64_t)a->w * 67108864 + 5LL*dw-1) / (5LL*dw);
  q.dv = ((int64_t)a->h * 67108864 + 5LL*dh-1) / (5LL*dh);
  q.u = ((int64_t)((2*d.l+1)*512-10*dx)*a->w*65536)/(5LL*dw);
  q.v = ((int64_t)((2*d.t+1)*512-10*dy)*a->h*65536)/(5LL*dh);
#endif
  __builtin_memcpy(q.source, a, sizeof q.source);
#if ILI_EXTENDED
  // Extend sky with its actual top-edge texels fading into a native color
  // field. Reflect the bottom ground texture, never the completed image.
  if(d.t>0 && a->art && !a->min_y && (a->art==ART(sky_night)||a->art==ART(dusk_sky)||a->art==ART(hills_day))){
    Draw top=d;top.b=least(d.t,EXT_Y0);top.t=0;top.extra=1;Texture edge=q;edge.v=32768;edge.dv=0;append_draw(&top,&edge);
  }
  if(d.b<240 && a->art==ART(ground)){
    Draw below=d;below.t=most(d.b,EXT_Y0+2*H);below.b=240;below.extra=2;Texture edge=q;edge.v=32768;edge.dv=65536;append_draw(&below,&edge);
  }
#endif
  append_draw(&d, &q);
}
int demo_plan(DemoPixel *px, const Sync *s, uint8_t *scratch) {
  if (filter_mode && !ILI_FULLSCREEN) return 0;
  commands = (unsigned char *)(px + 320*STRIP_STORAGE_ROWS);
  available=LIST_BYTES;
  masks=scratch;
  lights=0;
  maps=used=rejected=batch=0;
#if ILI_FULLSCREEN
  saved_kind=saved_used=new_end=saved_theatre_end=0;
  theatre_end=0; theatre_scale=saved_theatre_scale=256;screen_overlay=0;
#endif
#endif
  recording = 1;
  demo_picture(px, s);
  recording = 0;
  return !rejected && used;
}
static inline uint32_t shade(uint32_t old,uint32_t c,int light,int white,int opacity) {
#if TLFS_FIELD_RENDERER
#if ST_RGBA || ST_PALETTE
  if ((c>>24)==255 && !white && opacity==256 && (unsigned)light<=256) {
    if (light==256) return c&0xffffff;
    return ((((c&0xff00ff)*light)>>8)&0xff00ff) | ((((c&0xff00)*light)>>8)&0xff00);
  }
#endif
  return rgb888_paint(old,c,light,white,opacity);
}
#ifndef ST_WORD_SPANS
#define ST_WORD_SPANS 2
#endif
#if ST_WORD_SPANS && ST_PALETTE == 3 && ST_STRIPS && ST_FAST_SPANS
static inline void word_span_pixel(DemoPixel *out,const Draw *d,uint32_t c) {
  if(c>>24)*out=shade(*out,c,d->v,d->h,d->w);
}
// Clip before reaching here. A cropped row may begin at any byte in a
// word, and mirrored rows walk in the opposite direction. Only consume
// a group when all four indices are inside the already-clipped span.
static __attribute__((noinline)) void paint_word_span(DemoPixel *out,const Draw *d,const Row *row,
    int x,int end,unsigned at,int sign) {
  if(x>=end)return;
  const uint32_t *pal=row->palette;
  if(!pal || !row->data) {
    unsigned i=at;
    for(;x<end;++x,i+=sign) {
      if(!(x&63))demo_poll();
      word_span_pixel(out+x,d,row_byte(row,i));
    }
    return;
  }
  at+=row->at;
  const unsigned alignment=sign<0?3u:0u;
  demo_poll();
  for(;x<end && (at&3u)!=alignment;++x,at+=sign)
    word_span_pixel(out+x,d,pal[byte_at(row->data,at)]);
  // One aligned source load per four indices; constant shifts. Avoid
  // per-pixel variable shift/address arithmetic, including in reverse.
  if(x>=end)return;
#if ST_WORD_SPANS>=3
  // Compact kernel: shade code emitted once rather than duplicated
  // four times per direction, with the common unlit path hoisted.
  const unsigned direct=d->v==256 && d->w==256 && !d->h;
  const unsigned zero_clear=!(pal[0]>>24);
  if(sign>0) {
    const uint32_t *source=row->data+(at>>2);
    for(;x+3<end;x+=4,at+=4,++source) {
      if((unsigned)(x&63)+4>=64u)demo_poll();
      uint32_t w=*source;
      if(!w && zero_clear)continue;
      #pragma GCC unroll 1
      for(unsigned k=0;k<4;++k,w>>=8) {
        uint32_t c=pal[w&255u];
        if(direct && c>=0xff000000u)out[x+k]=c&0xffffffu;
        else word_span_pixel(out+x+k,d,c);
      }
    }
  } else {
    for(;x+3<end;x+=4,at-=4) {
      if((unsigned)(x&63)+4>=64u)demo_poll();
      uint32_t w=row->data[at>>2];
      if(!w && zero_clear)continue;
      #pragma GCC unroll 1
      for(unsigned k=0;k<4;++k,w<<=8) {
        uint32_t c=pal[w>>24];
        if(direct && c>=0xff000000u)out[x+k]=c&0xffffffu;
        else word_span_pixel(out+x+k,d,c);
      }
    }
  }
#else
  if(sign>0) {
    const uint32_t *source=row->data+(at>>2);
    for(;x+3<end;x+=4,at+=4,++source) {
      if((unsigned)(x&63)+4>=64u)demo_poll();
      const uint32_t w=*source;
      if(!w && !(pal[0]>>24))continue;
      word_span_pixel(out+x,d,pal[w&255u]);
      word_span_pixel(out+x+1,d,pal[(w>>8)&255u]);
      word_span_pixel(out+x+2,d,pal[(w>>16)&255u]);
      word_span_pixel(out+x+3,d,pal[w>>24]);
    }
  } else {
    for(;x+3<end;x+=4,at-=4) {
      if((unsigned)(x&63)+4>=64u)demo_poll();
      // Derive pointer from unsigned offset instead of forming a
      // pointer before the object after a final mirrored group.
      const uint32_t w=row->data[at>>2];
      if(!w && !(pal[0]>>24))continue;
      word_span_pixel(out+x,d,pal[w>>24]);
      word_span_pixel(out+x+1,d,pal[(w>>16)&255u]);
      word_span_pixel(out+x+2,d,pal[(w>>8)&255u]);
      word_span_pixel(out+x+3,d,pal[w&255u]);
    }
  }
#endif
  for(;x<end;++x,at+=sign)
    word_span_pixel(out+x,d,pal[byte_at(row->data,at)]);
}
#endif
static void paint_texture(DemoPixel *px, const Draw *d, const Texture *q, int y0, int y1, int step) {
  FilterImage a = {0};
  __builtin_memcpy(&a, q->source, sizeof q->source);
#if DOUBLE_ART
  prepare_detail(&a); // reacquire after other draws may have evicted the crop
#endif
  for (int i=0; i<4; ++i) a.tag[i]=-1;
  int v = q->v + (y0-d->t)*q->dv;
#if DOUBLE_ART
  // Normal indexed sprites share a source row and palette across the span.
  if (!filter_mode && a.indices && !a.wrap && !a.alive && !a.mirror) {
    const uint32_t *pal=a.part ? (a.her && a.part->her ? PART_HER(a.part) : PART_PAL(a.part)) : a.art->detail_palette;
    const unsigned area=a.width*a.height;
    for (int y=y0; y<y1; y+=step,v+=step*q->dv,px+=STRIP_WIDTH) {
      int j=v>>17;
      if (j<a.min_y || (unsigned)(j-a.top)>=a.height) continue;
      unsigned row=(j-a.top)*a.width + ((v>>16)&1)*2*area;
      int u=q->u;
      for (int x=d->l; x<d->r; ++x,u+=q->du) {
        if (!(x&63)) demo_poll();
        unsigned i=(u>>17)-a.left;
        if (i>=a.width) continue;
        uint32_t c=pal[byte_at(a.indices,row+i+((u>>16)&1)*area)];
        if (c & SAMPLE_OPAQUE) px[x]=shade(px[x],c,d->v,d->h,d->w);
      }
    }
    return;
  }
#elif ST_PALETTE == 3
#if ST_FAST_SPANS && ST_STRIPS
  // Exact one-source-pixel steps: clip against cropped row bounds once,
  // including mirrored rows. Avoid a bounds check on every transparent edge.
  if(!filter_mode && !st_full && q->du==65536 && (a.art || (ST_WORD_SPANS && a.part)) && !a.wrap && !a.alive) {
    const int u0=q->u>>16, sign=a.mirror?-1:1;
    for(int y=y0;y<y1;y+=step,v+=step*q->dv,px+=W) {
      const int j=v>>16;
      if(j<a.min_y || (unsigned)j>=(unsigned)a.h)continue;
      Row row;
#if ST_WORD_SPANS
      if(a.part) {
        row=(Row){PART_DATA(a.part),(unsigned)j*a.w+(a.her&&a.part->her?(unsigned)a.w*a.h:0u),
          (unsigned)a.w,0,a.her&&a.part->her?PART_HER(a.part):PART_PAL(a.part)};
        // Part bytes use the same palette selection as part_pixel().
      } else
#endif
      row=row_of(a.art,a.frame,j);
      if(!row.wide)continue;
      const int left=a.mirror?a.w-row.from-(int)row.wide:row.from;
      const int lo=most(d->l, d->l+most(left,0)-u0);
      const int hi=least(d->r,d->l+least(left+(int)row.wide,a.w)-u0);
      int index=u0+lo-d->l-left;
      if(a.mirror)index=(int)row.wide-1-index;
#if ST_WORD_SPANS
      paint_word_span(px,d,&row,lo,hi,(unsigned)index,sign);
#else
      for(int x=lo;x<hi;++x,index+=sign) {
        if(!(x&63))demo_poll();
        const uint32_t c=row_byte(&row,index);
        if(c>>24)px[x]=shade(px[x],c,d->v,d->h,d->w);
      }
#endif
    }
    return;
  }
  // Resolve source row, body bob and tail displacement once per row,
  // rather than redoing animation math and the row cache lookup per pixel.
  if(!filter_mode && !st_full && a.art && (a.alive||a.mirror) && !a.wrap) {
    for(int y=y0;y<y1;y+=step,v+=step*q->dv,px+=W) {
      int j=v>>16,lean=0;
      if(j<a.min_y || (unsigned)j>=(unsigned)a.h)continue;
      if(a.alive) {
        const int k=j-1;
        j=k+(k<8?a.halo:k<27?a.head:k<33?a.chest:0);
        if(k>24) lean=a.swing*(a.h-1-k)/((a.h-1-24)*12000);
        if(j<0)continue;
      }
      const Row row=row_of(a.art,a.frame,j);
      if(!row.wide)continue;
      int u=q->u;
      for(int x=d->l;x<d->r;++x,u+=q->du) {
        if(!(x&31))demo_poll();
        int i=u>>16;
        if((unsigned)i>=(unsigned)a.w)continue;
        if(a.mirror)i=a.w-1-i;
        if(a.alive&&i<14)i-=lean;
        const uint32_t c=dot_of(&row,i);
        if(c>>24)px[x]=shade(px[x],c,d->v,d->h,d->w);
      }
    }
    return;
  }
#if ST_WORD_SPANS>=2
  // Exact-scale repeating crops take the same word walker as sprites.
  // Split at tile boundaries, then clip once to the nonempty row.
  if(!filter_mode && !st_full && q->du==65536 && a.art && a.wrap>0
     && !a.alive && !a.mirror && a.origin>=0 && a.origin<a.wrap) {
    const int u0=q->u>>16;
    const int l=most(d->l,d->l-u0),r=least(d->r,d->l+a.w-u0);
    if(l>=r)return;
    const int initial=(int)((unsigned)(u0+l-d->l+a.origin)%(unsigned)a.wrap);
    for(int y=y0;y<y1;y+=step,v+=step*q->dv,px+=W) {
      const int j=v>>16;
      if(j<a.min_y || (unsigned)j>=(unsigned)a.h)continue;
      const Row row=row_of(a.art,a.frame,j);
      if(!row.wide)continue;
      int x=l,src=initial;
      while(x<r) {
        const int n=least(r-x,a.wrap-src);
        const int lo=most(0,row.from-src),hi=least(n,row.from+(int)row.wide-src);
        if(lo<hi)paint_word_span(px,d,&row,x+lo,x+hi,(unsigned)(src+lo-row.from),1);
        x+=n;src=0;
      }
    }
    return;
  }
#endif
#endif
  // Resolve each cropped row once. At full size several adjacent panel
  // pixels can use the same source row and palette.
  if (!filter_mode && a.art && !a.alive && !a.mirror) {
    int previous=-1;
    Row line={0};
    for (int y=y0; y<y1; y+=step, v+=step*q->dv, px+=STRIP_WIDTH) {
      int j=v>>16;
      if (j<a.min_y || (unsigned)j>=(unsigned)a.h) continue;
      if (previous!=j) { line=row_of(a.art,a.frame,j); previous=j; }
      if (!line.wide) continue;
      int u=q->u, origin=a.origin;
      for (int x=d->l; x<d->r; ++x,u+=q->du) {
        if (!(x&63)) demo_poll();
        int i=u>>16;
        if ((unsigned)i>=(unsigned)a.w) continue;
        if (a.wrap) {
          while (i+origin>=a.wrap) origin-=a.wrap;
          i+=origin;
        }
        uint32_t c=dot_of(&line,i);
        if (c>>24) px[x]=shade(px[x],c,d->v,d->h,d->w);
      }
    }
    return;
  }
#endif
  for (int y=y0; y<y1; y+=step, v+=step*q->dv, px+=STRIP_WIDTH) {
    int u=q->u;
    for (int x=d->l; x<d->r; ++x, u+=q->du) {
      if (!(x&31)) demo_poll();
#if CAMERA_STRIPS
      if (filter_mode) {
        // Sample the original texture at the panel-pixel footprint, never
        // filter a scaled intermediate canvas. AA integrates four taps.
        FilterSum sum={0};
        unsigned samples=filter_mode&FILTER_AA ? 4u : 1u;
        if (samples==4) {
          const int ox=q->du/4, oy=q->dv/4;
          filtered_sample(&a,&sum,u-ox,v-oy,d->v,d->h,filter_mode);
          filtered_sample(&a,&sum,u+ox,v-oy,d->v,d->h,filter_mode);
          filtered_sample(&a,&sum,u-ox,v+oy,d->v,d->h,filter_mode);
          filtered_sample(&a,&sum,u+ox,v+oy,d->v,d->h,filter_mode);
        } else filtered_sample(&a,&sum,u,v,d->v,d->h,filter_mode);
        if (sum.coverage) px[x]=filter_finish(sum,px[x],(unsigned)d->w,samples);
        continue;
      }
#endif
      uint32_t c=sampled_dot(&a,u>>16,v>>16);
      if (c & SAMPLE_OPAQUE) px[x]=shade(px[x],c,d->v,d->h,d->w);
    }
  }
}
static void render_commands(DemoPixel *px,int first,int count,unsigned start,unsigned limit,int saved) {
  // Single-row transition reads can come from either source parity.
  const int packed=count>1 && strip_field>=0;
  const int step=1+packed;
  for (unsigned at=start;at<limit;) {
    Draw d;
#if CAMERA_STRIPS
    const int scale=at<(saved?saved_theatre_end:theatre_end) ? (saved?saved_theatre_scale:theatre_scale) : 256;
#endif
#if CAMERA_STRIPS
    plan_read(&d,at,sizeof d,saved);
#else
    (void)saved;
    __builtin_memcpy(&d, commands+at, sizeof d);
#endif
    at += sizeof d;
#if CAMERA_STRIPS
    const int orig_l=d.l,orig_t=d.t,screen=d.kind>>8;
    d.kind&=255;
    if (scale!=256) {d.l=theatre_x(d.l,scale);d.r=theatre_x(d.r,scale);d.t=theatre_y(d.t,scale);d.b=theatre_y(d.b,scale);}
#endif
#if ST_STRIPS
    d.l=most(0,d.l);d.r=least(STRIP_WIDTH,d.r);
#endif
    const int top=most(first,d.t), y1=least(first+count*step,d.b);
    const int y0=top+((top-first)&packed);
    if (d.kind==POINTS) {
      const unsigned end=at+d.v;
      for (;at<end;at+=4) {
#if CAMERA_STRIPS
        const int i=plan_byte(at,saved),j=plan_byte(at+1,saved),light=plan_byte(at+2,saved);
#else
        const int i=commands[at], j=commands[at+1], light=commands[at+2];
#endif
        if (!(at&255)) demo_poll();
#if CAMERA_STRIPS
        const int begin=most(first,theatre_y(edge_y(j),scale));
        for (int y=begin+((begin-first)&packed); y<least(y1,theatre_y(edge_y(j+1),scale)); y+=step)
          for (int x=theatre_x(edge_x(i),scale);x<theatre_x(edge_x(i+1),scale);++x) {
#else
        const int begin=most(first,edge_y(j));
        for (int y=begin+((begin-first)&packed); y<least(y1,edge_y(j+1)); y+=step)
          for (int x=edge_x(i); x<edge_x(i+1); ++x) {
#endif
#if ST_STRIPS
            if ((unsigned)x>=(unsigned)STRIP_WIDTH) continue;
#endif
            DemoPixel *p=px+STRIP_WIDTH*((y-first)>>packed)+x;
#else
  if ((c>>24)==255 && !white && opacity==256 && (unsigned)light<=256) {
    if (light==256) return c&0xffffff;
    return ((((c&0xff00ff)*light)>>8)&0xff00ff) | ((((c&0xff00)*light)>>8)&0xff00);
  }
  return rgb888_paint(old,c,light,white,opacity);
}
#if ILI_EXTENDED
static int margin_sample_v(const FilterImage *a,int v,int mode){
  if(!mode)return v;
  if(mode==1)return 32768; // sky color field: never duplicate the moon
  int rows=least(a->h*2,16),pos=(int)wrap_signed_word(v>>16,(unsigned)(2*rows));
  int row=pos<rows?pos:2*rows-1-pos;
  if(mode==2)row=a->h*2-1-row;
  return row*65536+32768;
}
#endif
#if ILI_FAST_SPANS && ILI_PAIR_SPANS
// A source address is relative to a mapped/IRAM crop, or physical for
// an uncached crop. All reads remain aligned 32-bit loads.
static inline uint32_t phase_word(const uint32_t *indices,unsigned address,unsigned slot) {
  return indices ? indices[address>>2] : art_flash_slot(address,slot);
}
static inline unsigned phase_byte(const uint32_t *indices,unsigned address,unsigned slot) {
  return (phase_word(indices,address,slot)>>(8*(address&3)))&255u;
}
static inline void phase_pixel(DemoPixel *out,unsigned index,const uint32_t *pal,const Draw *d) {
  const uint32_t c=pal[index];
  if(c>>24)*out=shade(*out,c,d->v,d->h,d->w);
}
static inline void phase_pair(DemoPixel *out,unsigned ia,unsigned ib,const uint32_t *pal,const Draw *d) {
  const uint32_t a=pal[ia], b=pal[ib];
  // Both opaque pixels share the lighting and opacity checks.
  if((a&b)>=0xff000000u && !d->h && d->w==256 && (unsigned)d->v<=256) {
    if(d->v==256) {out[0]=a&0xffffffu;out[1]=b&0xffffffu;}
    else {out[0]=rgb888_scale(a,d->v);out[1]=rgb888_scale(b,d->v);}
  } else {
    if(a>>24)out[0]=shade(out[0],a,d->v,d->h,d->w);
    if(b>>24)out[1]=shade(out[1],b,d->v,d->h,d->w);
  }
}
#if ILI_PAIR_SPANS==4
// Return four consecutive mapped indices. A misaligned group spans
// exactly two words; both reads contain at least one requested byte.
static inline uint32_t index_window4(const uint32_t *indices,unsigned at) {
  const unsigned shift=(at&3u)*8u;
  const uint32_t *p=indices+(at>>2);
  const uint32_t w=*p;
  return shift?(w>>shift)|(p[1]<<(32-shift)):w;
}
#endif
static inline void pair_poll(int x,unsigned count) {
  // Same maximum 64-pixel interval apart from at most one group of eight.
  if(!(x&63) || (unsigned)(x&63)+count>64u)demo_poll();
}
// Native 1:1 doubled coordinates: two adjacent output pixels share
// the source x. Clip and handle a leading odd subpixel independently,
// then advance the two source streams by one texel per output pair.
static __attribute__((noinline)) void paint_phase_span(DemoPixel *px,const Draw *d,const FilterImage *a,
    const uint32_t *pal,unsigned row,unsigned area,unsigned ph_y,int x,int hi,int i) {
  if(x>=hi)return;
  const unsigned first=!!a->mirror, other=first^1u;
  const int sign=first?-1:1;
  const uint32_t *indices=a->indices;
  const unsigned base=indices?0:a->base;
  if(((unsigned)i&1u)!=first) {
    pair_poll(x,1);
    unsigned phase=(unsigned)i&1u,addr=base+row+((unsigned)i>>1)+phase*area;
    phase_pixel(px+x,phase_byte(indices,addr,ph_y+phase),pal,d);
    ++x;i+=sign;
  }
  if(x>=hi)return;
  unsigned u=base+row+((unsigned)i>>1)+first*area;
  unsigned v=base+row+((unsigned)i>>1)+other*area;
  const unsigned slot0=ph_y+first,slot1=ph_y+other;
#if ILI_PAIR_SPANS==4
  // Mapped sprites have no transient external-read failure. A compact
  // four-pair loop works even when the two phase rows are misaligned
  // relative to one another. Leave panoramas on the tuned pair path.
  if(indices && !a->wrap) {
    if(first) {
      while(x+7<hi) {
        pair_poll(x,8);
        uint32_t w0=index_window4(indices,u-3u),w1=index_window4(indices,v-3u);
        #pragma GCC unroll 1
        for(unsigned k=0;k<4;++k,w0<<=8,w1<<=8)
          phase_pair(px+x+2*k,w0>>24,w1>>24,pal,d);
        x+=8;u-=4;v-=4;
      }
    } else {
      while(x+7<hi) {
        pair_poll(x,8);
        uint32_t w0=index_window4(indices,u),w1=index_window4(indices,v);
        #pragma GCC unroll 1
        for(unsigned k=0;k<4;++k,w0>>=8,w1>>=8)
          phase_pair(px+x+2*k,w0&255u,w1&255u,pal,d);
        x+=8;u+=4;v+=4;
      }
    }
  }
#endif
#if ILI_PAIR_SPANS==2 || ILI_PAIR_SPANS==3
  // If the streams have matching alignment, a pair of words contains
  // eight native output pixels. Consume four independent indices from
  // each loaded word. Unequal alignment stays on the paired byte path.
  const unsigned align=first?3u:0u;
  if(!((u^v)&3u) && (ILI_PAIR_SPANS==2 || !a->wrap)) {
    while(x+1<hi && (u&3u)!=align) {
      pair_poll(x,2);
      const unsigned ia=phase_byte(indices,u,slot0),ib=phase_byte(indices,v,slot1);
      phase_pair(px+x,ia,ib,pal,d);
      x+=2;u+=sign;v+=sign;
    }
    while(x+7<hi) {
      pair_poll(x,8);
      uint32_t w0=phase_word(indices,u,slot0),w1=phase_word(indices,v,slot1);
      // External zero may mean a transient failed cache fill. Preserve
      // the original retry-per-texel behavior, beginning with this pair.
      if(!indices && (!w0||!w1)) {
        const unsigned off=8*(u&3u);
        phase_pair(px+x,(w0>>off)&255u,(w1>>off)&255u,pal,d);
        x+=2;u+=sign;v+=sign;
        for(unsigned k=1;k<4;++k) {
          const unsigned ia=phase_byte(indices,u,slot0),ib=phase_byte(indices,v,slot1);
          phase_pair(px+x,ia,ib,pal,d);
          x+=2;u+=sign;v+=sign;
        }
        continue;
      }
#if ILI_PAIR_SPANS==2
      // Preserve the existing group-everywhere experimental setting.
      if(first){w0=__builtin_bswap32(w0);w1=__builtin_bswap32(w1);}
      for(unsigned k=0;k<4;++k) {
        phase_pair(px+x,w0&255u,w1&255u,pal,d);
        w0>>=8;w1>>=8;x+=2;
      }
      u+=4*sign;v+=4*sign;
#else
      if(first) {
        phase_pair(px+x,w0>>24,w1>>24,pal,d);
        phase_pair(px+x+2,(w0>>16)&255u,(w1>>16)&255u,pal,d);
        phase_pair(px+x+4,(w0>>8)&255u,(w1>>8)&255u,pal,d);
        phase_pair(px+x+6,w0&255u,w1&255u,pal,d);
      } else {
        phase_pair(px+x,w0&255u,w1&255u,pal,d);
        phase_pair(px+x+2,(w0>>8)&255u,(w1>>8)&255u,pal,d);
        phase_pair(px+x+4,(w0>>16)&255u,(w1>>16)&255u,pal,d);
        phase_pair(px+x+6,w0>>24,w1>>24,pal,d);
      }
      x+=8;u+=4*sign;v+=4*sign;
#endif
    }
  }
#endif
  // Keep the mapped decision outside the remaining pair loop.
  if(indices) {
    while(x+1<hi) {
      pair_poll(x,2);
      phase_pair(px+x,byte_at(indices,u),byte_at(indices,v),pal,d);
      x+=2;u+=sign;v+=sign;
    }
  } else {
    while(x+1<hi) {
      pair_poll(x,2);
      const unsigned ia=phase_byte(0,u,slot0),ib=phase_byte(0,v,slot1);
      phase_pair(px+x,ia,ib,pal,d);
      x+=2;u+=sign;v+=sign;
    }
  }
  if(x<hi) {
    pair_poll(x,1);
    phase_pixel(px+x,phase_byte(indices,u,slot0),pal,d);
  }
}
#if ILI_WRAP_SPANS && ST_PALETTE==3
// Repeating panorama: handle each whole tile span independently. At exact
// native scale use the same two horizontal phase streams as cropped art.
// For scaled scenery advance monotonically through the wrap, avoiding a
// division and the generic sampled_dot setup on every output pixel.
static __attribute__((noinline)) int paint_wrap_texture(DemoPixel *px,const Draw *d,const Texture *q,
    const FilterImage *a,int y0,int y1,int step,int v) {
  if(filter_mode || a->wrap<=0 || a->origin<0 || a->origin>=a->wrap || a->mirror || a->alive ||
     q->du<=0 || !(a->indices || (a->base && !(a->base>>31))) || !a->art || !a->art->detail_palette)
    return 0;
  const uint32_t *pal=a->art->detail_palette;
  const unsigned area=a->width*a->height;
  const int u0=q->u>>16;
  const int exact=q->du==65536;
  const int l=most(d->l,d->l-u0),r=least(d->r,d->l+2*a->w-u0);
  if(exact && l>=r)return 1;
  // Compute the initial wrapped doubled coordinate at most once per draw.
  const int initial=exact?(int)((unsigned)(u0+l-d->l+2*a->origin)%(unsigned)(2*a->wrap)):0;
  for(int y=y0;y<y1;y+=step,v+=q->dv*step,px+=STRIP_WIDTH) {
#if ILI_EXTENDED
    const int vv=margin_sample_v(a,v,d->extra);
#else
    const int vv=v;
#endif
    const int j=vv>>17;
    if(j<a->min_y || (unsigned)j>=(unsigned)a->h || (unsigned)(j-a->top)>=a->height)continue;
    const unsigned ph_y=((vv>>16)&1)*2, row=(j-a->top)*a->width+ph_y*area;
    if(exact) {
      int x=l,src=initial;
      while(x<r) {
        const int n=least(r-x,2*a->wrap-src);
        const int lo=most(0,2*(int)a->left-src),hi=least(n,2*(int)(a->left+a->width)-src);
        if(lo<hi)paint_phase_span(px,d,a,pal,row,area,ph_y,x+lo,x+hi,src+lo-2*(int)a->left);
        x+=n;src=0;
      }
    } else {
      int origin=a->origin,u=q->u;
      const uint32_t *indices=a->indices;const unsigned base=indices?0:a->base;
      for(int x=d->l;x<d->r;++x,u+=q->du) {
        if(!(x&63))demo_poll();
        const int ix=u>>17;
        if((unsigned)ix>=(unsigned)a->w)continue;
        while(ix+origin>=a->wrap)origin-=a->wrap;
        const unsigned at=(unsigned)(ix+origin-a->left);
        if(at>=a->width)continue;
        const unsigned phase=(u>>16)&1;
        const unsigned address=base+row+at+phase*area;
        phase_pixel(px+x,phase_byte(indices,address,ph_y+phase),pal,d);
      }
    }
  }
  return 1;
}
#endif
#endif
static void paint_texture(DemoPixel *px, const Draw *d, const Texture *q, int y0, int y1, int step) {
  FilterImage a = {0};
  __builtin_memcpy(&a, q->source, sizeof q->source);
  prepare_detail(&a); // reacquire after other draws may have evicted the crop
  for (int i=0; i<4; ++i) a.tag[i]=-1;
  int v = q->v + (y0-d->t)*q->dv;
#if ILI_EXTENDED
  if(d->extra==1){
    // Average source top-edge palette samples, preserving alpha. The
    // adjacent panel row is exact; farther rows approach the sky color.
    unsigned r=0,g=0,b=0,alpha=0;
    for(unsigned k=0;k<16;++k){uint32_t c=sampled_dot(&a,(int)((2u*k+1u)*a.w/16),0);r+=(c>>16)&255;g+=(c>>8)&255;b+=c&255;alpha+=c>>24;}
    unsigned avg=(alpha/16<<24)|(r/16<<16)|(g/16<<8)|b/16;
    for(int y=y0;y<y1;y+=step,px+=STRIP_WIDTH){
      int f=least(256,most(0,(d->b-y-1)*8));int u=q->u;
      for(int x=d->l;x<d->r;++x,u+=q->du){if(!(x&63))demo_poll();uint32_t c=sampled_dot(&a,u>>16,0);unsigned ca=c>>24, aa=avg>>24;
        uint32_t rgb=PIX_MIX(c&0xffffff,avg&0xffffff,f,256);uint32_t rgba=rgb|(((ca*(256-f)+aa*f)>>8)<<24);
        if(rgba>>24)px[x]=shade(px[x],rgba,d->v,d->h,d->w);
      }
    }return;
  }
#endif
#if ILI_FAST_SPANS
#if ILI_PAIR_SPANS && ILI_WRAP_SPANS && ST_PALETTE==3
  if(a.wrap && paint_wrap_texture(px,d,q,&a,y0,y1,step,v))return;
#endif
  // Hoist crop/phase, mirror and body motion into one row setup. Native
  // sample coordinates address the original four independent detail phases.
  // Cached/mapped palette data are aligned words, not byte-addressable IRAM.
  // Unmapped, uncached crops use the same four flash cache lines, with the
  // phase row and crop offset already resolved outside the inner sampler.
  // Ordinary scaled cached spans retain the original simpler row path.
  if(!filter_mode && !a.wrap && (a.indices || (a.base && !(a.base>>31))) && (!a.indices || q->du==65536 || a.alive || a.mirror)) {
    const uint32_t *pal=a.part ? (a.her && a.part->her ? PART_HER(a.part) : PART_PAL(a.part)) : a.art->detail_palette;
    const unsigned area=a.width*a.height;
    for(int y=y0;y<y1;y+=step,v+=q->dv*step,px+=STRIP_WIDTH) {
#if ILI_EXTENDED
      int vv=margin_sample_v(&a,v,d->extra);
#else
      int vv=v;
#endif
      int j=vv>>17,lean=0;
      if(j<a.min_y || (unsigned)j>=(unsigned)a.h)continue;
      if(a.alive) {
        const int k=j-1;
        j=k+(k<8?a.halo:k<27?a.head:k<33?a.chest:0);
        if(k>24)lean=a.swing*(a.h-1-k)/((a.h-1-24)*12000);
        if(j<0)continue;
      }
      if((unsigned)(j-a.top)>=a.height)continue;
      unsigned ph_y=((vv>>16)&1)*2, row=(j-a.top)*a.width+ph_y*area;
      // Exact native spans can clip the crop once and walk consecutive
      // doubled texels, including the phase reversal for mirrored sprites.
      if(!a.alive && q->du==65536) {
        const int u0=q->u>>16, sign=a.mirror?-1:1;
        const int left=a.mirror ? 2*(a.w-(int)a.left-(int)a.width) : 2*(int)a.left;
        const int lo=most(d->l,d->l+most(0,left)-u0);
        const int hi=least(d->r,d->l+least(2*a.w,left+2*(int)a.width)-u0);
        int i=u0+lo-d->l-left;
        if(a.mirror)i=2*(int)a.width-1-i;
#if ILI_PAIR_SPANS && ST_PALETTE==3
        if(pal && hi-lo>=2)
          paint_phase_span(px,d,&a,pal,row,area,ph_y,lo,hi,i);
        else
#endif
        for(int x=lo;x<hi;++x,i+=sign) {
          if(!(x&63))demo_poll();
          const unsigned index=row+(i>>1)+(i&1)*area;
          unsigned texel;
          if(a.indices)texel=byte_at(a.indices,index);
          else {const unsigned address=a.base+index;texel=(art_flash_slot(address,ph_y+(i&1))>>(8*(address&3)))&255;}
          const uint32_t c=color_texel(texel,pal);
          if(c>>24)px[x]=shade(px[x],c,d->v,d->h,d->w);
        }
      }else {
        int u=q->u;
        for(int x=d->l;x<d->r;++x,u+=q->du) {
          if(!(x&63))demo_poll();
          int i=u>>17;
          if((unsigned)i>=(unsigned)a.w)continue;
          const unsigned phase=((u>>16)&1)^!!a.mirror;
          if(a.mirror)i=a.w-1-i;
          if(a.alive&&i<14)i-=lean;
          if(i<0||(unsigned)(i-a.left)>=a.width)continue;
          const unsigned index=row+(i-a.left)+phase*area;
          unsigned texel;
          if(a.indices)texel=byte_at(a.indices,index);
          else {const unsigned address=a.base+index;texel=(art_flash_slot(address,ph_y+phase)>>(8*(address&3)))&255;}
          const uint32_t c=color_texel(texel,pal);
          if(c>>24)px[x]=shade(px[x],c,d->v,d->h,d->w);
        }
      }
    }
    return;
  }
#endif
  // Normal indexed sprites share a source row and palette across the span.
  if (!filter_mode && a.indices && !a.wrap && !a.alive && !a.mirror) {
    const uint32_t *pal=a.part ? (a.her && a.part->her ? PART_HER(a.part) : PART_PAL(a.part)) : a.art->detail_palette;
    const unsigned area=a.width*a.height;
    for (int y=y0; y<y1; y+=step,v+=q->dv*step,px+=STRIP_WIDTH) {
#if ILI_EXTENDED
      int vv=margin_sample_v(&a,v,d->extra);
#else
      int vv=v;
#endif
      int j=vv>>17;
      if (j<a.min_y || (unsigned)(j-a.top)>=a.height) continue;
      unsigned row=(j-a.top)*a.width + ((vv>>16)&1)*2*area;
      int u=q->u;
      for (int x=d->l; x<d->r; ++x,u+=q->du) {
        if (!(x&63)) demo_poll();
        unsigned i=(u>>17)-a.left;
        if (i>=a.width) continue;
        uint32_t c=pal[byte_at(a.indices,row+i+((u>>16)&1)*area)];
        if (c>>24) px[x]=shade(px[x],c,d->v,d->h,d->w);
      }
    }
    return;
  }
  for (int y=y0; y<y1; y+=step, v+=q->dv*step, px+=STRIP_WIDTH) {
#if ILI_EXTENDED
    int vv=margin_sample_v(&a,v,d->extra);
#else
    int vv=v;
#endif
    int u=q->u;
    for (int x=d->l; x<d->r; ++x, u+=q->du) {
      if (!(x&31)) demo_poll();
#if ILI_FULLSCREEN
      if (filter_mode) {
        // Sample the original texture at the panel-pixel footprint, never
        // filter a scaled intermediate canvas. AA integrates four taps.
        FilterSum sum={0};
        unsigned samples=filter_mode&FILTER_AA ? 4u : 1u;
        if (samples==4) {
          const int ox=q->du/4, oy=q->dv/4;
          filtered_sample(&a,&sum,u-ox,vv-oy,d->v,d->h,filter_mode);
          filtered_sample(&a,&sum,u+ox,vv-oy,d->v,d->h,filter_mode);
          filtered_sample(&a,&sum,u-ox,vv+oy,d->v,d->h,filter_mode);
          filtered_sample(&a,&sum,u+ox,vv+oy,d->v,d->h,filter_mode);
        } else filtered_sample(&a,&sum,u,vv,d->v,d->h,filter_mode);
        if (sum.coverage) px[x]=filter_finish(sum,px[x],(unsigned)d->w,samples);
        continue;
      }
#endif
      uint32_t c=sampled_dot(&a,u>>16,vv>>16);
      if (c>>24) px[x]=shade(px[x],c,d->v,d->h,d->w);
    }
  }
}
#if ILI_EXTENDED
static int32_t mound(int32_t x);
static int floor_div(int a,int b){return floor_div_word(a,(unsigned)b);}
static void record_ground_extended(int way,int y,int light){
  Draw d={EXT_GROUND,eye.x,eye.y,eye.size,way,y,light,0,0};append_draw(&d,0);
}
static void record_mist_extended(int time,int thick){Draw d={EXT_MIST,0,0,0,0,time,thick,0,0};append_draw(&d,0);}
static void paint_extended(DemoPixel *px,const Draw *d,int first,int count,int scale){
  const int center=160;
  // The authored effect grid has 160 columns at 2x. Cache each native
  // logical texel once per source row; never recompute ground/noise for
  // all four panel pixels that share it. The cache is a single 640B row.
  uint32_t cache[EXT_XMAX-EXT_XMIN];int cached_y=-99999;
  for(int j=0;j<count;++j){
    int sy=scale==256 ? first+j : theatre_source_y(first+j,scale);
    int ay=floor_div(sy-EXT_Y0,2);
    if(sy<0||sy>=240)continue;
    if(ay!=cached_y){
      int last=-9999;Row row={0};
      int wy=d->kind==EXT_GROUND ? floor_div(ay*256+128-d->t,d->r) : 0;
      for(int ax=EXT_XMIN;ax<EXT_XMAX;++ax){
        if(!(ax&31))demo_poll();unsigned i=ax-EXT_XMIN;cache[i]=0;
        if(d->kind==EXT_GROUND){
          int wx=d->b+floor_div(ax*256+128-d->l,d->r);
          int h=(int)ART(ground)->h,deep=wy-d->v+mound(wx);
          if(deep<0)continue;
          if(deep>=h&&ay>=H){int n=least(h,8),p=(int)((unsigned)(deep-h)%(unsigned)(2*n));deep=h-1-(p<n?p:2*n-1-p);}
          else deep=least(deep,h-1);
          if(deep!=last){row=row_of(ART(ground),0,deep);last=deep;}
          int w=ART(ground)->w,across=(int)wrap_signed_word(wx+344*4+200,(unsigned)w);
          cache[i]=dot_of(&row,across);
        }else{
          unsigned t=d->v;int wave=sn(t+(unsigned)ay*30u)>>7;
          int m=most(0,60+ay*4+((sn((unsigned)(ax*9+wave)+t)+sn((unsigned)(ax*5+ay*22)-t*2u))>>9))*d->w>>8;
          cache[i]=least(m,240);
        }
      }
      cached_y=ay;
    }
    for(int x=0;x<320;++x){
      if(!(x&63))demo_poll();
      int sx=scale==256 ? x : center+(x-center)*256/scale;
      if(sx<0||sx>=320)continue;
      unsigned i=(unsigned)(sx/2);uint32_t c=cache[i];DemoPixel *out=px+j*320+x;
      if(d->kind==EXT_GROUND){if(c>15u)dab(out,c,d->w*(256-most(0,ay-H)*3)/256);}
      else *out=PIX_MIX_GRAY(*out,165,c,256);
    }
  }
}
#endif
static void render_commands(DemoPixel *px,int first,int count,unsigned start,unsigned limit,int saved,int step) {
  // Progressive rows use step 1; alternating fields use step 2.
  // A power-of-two stride needs neither remainder nor division.
  const unsigned row_shift=(unsigned)(step==2),row_mask=(1u<<row_shift)-1u;
  for (unsigned at=start;at<limit;) {
    Draw d;
#if ILI_FULLSCREEN
    const int scale=at<(saved?saved_theatre_end:theatre_end) ? (saved?saved_theatre_scale:theatre_scale) : 256;
#endif
#if ILI_FULLSCREEN
    plan_read(&d,at,sizeof d,saved);
#else
    (void)saved;
    __builtin_memcpy(&d, commands+at, sizeof d);
#endif
    at += sizeof d;
#if ILI_FULLSCREEN
    const int orig_l=d.l,orig_t=d.t,screen=d.kind>>8; (void)screen;
    d.kind&=255;
#if ILI_EXTENDED
    if(d.kind==EXT_GROUND||d.kind==EXT_MIST){paint_extended(px,&d,first,count,scale);continue;}
#endif
    if (scale!=256) {d.l=theatre_x(d.l,scale);d.r=theatre_x(d.r,scale);d.t=theatre_y(d.t,scale);d.b=theatre_y(d.b,scale);}
#endif
    const int begin=most(first,d.t);
    const int y0=begin+(int)((0u-(unsigned)(begin-first))&row_mask), y1=least(first+count*step,d.b);
    if (d.kind==POINTS) {
      const unsigned end=at+d.v;
      for (;at<end;at+=4) {
#if ILI_FULLSCREEN
        const int i=plan_byte(at,saved),j=plan_byte(at+1,saved),light=plan_byte(at+2,saved);
#else
        const int i=commands[at], j=commands[at+1], light=commands[at+2];
#endif
        if (!(at&255)) demo_poll();
#if ILI_FULLSCREEN
        const int point_begin=most(first,theatre_y(edge_y(j),scale));
        for (int y=point_begin+(int)((0u-(unsigned)(point_begin-first))&row_mask); y<least(y1,theatre_y(edge_y(j+1),scale)); y+=step)
          for (int x=theatre_x(edge_x(i),scale);x<theatre_x(edge_x(i+1),scale);++x) {
#else
        const int point_begin=most(first,edge_y(j));
        for (int y=point_begin+(int)((0u-(unsigned)(point_begin-first))&row_mask); y<least(y1,edge_y(j+1)); y+=step)
          for (int x=edge_x(i); x<edge_x(i+1); ++x) {
#endif
            DemoPixel *p=px+STRIP_WIDTH*((unsigned)(y-first)>>row_shift)+x;
#endif
            *p=PIX_ADD(*p,light);
          }
      }
      continue;
    }
    if (d.kind==IMAGE) {
      if (y0<y1) {
        Texture q;
#if TLFS_FIELD_RENDERER
#if CAMERA_STRIPS
        plan_read(&q,at,sizeof q,saved);
        if (scale!=256) {
          const int cx=camera_center(), cy=STRIP_HEIGHT;
          q.u+=(int64_t)((2*d.l+1-2*cx)*256-(2*orig_l+1-2*cx)*scale)*q.du/(2*scale);
          q.v+=(int64_t)((2*d.t+1-2*cy)*256-(2*orig_t+1-2*cy)*scale)*q.dv/(2*scale);
          q.du=(int64_t)q.du*256/scale;
          q.dv=(int64_t)q.dv*256/scale;
        }
#else
        __builtin_memcpy(&q,commands+at,sizeof q);
#endif
        paint_texture(px+STRIP_WIDTH*((y0-first)>>packed),&d,&q,y0,y1,step);
#else
#if ILI_FULLSCREEN
        plan_read(&q,at,sizeof q,saved);
        if (scale!=256) {
          const int cx=ILI_EXACT?STRIP_WIDTH/2:(64-ILI_VIEW_X)*5, cy=ILI_EXACT?VIEW_Y+2*H:STRIP_HEIGHT;
          q.u+=(int64_t)((2*d.l+1-2*cx)*256-(2*orig_l+1-2*cx)*scale)*q.du/(2*scale);
          q.v+=(int64_t)((2*d.t+1-2*cy)*256-(2*orig_t+1-2*cy)*scale)*q.dv/(2*scale);
          q.du=(int64_t)q.du*256/scale;
          q.dv=(int64_t)q.dv*256/scale;
        }
#else
        __builtin_memcpy(&q,commands+at,sizeof q);
#endif
        paint_texture(px+STRIP_WIDTH*((unsigned)(y0-first)>>row_shift),&d,&q,y0,y1,step);
#endif
      }
      at += sizeof(Texture);
      continue;
    }
    for (int y=y0; y<y1; y+=step) {
      demo_poll();
#if TLFS_FIELD_RENDERER
      DemoPixel *out=px+STRIP_WIDTH*((y-first)>>packed);
#if CAMERA_STRIPS
#if ST_STRIPS
      const int j=screen && st_full ? ((y-screen+1)*4+2)/5 : most(0,least(H-1,world_y(theatre_source_y(y,scale))));
#else
      const int j=screen ? ((y-screen+1)*2+1)/5 : most(0,least(H-1,world_y(theatre_source_y(y,scale))));
#endif
#else
      const int j=(y*2+1)/5;
#endif
      if (d.kind>=GROUND_MAP) {
        const uint8_t *src=saved ? 0 : plane(d.w)+W*j;
        const uint32_t *const ground_pal=d.kind==GROUND_MAP ? ART_PAL(ART(ground)) : 0;
#if ST_FAST_SPANS && ST_STRIPS
        if(!st_full && scale==256) {
          for(int i=0;i<W;++i) {
            if(!(i&15))demo_poll();
            const unsigned value=saved?saved_byte(saved_used+d.w*W*H+W*j+i):src[i];
            if(!value)continue;
            if(d.kind==MIST_MAP)out[i]=PIX_MIX_GRAY(out[i],165,value,256);
            else if(d.kind==LAMP_MAP)out[i]=PIX_SCALE(out[i],256-value);
            else if(d.kind==ADD_MAP)out[i]=PIX_ADD(out[i],value);
            else out[i]=shade(out[i],color_texel(value,ground_pal),d.v,0,256);
          }
          continue;
        }
#endif
        for (int i=0;i<W;++i) {
          if (!(i&15)) demo_poll();
#if CAMERA_STRIPS
          const unsigned value=saved ? saved_byte(saved_used+d.w*W*H+W*j+i) : src[i];
#else
          const unsigned value=src[i];
#endif
          if (!value) continue;
#if CAMERA_STRIPS
          for (int x=theatre_x(edge_x(i),scale);x<theatre_x(edge_x(i+1),scale);++x) {
#else
          for (int x=edge_x(i); x<edge_x(i+1); ++x) {
#endif
#if ST_STRIPS
            if ((unsigned)x>=(unsigned)STRIP_WIDTH) continue;
#endif
            if (d.kind==MIST_MAP) out[x]=PIX_MIX_GRAY(out[x],165,value,256);
            else if (d.kind==LAMP_MAP) out[x]=PIX_SCALE(out[x],256-value);
            else if (d.kind==ADD_MAP) out[x]=PIX_ADD(out[x],value);
            else out[x]=shade(out[x],color_texel(value,ground_pal),d.v,0,256);
#else
      DemoPixel *out=px+STRIP_WIDTH*((unsigned)(y-first)>>row_shift);
#if ILI_FULLSCREEN
#if ILI_EXACT
      const int j=most(0,least(H-1,(theatre_source_y(y,scale)-VIEW_Y)/2));
#else
      const int j=screen ? ((y-screen+1)*2+1)/5 : most(0,least(H-1,theatre_source_y(y,scale)/5));
#endif
#else
      const int j=(y*2+1)/5;
#endif
      if (d.kind>=GROUND_MAP) {
        const uint8_t *src=saved ? 0 : plane(d.w)+W*j;
        const uint32_t *const ground_pal=d.kind==GROUND_MAP ? ART_PAL(ART(ground)) : 0;
#if ILI_FAST_SPANS && ILI_EXACT
        if(scale==256) {
          for(int i=0;i<W;++i) {
            if(!(i&15))demo_poll();
            const unsigned value=saved?saved_byte(saved_used+d.w*W*H+W*j+i):src[i];
            if(!value)continue;
            DemoPixel *p=out+VIEW_X+2*i;
            if(d.kind==MIST_MAP){p[0]=PIX_MIX_GRAY(p[0],165,value,256);p[1]=PIX_MIX_GRAY(p[1],165,value,256);}
            else if(d.kind==LAMP_MAP){p[0]=PIX_SCALE(p[0],256-value);p[1]=PIX_SCALE(p[1],256-value);}
            else if(d.kind==ADD_MAP){p[0]=PIX_ADD(p[0],value);p[1]=PIX_ADD(p[1],value);}
            else {const uint32_t c=ground_pal[value];p[0]=shade(p[0],c,d.v,0,256);p[1]=shade(p[1],c,d.v,0,256);}
          }
          continue;
        }
#endif
        for (int i=0;i<W;++i) {
          if (!(i&15)) demo_poll();
#if ILI_FULLSCREEN
          const unsigned value=saved ? saved_byte(saved_used+d.w*W*H+W*j+i) : src[i];
#else
          const unsigned value=src[i];
#endif
          if (!value) continue;
#if ILI_FULLSCREEN
          for (int x=theatre_x(edge_x(i),scale);x<theatre_x(edge_x(i+1),scale);++x) {
#else
          for (int x=edge_x(i); x<edge_x(i+1); ++x) {
#endif
            if (d.kind==MIST_MAP) out[x]=PIX_MIX_GRAY(out[x],165,value,256);
            else if (d.kind==LAMP_MAP) out[x]=PIX_SCALE(out[x],256-value);
            else if (d.kind==ADD_MAP) out[x]=PIX_ADD(out[x],value);
            else out[x]=shade(out[x],ground_pal[value],d.v,0,256);
#endif
          }
        }
        continue;
      }
      int color=d.v;
      if (d.kind==GRADIENT) color=PIX_GRAY(d.v+(d.w-d.v)*least(j-d.extra,d.h)/d.h);
      if (d.kind==SOLID || d.kind==GRADIENT) {
        for (int x=d.l; x<d.r; ++x) out[x]=color;
        continue;
      }
      for (int x=d.l; x<d.r; ++x) {
        if (!(x&127)) demo_poll();
        switch (d.kind) {
          case SCALE: out[x]=PIX_SCALE(out[x],d.v); break;
          case FADE: out[x]=PIX_MIX_GRAY(out[x],255,d.v,256); break;
          default: out[x]=color;
        }
      }
    }
  }
}

#if TLFS_FIELD_RENDERER
#if CAMERA_STRIPS
// Blend in the authored coordinate system, but read both layers from native
// output rows. No old 128x48 image is ever enlarged for these transitions.
static uint32_t native_mix(uint32_t a,uint32_t b,int x,int y,unsigned kind,int p) {
  const int dx=x-64, dy=y-24, round=p*p*78>>16, star=p*p*74>>16, zoom=20+(p*p>>5);
  int m=256,shine=0;
  switch(kind) {
    case TILES: {int in=p*5/8-(x>>4)*9-(y>>4)*9; m=clip((in-size_of((x&15)-8)*2-size_of((y&15)-8)*2)*64);break;}
    case IRIS: {int in=round*round-dx*dx-dy*dy;m=clip(in*128/(round+1));shine=220-size_of(in)*50/(round+1);break;}
    case PAW: {int u=32+dx*64/zoom,v=40+dy*64/zoom;int in=u>3&&u<60&&v>3&&v<60 ? byte_at(paw_tile,v*64+u) : 255;m=clip((190-in)*3);shine=in>45&&in<190?160:0;break;}
    case DISSOLVE: m=clip((p*5/4-(int)(hash(x,y)&255u))*5);break;
    case MIRRORS: {int in=p*3/2-(int)(hash(x>>3,y>>3)&255u);m=in<0?0:255;shine=in<0?0:180-in*2;break;}
    case STAR: {int third=1<<20,one=1<<20;for(unsigned k=0;k<5;++k){int in=star*16+((dx*sn(k*1024u/5u+p)+dy*cs(k*1024u/5u+p))>>10);if(in<one){third=one;one=in;}else if(in<third)third=in;}m=clip(third*16);shine=220-size_of(third)*5;break;}
    case WIPE: m=clip(-x*40);break;
    default:m=p;break;
  }
  uint32_t c=m<255?PIX_MIX(a,b,m,256):b;
  return shine>0?PIX_ADD(c,shine):c;
}
#endif
void demo_strip(DemoPixel *px,int first) {
  const int count=strip_count(first);
  first=strip_first(first);
#if CAMERA_STRIPS
  const int step=1+(strip_field>=0);
  if(saved_kind){
#if DOUBLE_ART
    transition_active=1;
#endif
    if(saved_kind==FALL || saved_kind==RISE){
      int e=smooth(saved_progress),d=project_y(e*H>>8);
      for(int j=0;j<STRIP_ROWS;++j){int y=first+j*step,src,from_old;
        if(saved_kind==FALL){from_old=y<STRIP_HEIGHT-d;src=from_old?y+d:y-STRIP_HEIGHT+d;}
        else{from_old=y>=d;src=from_old?y-d:y+STRIP_HEIGHT-d;}
        DemoPixel *o=px+STRIP_WIDTH*j;
        for(int x=0;x<STRIP_WIDTH;++x)o[x]=0;
        render_commands(o,src,1,0,from_old?saved_used:new_end,from_old);
        if(saved_kind==RISE){int mist=most(0,16-size_of(world_y(y)-world_y(d)))*(128-size_of(e-128))/9;for(int x=0;x<STRIP_WIDTH;++x)o[x]=PIX_MIX_GRAY(o[x],235,mist,256);}
      }
    }else{
      DemoPixel *previous=px+STRIP_WIDTH*STRIP_ROWS;
      for(unsigned i=0;i<STRIP_WIDTH*STRIP_ROWS;++i)px[i]=previous[i]=0;
      render_commands(previous,first,STRIP_ROWS,0,saved_used,1);
      render_commands(px,first,STRIP_ROWS,0,new_end,0);
      for(int j=0;j<STRIP_ROWS;++j){demo_poll();for(int x=0;x<STRIP_WIDTH;++x){unsigned i=j*STRIP_WIDTH+x;px[i]=native_mix(previous[i],px[i],world_x(x),world_y(first+j*step),saved_kind,saved_progress);}}
    }
    render_commands(px,first,STRIP_ROWS,new_end,used,0);
#if DOUBLE_ART
    transition_active=0;
#endif
    return;
  }
#endif
#if CAMERA_STRIPS
  if(theatre_end)for(unsigned i=0;i<STRIP_WIDTH*STRIP_ROWS;++i)px[i]=0;
#endif
  render_commands(px,first,count,0,used,0);
}
#else
#if ILI_FULLSCREEN
// Blend in the authored coordinate system, but read both layers from native
// output rows. No old 128x48 image is ever enlarged for these transitions.
static uint32_t native_mix(uint32_t a,uint32_t b,int x,int y,unsigned kind,int p) {
  const int dx=x-64, dy=y-24, round=p*p*78>>16, star=p*p*74>>16, zoom=20+(p*p>>5);
  int m=256,shine=0;
  switch(kind) {
    case TILES: {int in=p*5/8-(x>>4)*9-(y>>4)*9; m=clip((in-size_of((x&15)-8)*2-size_of((y&15)-8)*2)*64);break;}
    case IRIS: {int in=round*round-dx*dx-dy*dy;m=clip(in*128/(round+1));shine=220-size_of(in)*50/(round+1);break;}
    case PAW: {int u=32+dx*64/zoom,v=40+dy*64/zoom;int in=u>3&&u<60&&v>3&&v<60 ? byte_at(paw_tile,v*64+u) : 255;m=clip((190-in)*3);shine=in>45&&in<190?160:0;break;}
    case DISSOLVE: m=clip((p*5/4-(int)(hash(x,y)&255u))*5);break;
    case MIRRORS: {int in=p*3/2-(int)(hash(x>>3,y>>3)&255u);m=in<0?0:255;shine=in<0?0:180-in*2;break;}
    case STAR: {int third=1<<20,one=1<<20;for(unsigned k=0;k<5;++k){int in=star*16+((dx*sn(k*1024u/5u+p)+dy*cs(k*1024u/5u+p))>>10);if(in<one){third=one;one=in;}else if(in<third)third=in;}m=clip(third*16);shine=220-size_of(third)*5;break;}
    case WIPE: m=clip(-x*40);break;
    default:m=p;break;
  }
  uint32_t c=m<255?PIX_MIX(a,b,m,256):b;
  return shine>0?PIX_ADD(c,shine):c;
}
#endif
static void strip_rows(DemoPixel *px,int first,int step) {
#if ILI_FULLSCREEN
  if(saved_kind){
    transition_active=1;
    if(saved_kind==FALL || saved_kind==RISE){
      int e=smooth(saved_progress),d=ILI_EXACT ? e*STRIP_HEIGHT/256 : (e*H>>8)*5;
      for(int j=0;j<STRIP_ROWS;++j){int y=first+j*step,src,from_old;
        if(saved_kind==FALL){from_old=y<STRIP_HEIGHT-d;src=from_old?y+d:y-STRIP_HEIGHT+d;}
        else{from_old=y>=d;src=from_old?y-d:y+STRIP_HEIGHT-d;}
        DemoPixel *o=px+STRIP_WIDTH*j;
        for(int x=0;x<STRIP_WIDTH;++x)o[x]=0;
        render_commands(o,src,1,0,from_old?saved_used:new_end,from_old,1);
        if(saved_kind==RISE){int unit=ILI_STAGE?2:5;int mist=most(0,16-size_of(y/unit-d/unit))*(128-size_of(e-128))/9;for(int x=0;x<STRIP_WIDTH;++x)o[x]=PIX_MIX_GRAY(o[x],235,mist,256);}
      }
    }else{
      DemoPixel *previous=px+STRIP_WIDTH*STRIP_ROWS;
#if ILI_STAGE
      // One packed 256x8 output plus one scratch row fits the existing arena.
      for(unsigned i=0;i<STRIP_WIDTH*STRIP_ROWS;++i)px[i]=0;
      render_commands(px,first,STRIP_ROWS,0,new_end,0,step);
      for(int j=0;j<STRIP_ROWS;++j){
        const int y=first+j*step;
        for(int x=0;x<STRIP_WIDTH;++x)previous[x]=0;
        render_commands(previous,y,1,0,saved_used,1,1);
        demo_poll();for(int x=0;x<STRIP_WIDTH;++x){unsigned i=j*STRIP_WIDTH+x;px[i]=native_mix(previous[x],px[i],x/2,y/2,saved_kind,saved_progress);}
      }
#else
      for(unsigned i=0;i<STRIP_WIDTH*STRIP_ROWS;++i)px[i]=previous[i]=0;
      render_commands(previous,first,STRIP_ROWS,0,saved_used,1,step);
      render_commands(px,first,STRIP_ROWS,0,new_end,0,step);
      for(int j=0;j<STRIP_ROWS;++j){demo_poll();for(int x=0;x<STRIP_WIDTH;++x){unsigned i=j*STRIP_WIDTH+x;px[i]=native_mix(previous[i],px[i],ILI_EXTENDED?(x-EXT_X0)/2:x/5+ILI_VIEW_X,ILI_EXTENDED?(first+j-EXT_Y0)/2:(first+j)/5,saved_kind,saved_progress);}}
#endif
    }
    render_commands(px,first,STRIP_ROWS,new_end,used,0,step);
    transition_active=0;
    return;
  }
#endif
#if ILI_FULLSCREEN
  if(theatre_end)for(unsigned i=0;i<STRIP_WIDTH*STRIP_ROWS;++i)px[i]=0;
#endif
  render_commands(px,first,STRIP_ROWS,0,used,0,step);
}
void demo_strip(DemoPixel *px,int first){strip_rows(px,first,1);}
#if ILI_STAGE
_Static_assert(STRIP_WIDTH*(STRIP_ROWS+1)<=320*STRIP_STORAGE_ROWS,"stage scratch fits");
void demo_stage_strip(DemoPixel *px,int first,int step){if(step==1||step==2)strip_rows(px,first,step);}
#endif
#endif
static void record_glow(int x,int y,int r,int power) {
  if (r<=0) return;
  const int rr=r*r, k=65536/rr;
  for (int j=most(y-r,0); j<least(H,y+r); ++j) {
    demo_poll();
    for (int i=most(x-r,0); i<least(W,x+r); ++i) {
      int left=rr-(x-i)*(x-i)-(y-j)*(y-j);
      if (left>0) {
        int f=left*k>>8;
        record_add(i,j,(f*f>>8)*power/256);
      }
    }
  }
}
// Keep the normal canvas implementations for unsupported frames.
#define fill(p,v) (recording ? demo_background(PIX_GRAY(v)) : fill(p,v))
#define sky(p,a,b,n) (recording ? rectangle(GRADIENT,0,0,W,H,a,b,n) : sky(p,a,b,n))
#define add(p,x,y,v) (recording ? record_add(x,y,v) : add(p,x,y,v))
#define dim(p,v) (recording ? rectangle(SCALE,0,0,W,H,least(v,256),0,0) : dim(p,v))
#define flash(p,v) (recording ? rectangle(FADE,0,0,W,H,most(v,0),0,0) : flash(p,v))
#define glow(p,x,y,r,v) (recording ? record_glow(x,y,r,v) : glow(p,x,y,r,v))
