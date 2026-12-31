// TFT strip renderer. During planning the upper part of the canvas
// holds immutable draw commands. The lower part becomes a native RGB strip.
// No panel writes until the entire plan fits and all effects are supported.
#pragma once
#include <stddef.h>
enum { SOLID, GRADIENT, SCALE, FADE, POINTS, IMAGE, GROUND_MAP, MIST_MAP, ADD_MAP, LAMP_MAP };
typedef struct {
  int kind, l, t, r, b;
  int v, w, h, extra;
} Draw;
typedef struct {
  int u, v, du, dv;
  unsigned char source[offsetof(FilterImage, tag)]; // exclude transient row and flash caches
} Texture;
static unsigned char *commands;
enum { LIST_BYTES = (W*H - STRIP_WORDS)*sizeof(DemoPixel) };
static unsigned used, maps, available, batch;
static uint8_t *masks, *lights;
static uint8_t *plane(unsigned i) {
  return i<2 ? masks+i*W*H : commands+LIST_BYTES-(i-1)*W*H;
}

static int recording, rejected;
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
#if CAMERA_STRIPS
  Draw encoded=*d;
  if(screen_overlay)encoded.kind|=screen_overlay<<8;
  __builtin_memcpy(commands+used,&encoded,sizeof encoded);
#else
  __builtin_memcpy(commands+used, d, sizeof *d);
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
  Draw d={kind,0,0,STRIP_WIDTH,STRIP_HEIGHT,light,0,0,0};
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
  if (d.l < d.r && d.t < d.b) append_draw(&d, 0);
}
void demo_box(int l,int t,int r,int b,uint32_t color) { rectangle(SOLID,l,t,r,b,color,0,0); }
void demo_background(uint32_t color) { rectangle(SOLID,0,0,W,H,color,0,0); }
static void record_image(FilterImage *a, int dx, int dy, int dw, int dh, int light, int opacity,
                         int white, int l, int r, int t, int b) {
  Draw d = {IMAGE,edge_x(l),edge_y(t),edge_x(r),edge_y(b),light,opacity,white,0};
  if (d.l>=d.r || d.t>=d.b) return;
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
  recording = 1;
  demo_picture(px, s);
  recording = 0;
  return !rejected && used;
}
static inline uint32_t shade(uint32_t old,uint32_t c,int light,int white,int opacity) {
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
    const uint32_t *pal=a.part ? (a.her && a.part->her ? a.part->her : a.part->palette) : a.art->detail_palette;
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
          (unsigned)a.w,0,a.her&&a.part->her?a.part->her:a.part->palette};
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
            *p=PIX_ADD(*p,light);
          }
      }
      continue;
    }
    if (d.kind==IMAGE) {
      if (y0<y1) {
        Texture q;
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
      }
      at += sizeof(Texture);
      continue;
    }
    for (int y=y0; y<y1; y+=step) {
      demo_poll();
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
#if ST_FAST_SPANS && ST_STRIPS
        if(!st_full && scale==256) {
          for(int i=0;i<W;++i) {
            if(!(i&15))demo_poll();
            const unsigned value=saved?saved_byte(saved_used+d.w*W*H+W*j+i):src[i];
            if(!value)continue;
            if(d.kind==MIST_MAP)out[i]=PIX_MIX_GRAY(out[i],165,value,256);
            else if(d.kind==LAMP_MAP)out[i]=PIX_SCALE(out[i],256-value);
            else if(d.kind==ADD_MAP)out[i]=PIX_ADD(out[i],value);
            else out[i]=shade(out[i],color_texel(value,ART(ground)->palette),d.v,0,256);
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
            else out[x]=shade(out[x],color_texel(value,ART(ground)->palette),d.v,0,256);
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
