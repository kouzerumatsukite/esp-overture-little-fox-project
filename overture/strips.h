// ILI9341 nearest renderer. During planning the upper part of the canvas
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
enum { LIST_BYTES = (W*H - 320*STRIP_ROWS)*sizeof(DemoPixel) };
static unsigned used, maps, available, batch;
static uint8_t *masks, *lights;
static uint8_t *plane(unsigned i) {
  return i<2 ? masks+i*W*H : commands+LIST_BYTES-(i-1)*W*H;
}

static int recording, rejected;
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
  __builtin_memcpy(commands+used, d, sizeof *d);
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
  Draw d={kind,0,0,320,120,light,0,0,0};
  d.w=maps++;
  append_draw(&d,0);
  uint8_t *m=plane(d.w);
  for (unsigned i=0;i<W*H;++i) {
    m[i]=0;
    if (!(i&511)) demo_poll();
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
      Draw d={POINTS,0,0,320,120,0,0,0,0};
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
static int edge(int x) { return (5*x)/2; }
static void rectangle(int kind, int l, int t, int r, int b, int v, int w, int h) {
  Draw d = {kind, edge(most(0,l)), edge(most(0,t)), edge(least(W,r)), edge(least(H,b)), v,w,h,t};
  if (d.l < d.r && d.t < d.b) append_draw(&d, 0);
}
void demo_box(int l,int t,int r,int b,uint32_t color) { rectangle(SOLID,l,t,r,b,color,0,0); }
void demo_background(uint32_t color) { rectangle(SOLID,0,0,W,H,color,0,0); }
static void record_image(FilterImage *a, int dx, int dy, int dw, int dh, int light, int opacity,
                         int white, int l, int r, int t, int b) {
  Draw d = {IMAGE,edge(l),edge(t),edge(r),edge(b),light,opacity,white,0};
  // Q16 steps in the doubled texture, at 2.5 panel pixels per authored dot.
  Texture q;
  q.du = ((int64_t)a->w * 67108864 + 5LL*dw-1) / (5LL*dw);
  q.dv = ((int64_t)a->h * 67108864 + 5LL*dh-1) / (5LL*dh);
  q.u = ((int64_t)((2*d.l+1)*512-10*dx)*a->w*65536)/(5LL*dw);
  q.v = ((int64_t)((2*d.t+1)*512-10*dy)*a->h*65536)/(5LL*dh);
  __builtin_memcpy(q.source, a, sizeof q.source);
  append_draw(&d, &q);
}
int demo_plan(DemoPixel *px, const Sync *s, uint8_t *scratch) {
  if (filter_mode) return 0;
  commands = (unsigned char *)(px + 320*STRIP_ROWS);
  available=LIST_BYTES;
  masks=scratch;
  lights=0;
  maps=used=rejected=batch=0;
  recording = 1;
  demo_picture(px, s);
  recording = 0;
  return !rejected && used;
}
static inline uint32_t shade(uint32_t old,uint32_t c,int light,int white,int opacity) {
  if ((c>>24)==255 && !white && opacity==256 && (unsigned)light<=256) {
    if (light==256) return c&0xffffff;
    return ((((c&0xff00ff)*light)>>8)&0xff00ff) | ((((c&0xff00)*light)>>8)&0xff00);
  }
  return rgb888_paint(old,c,light,white,opacity);
}
static void paint_texture(DemoPixel *px, const Draw *d, const Texture *q, int y0, int y1) {
  FilterImage a = {0};
  __builtin_memcpy(&a, q->source, sizeof q->source);
  prepare_detail(&a); // reacquire after other draws may have evicted the crop
  for (int i=0; i<4; ++i) a.tag[i]=-1;
  int v = q->v + (y0-d->t)*q->dv;
  // Normal indexed sprites share a source row and palette across the span.
  if (a.indices && !a.wrap && !a.alive && !a.mirror) {
    const uint32_t *pal=a.part ? (a.her && a.part->her ? a.part->her : a.part->palette) : a.art->detail_palette;
    const unsigned area=a.width*a.height;
    for (int y=y0; y<y1; ++y,v+=q->dv,px+=320) {
      int j=v>>17;
      if (j<a.min_y || (unsigned)(j-a.top)>=a.height) continue;
      unsigned row=(j-a.top)*a.width + ((v>>16)&1)*2*area;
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
  for (int y=y0; y<y1; ++y, v+=q->dv, px+=320) {
    int u=q->u;
    for (int x=d->l; x<d->r; ++x, u+=q->du) {
      if (!(x&31)) demo_poll();
      uint32_t c=sampled_dot(&a,u>>16,v>>16);
      if (c>>24) px[x]=shade(px[x],c,d->v,d->h,d->w);
    }
  }
}
void demo_strip(DemoPixel *px, int first) {
  for (unsigned at=0; at<used;) {
    Draw d;
    __builtin_memcpy(&d, commands+at, sizeof d);
    at += sizeof d;
    const int y0=most(first,d.t), y1=least(first+STRIP_ROWS,d.b);
    if (d.kind==POINTS) {
      const unsigned end=at+d.v;
      for (;at<end;at+=4) {
        const int i=commands[at], j=commands[at+1], light=commands[at+2];
        if (!(at&255)) demo_poll();
        for (int y=most(first,edge(j)); y<least(y1,edge(j+1)); ++y)
          for (int x=edge(i); x<edge(i+1); ++x) {
            DemoPixel *p=px+320*(y-first)+x;
            *p=PIX_ADD(*p,light);
          }
      }
      continue;
    }
    if (d.kind==IMAGE) {
      if (y0<y1) {
        Texture q;
        __builtin_memcpy(&q,commands+at,sizeof q);
        paint_texture(px+320*(y0-first),&d,&q,y0,y1);
      }
      at += sizeof(Texture);
      continue;
    }
    for (int y=y0; y<y1; ++y) {
      demo_poll();
      DemoPixel *out=px+320*(y-first);
      const int j=(y*2+1)/5;
      if (d.kind>=GROUND_MAP) {
        const uint8_t *src=plane(d.w)+W*j;
        for (int i=0;i<W;++i) {
          if (!(i&15)) demo_poll();
          const unsigned value=src[i];
          if (!value) continue;
          for (int x=edge(i); x<edge(i+1); ++x) {
            if (d.kind==MIST_MAP) out[x]=PIX_MIX_GRAY(out[x],165,value,256);
            else if (d.kind==LAMP_MAP) out[x]=PIX_SCALE(out[x],256-value);
            else if (d.kind==ADD_MAP) out[x]=PIX_ADD(out[x],value);
            else out[x]=shade(out[x],ART(ground)->palette[value],d.v,0,256);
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
