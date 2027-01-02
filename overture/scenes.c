#include "renderer-choice.h"
// "Overture for a Small Fox", the title theme of a game that does not exist yet, and now a bit of the game. A small tile
// engine: the map is world.txt, the pictures art/, story and scenes studio/overture.fox.json. All times are beats of the song, * 256.
#include "draw.h"
#include "fast-div.h"
#include "movie.h"
#include "layers.h"
#include "fox_scene.h"
#include "acting.h"
#include "filter.h"
#ifndef DOUBLE_ART
#define DOUBLE_ART 0
#endif
#if DOUBLE_ART || ST_RGBA
#include "detail.h"
#endif
// The greys of an OLED need a look after every row, or its planes come late. A TFT keeps its picture and can wait.
#if TFT
#define ROW_POLL(j) ((j) & 1)
#else
#define ROW_POLL(j) 1
#endif
#if DOUBLE_ART
uint32_t detail_phase;
static int transition_active;
#endif

#if SERIAL_CONTROL
uint32_t filter_mode = FILTER_DEFAULT;
#elif defined(LIVE)
static uint32_t filter_mode;
void demo_set_filter(uint32_t mode) { filter_mode = mode & 3u; }
#else
#define filter_mode ((uint32_t)FILTER_DEFAULT)
#endif

#if !ST_RGBA && !ST_PALETTE
#define SAMPLE_OPAQUE 0xf0u
#endif
// ---- Pictures --------------------------------------------------------------------------------
#if COLOR_ART
static inline uint32_t color_texel(uint32_t c,const uint32_t *pal) {
#if ST_PALETTE == 2
  if (pal) return a2i6_texel(c,pal);
#elif ST_PALETTE
  if (pal) return pal[c]; // keyed or full RGBA8888 entry
#endif
  if(c<16u)return c;
  const uint32_t i=c&15u, p=pal ? (pal[i>>1]>>((i&1u)*16u)&65535u) : rgb565_gray((int)i*17);
  return c|(p<<16);
}
#endif
static inline void dab(DemoPixel *o, uint32_t c, int32_t light) {
#if COLOR_ART
  *o=(DemoPixel)rgb888_paint(*o,c,light,0,256);
#else
  const int32_t v = (int32_t)(c & 15u) * 17 * light >> 8;
  *o = c >= 0xF0u ? (DemoPixel)least(v, 255) : (DemoPixel)(*o + (least(v, 255) - *o) * (int32_t)(c >> 4) / 15);
#endif
}
// One row of a picture. Pictures are cut to their edges, and outside of that there is nothing.
typedef struct { const uint32_t *data; uint32_t at, wide; int32_t from;
#if COLOR_ART
 const uint32_t *palette;
#endif
} Row;
#if COLOR_ART
#define ROW_PAL(a) , ART_PAL(a)
#else
#define ROW_PAL(a)
#endif
static inline Row row_of(const Art *a, uint32_t frame, int32_t y) {
  if (frame >= a->frames) return (Row){0};
  const uint32_t *b = &ART_BOXES(a)[frame * 3u], across = b[1], down = b[2], wide = across >> 16, r = (uint32_t)(y - (int32_t)(down & 0xFFFFu));
  const int32_t left = (int32_t)(across & 0xFFFFu);
  if (r >= down >> 16) return (Row){0};
  const uint32_t start = b[0];
#if ST_RGBA
  // Color boxes hold physical addresses. Dialogue keeps the byte decoder.
  if (start & 0x40000000u)
    return (Row){0, (start & 0x3fffffffu) + 4*r*wide, wide, left, 0};
#endif
  if (start & 0x80000000u) {
    const uint32_t entry = ART_DATA(a)[(start & 0x7FFFFFFFu) + r];
    return (Row){ART_DATA(a), entry & 65535u, entry >> 24, left + (int32_t)((entry >> 16) & 255u) ROW_PAL(a)};
  }
  return (Row){ART_DATA(a), start + r * wide, wide, left ROW_PAL(a)};
}
static inline uint32_t row_byte(const Row *r,uint32_t u) {
#if ST_RGBA
  if (!r->data) return art_flash_word(r->at + 4*u);
#endif
  const uint32_t c=byte_at(r->data,r->at+u);
#if COLOR_ART
  return color_texel(c,r->palette);
#else
  return c;
#endif
}
static inline uint32_t dot_of(const Row *r, int32_t x) { const uint32_t u = (uint32_t)(x - r->from); return u < r->wide ? row_byte(r,u) : 0u; }
#ifdef LIVE
// The studio colour picker and the actual renderer share the same decoder.
uint32_t live_art_dot(const Art *a, uint32_t frame, int32_t x, int32_t y) {
  if (frame >= a->frames || (uint32_t)y >= a->h || (uint32_t)x >= a->w) return 0;
  const Row row = row_of(a, frame, y);
  return dot_of(&row, x);
}
#endif
// Dot for dot, from its top left corner. Only inside x0 <= x < x1, and not above `ceiling`.
static int32_t whiten = 0; // per-element tint from the scene

static int32_t veil = 256;                              // less than 256: stretch() lets the picture behind shine through
#ifdef LIVE
uint32_t hi_on; static int32_t hi_fx, hi_fy;            // parts of a dot, which only the big picture can show
#endif
static inline void art_dab(DemoPixel *o, uint32_t c, int32_t light) {
#if COLOR_ART
  *o=(DemoPixel)rgb888_paint(*o,c,light,whiten,veil);
#else
  if (whiten) c = (c & 240u) | ((c & 15u) + ((15u - (c & 15u)) * (uint32_t)whiten + 127u) / 255u);
  if (veil < 256) { c = (c & 15u) | ((c >> 4) * (uint32_t)veil >> 8) << 4; if (c <= 15u) return; }
  dab(o, c, light);
#endif
}
static int32_t ceiling, mirror;                        // mirror: looks the other way
// The camera of a scene. Layers draw as if there was none; when it has moved, their dot x is at x * size + eye.x on the screen, in 1/256 dot.
// blit(), piece(), alive() and strip() look through it. look() sets it for a distance, demo_layer() takes it away again.
#if TLFS_FIELD_RENDERER
#else
#if DOUBLE_ART && ILI_EXTENDED
#define EXT_RECORD() demo_recording()
#else
#define EXT_RECORD() 0
#endif
#endif
static struct { int32_t size, x, y, on, left, right, seen; } eye = {256, 0, 0, 0, 0, W, 256};   // left, right: what can be seen, in dots of the layer. seen: fades when it is very close
#define EX(v) ((v) * eye.size + eye.x)
#define EY(v) ((v) * eye.size + eye.y)
static void eye_set(int32_t size, int32_t x, int32_t y) {
  if (size < 1) size = 1;
  eye.size = size; eye.x = x; eye.y = y; eye.on = size != 256 || x || y; eye.left = 0; eye.right = W; eye.seen = 256;
  if (eye.on) { eye.left = (x > 0 ? -(x / size) - 1 : -x / size) - 1; eye.right = (W * 256 - x) / size + 1; }
#if TLFS_FIELD_RENDERER
#else
#if DOUBLE_ART && ILI_EXTENDED
  if (EXT_RECORD()) {eye.left=(EXT_XMIN*256-x)/size-1;eye.right=(EXT_XMAX*256-x)/size+1;}
#endif
#endif
}
static int32_t look(const FoxSprite *q, int32_t depth) {   // 256 = where the foxes are, 0 = goes with the camera. Returns 0 if the camera has passed it
  const int32_t left = 262144 - q->cam_z * depth; if (left < 26214) return 0;
  const int32_t size = (int32_t)((int64_t)(256 + (q->cam_s - 256) * least(depth, 256) / 256) * 262144 / left);
  eye_set(size, W * 128 - (W * 128 + q->cam_x * depth / 256) * size / 256, H * 128 - (H * 128 + q->cam_y * depth / 256) * size / 256);
  if (left < 91750) eye.seen = (left - 26214) / 256;
  return 1;
}
typedef struct { int32_t first, last, from, step; } Span;   // these dots of the screen; `from` in the picture, and `step` for every dot, 1/65536
static Span seen(int32_t at_, int32_t many, int32_t move, int32_t end) {
  const int32_t a = at_ * eye.size + move, b = a + many * eye.size; Span s = {most((a + 127) >> 8, 0), least((b + 127) >> 8, end), 0, 16777216 / eye.size};
  if (s.first < s.last) s.from = (int32_t)((int64_t)(s.first * 256 + 128 - a) * 65536 / eye.size);
  return s;
}
static inline uint32_t part_texel(const Part *p,uint32_t c,uint32_t low,uint32_t high,int her) {
#if COLOR_ART
  (void)low;(void)high;
  return color_texel(c,her&&p->her?PART_HER(p):PART_PAL(p));
#else
  (void)p;(void)her;
  const uint32_t l=c&15u;
  return (c&0xF0u)|((l<8u?low:high)>>((l&7u)*4u)&15u);
#endif
}
static inline uint32_t part_pixel(const Part *p, uint32_t at, uint32_t low, uint32_t high, int her) {
#if ST_RGBA
  (void)low; (void)high;
  return art_flash_word(PART_DATA(p)[!!her] + 4*at);
#else
#if ST_PALETTE
  if (her && p->her) at += p->w * p->h;
#endif
  return part_texel(p, byte_at(PART_DATA(p), at), low, high, her);
#endif
}
// A common sampled path for pictures, cropped rows, moving fox parts and
// repeating scenery. The nearest default retains the original tight loops.
// Four cached source rows cover the vertical taps of both sampling modes.
typedef struct {
  const Art *art; const Part *part;
  uint32_t frame, low, high, her; int32_t w, h, min_y, mirror, wrap, origin;
  int32_t alive, chest, head, halo, swing;
  int32_t tag[4]; Row cache[4];
#if DOUBLE_ART
  const uint32_t *indices;
  uint32_t base, left, top, width, height;
#endif
} FilterImage;
#if DOUBLE_ART
static void prepare_detail(FilterImage *a) {
  if (a->part && a->part->detail) {
    a->base = a->part->detail;
    a->width = a->w;
    a->height = a->h;
    if (a->her && a->part->her) a->base += 4u*a->w*a->h;
  } else if (a->art && a->art->detail && a->frame < a->art->frames) {
    const uint32_t *box = a->art->detail + a->frame * 3;
    a->base = box[0];
    a->left = box[1] & 65535u;
    a->top = box[2] & 65535u;
    a->width = box[1] >> 16;
    a->height = box[2] >> 16;
  } else return;
  // Keep room for at least four crops. Larger frames evict the active
  // sprites between passes and cost more to preload than to stream.
  const unsigned words = a->width*a->height;
  uint32_t *pool = transition_active || words > PICTURE_WORDS/4 ? 0 : old;
  a->indices = detail_acquire(a->base, words, pool, PICTURE_WORDS);
}
#endif
static int32_t filter_dx, filter_dy;                    // fractional authored position (1/256 dot)
static inline uint32_t sampled_dot(FilterImage *a, int32_t x, int32_t y) {
#if DOUBLE_ART
  const uint32_t phase = ((x & 1) ^ !!a->mirror) | ((y & 1) << 1);
  x >>= 1;
  y >>= 1;
#endif
  if ((uint32_t)x >= (uint32_t)a->w || y < a->min_y || (uint32_t)y >= (uint32_t)a->h) return 0;
  if (a->mirror) x = a->w - 1 - x;
  if (a->wrap) x = rem_signed_word(x+a->origin,(uint32_t)a->wrap);
  if (a->alive) {
    const int32_t j = y - 1;
    y = j + (j < 8 ? a->halo : j < 27 ? a->head : j < 33 ? a->chest : 0);
    if (j > 24 && x < 14) x -= a->swing * (a->h - 1 - j) / ((a->h - 1 - 24) * 12000);
    if (y < 0 || x < 0) return 0;
  }
#if DOUBLE_ART
  if (a->base) {
    const uint32_t u = x-a->left, v = y-a->top;
    if (u >= a->width || v >= a->height) return 0;
    const uint32_t area = a->width*a->height, offset = v*a->width+u;
    const uint32_t texel = a->indices ? byte_at(a->indices, phase*area+offset)
                                      : detail_texel(a->base, area, offset, phase);
    return a->part ? part_texel(a->part, texel, a->low, a->high, a->her)
                   : color_texel(texel, a->art->detail_palette);
  }
  if (a->art && (a->art->detail || a->frame >= a->art->frames)) return 0;
#endif
  if (a->part) return part_pixel(a->part, (uint32_t)(y*a->w+x), a->low, a->high, a->her);
  const unsigned slot = (unsigned)y & 3u;
  if (a->tag[slot] != y) { a->tag[slot] = y; a->cache[slot] = row_of(a->art, a->frame, y); }
  return dot_of(&a->cache[slot], x);
}
static inline void filtered_sample(FilterImage *a, FilterSum *s, int32_t u, int32_t v, int32_t light, uint32_t white, uint32_t mode) {
  if (!(mode & FILTER_LINEAR)) {
    filter_add(s, sampled_dot(a, u >> 16, v >> 16), 256u, light, white); return;
  }
  u -= 32768; v -= 32768;
  const int32_t x = u >> 16, y = v >> 16;
  const uint32_t f = filter_frac(u), g = filter_frac(v);
  filter_add(s, sampled_dot(a, x, y), (16u-f)*(16u-g), light, white);
  if (f) filter_add(s, sampled_dot(a, x+1, y), f*(16u-g), light, white);
  if (g) {
    filter_add(s, sampled_dot(a, x, y+1), (16u-f)*g, light, white);
    if (f) filter_add(s, sampled_dot(a, x+1, y+1), f*g, light, white);
  }
}
#if TLFS_FIELD_RENDERER
#if SCENE_STRIPS
#include "strips.h"
#else
#define REQUIRE_CANVAS() ((void)0)
#endif
static inline int filtered_transform(int32_t dx, int32_t dy, int32_t dw, int32_t dh, int32_t w, int32_t h) {
#if DOUBLE_ART
  // The four output positions remain distinct even with filtering off.
  (void)dx; (void)dy; (void)dw; (void)dh; (void)w; (void)h;
  return 1;
#else
#if ST_STRIPS
  if (recording) return 1;
#endif
  return filter_mode && ((dx & 255) || (dy & 255) || dw != w * 256 || dh != h * 256);
#endif
#else
#if DOUBLE_ART
#include "strips.h"
#else
#define REQUIRE_CANVAS() ((void)0)
#endif
static inline int filtered_transform(int32_t dx, int32_t dy, int32_t dw, int32_t dh, int32_t w, int32_t h) {
#if DOUBLE_ART
  // The four output positions remain distinct even with filtering off.
  (void)dx; (void)dy; (void)dw; (void)dh; (void)w; (void)h;
  return 1;
#else
  return filter_mode && ((dx & 255) || (dy & 255) || dw != w * 256 || dh != h * 256);
#endif
#endif
}
static void filtered_image(DemoPixel *px, FilterImage *a, int32_t dx, int32_t dy, int32_t dw, int32_t dh,
                           int32_t light, int32_t opacity, uint32_t white, int32_t clip_l, int32_t clip_r) {
  if (dw <= 0 || dh <= 0 || light <= 0 || opacity <= 0 || a->w <= 0 || a->h <= 0) return;
  const uint32_t mode = filter_mode, samples = mode & FILTER_AA ? 4u : 1u;
  // Include the half-texel support of bilinear at the silhouette; clip to the
  // framebuffer, and never read source rows/pixels outside the image.
  const int32_t padx = mode & FILTER_LINEAR ? (dw / a->w + 1) / 2 : 0;
  const int32_t pady = mode & FILTER_LINEAR ? (dh / a->h + 1) / 2 : 0;
#if TLFS_FIELD_RENDERER
  const int32_t l = most(most((dx - padx) >> 8, 0), clip_l);
  const int32_t r = least(least((dx + dw + padx + 255) >> 8, W), clip_r);
  const int32_t t = most((dy - pady) >> 8, 0), b = least((dy + dh + pady + 255) >> 8, H);
  if (l >= r || t >= b) return;
#if SCENE_STRIPS
  if (demo_recording()) {
    record_image(a, dx, dy, dw, dh, light, opacity, white, l, r, t, b);
    return;
  }
#endif
#if DOUBLE_ART
  prepare_detail(a);
#endif
#else
  int min_x=0,max_x=W,min_y=0,max_y=H;
#if DOUBLE_ART && ILI_EXTENDED
  if (EXT_RECORD()) {
    min_x=EXT_XMIN;max_x=EXT_XMAX;min_y=EXT_YMIN;max_y=EXT_YMAX;
    if(clip_l==0)clip_l=min_x;
    if(clip_r==W)clip_r=max_x;
  }
#endif
  const int32_t l = most(most((dx - padx) >> 8, min_x), clip_l);
  const int32_t r = least(least((dx + dw + padx + 255) >> 8, max_x), clip_r);
  const int32_t t = most((dy - pady) >> 8, min_y), b = least((dy + dh + pady + 255) >> 8, max_y);
  if (l >= r || t >= b) return;
#if DOUBLE_ART
  if (demo_recording()) {
    record_image(a, dx, dy, dw, dh, light, opacity, white, l, r, t, b);
    return;
  }
  prepare_detail(a);
#endif
#endif
  const int32_t du = (int32_t)((int64_t)a->w * 16777216 / dw), dv = (int32_t)((int64_t)a->h * 16777216 / dh);
#if DOUBLE_ART
  const int32_t cx = 64 + (detail_phase & 1)*128, cy = 64 + (detail_phase >> 1)*128;
  const int32_t ox = du / 4, oy = dv / 4;
  const int32_t u0 = (int32_t)(((int64_t)(l*256+cx-dx)*du)>>7);
  int32_t v = (int32_t)(((int64_t)(t*256+cy-dy)*dv)>>7);
  const int32_t step_u = du*2, step_v = dv*2;
#else
  const int32_t step_u = du, step_v = dv;
  const int32_t ox = du / 4, oy = dv / 4;
  const int32_t u0 = (int32_t)(((int64_t)(l * 256 + 128 - dx) * du) >> 8);
  int32_t v = (int32_t)(((int64_t)(t * 256 + 128 - dy) * dv) >> 8);
#endif
  for (unsigned i = 0; i < 4; ++i) a->tag[i] = -1;
  for (int32_t y = t; y < b; ++y, v += step_v) {
    int32_t u = u0;
    for (int32_t x = l; x < r; ++x, u += step_u) {
#if COLOR_ART
      if (!(x & 15)) demo_poll();
#endif
#if DOUBLE_ART
      if (!mode) {
        uint32_t c = sampled_dot(a, u>>16, v>>16);
        if (c >> 24) px[y*W+x] = rgb888_paint(px[y*W+x],c,light,white,opacity);
        continue;
      }
#endif
      FilterSum sum = {0};
      if (samples == 4u) {
        filtered_sample(a, &sum, u-ox, v-oy, light, white, mode);
        filtered_sample(a, &sum, u+ox, v-oy, light, white, mode);
        filtered_sample(a, &sum, u-ox, v+oy, light, white, mode);
        filtered_sample(a, &sum, u+ox, v+oy, light, white, mode);
      } else filtered_sample(a, &sum, u, v, light, white, mode);
      if (sum.coverage) px[y * W + x] = filter_finish(sum, px[y * W + x], (uint32_t)opacity, samples);
    }
    demo_poll();
  }
}
static void blit(DemoPixel *px, const Art *a, uint32_t frame, int32_t x, int32_t y, int32_t light, int32_t x0, int32_t x1) {
  if (light <= 0) return;
  const int32_t w = (int32_t)a->w, h = (int32_t)a->h;
  HI(hi_clip(x0, ceiling > 0 ? EY(ceiling) >> 8 : -99, x1, H); hi_image(a, 0, frame, 0, 0, w, h, EX(x) + hi_fx, EY(y) + hi_fy, w * eye.size, h * eye.size, light, veil, (mirror ? 1u : 0u) | (uint32_t)whiten << 16));
  if (filtered_transform(EX(x) + filter_dx, EY(y) + filter_dy, w * eye.size, h * eye.size, w, h)) {
#if TLFS_FIELD_RENDERER
    FilterImage in = {.art=a, .frame=frame, .w=w, .h=h, .min_y=ceiling > 0 || !eye.on ? most(0, ceiling-y) : 0, .mirror=mirror};
#else
    FilterImage in = {.art=a, .frame=frame, .w=w, .h=h, .min_y=ceiling > 0 || (!eye.on && !EXT_RECORD()) ? most(0, ceiling-y) : 0, .mirror=mirror};
#endif
    filtered_image(px, &in, EX(x)+filter_dx, EY(y)+filter_dy, w*eye.size, h*eye.size, light, veil, (uint32_t)whiten,
                   eye.on ? 0 : x0, eye.on ? W : x1);
    HI(hi_done()); return;
  }
  if (eye.on) {
    const Span v = seen(y, h, eye.y, H), u = seen(x, w, eye.x, W); int32_t jj = v.from;
    if (u.first < u.last) for (int32_t j = v.first; j < v.last; ++j, jj += v.step) {
      const int32_t r = least(jj >> 16, h - 1); if (ceiling > 0 && y + r < ceiling) continue;
      const Row row = row_of(a, frame, r); int32_t ii = u.from;
      if (row.wide) for (int32_t i = u.first; i < u.last; ++i, ii += u.step) {
        const int32_t k = least(ii >> 16, w - 1); const uint32_t c = dot_of(&row, mirror ? w - 1 - k : k);
        if (c > 15u) art_dab(&px[j * W + i], c, light);
      }
      if (ROW_POLL(j)) demo_poll();
    }
    HI(hi_done()); return;
  }
  for (int32_t j = most(0, ceiling - y); j < h && y + j < H; ++j) {
    const Row row = row_of(a, frame, j);
    // Clip once per row. A mirrored span starts at the opposite edge.
    const int32_t n = (int32_t)row.wide, left = mirror ? w - row.from - n : row.from;
    const int32_t end = least(left + n, x1 - x);
    for (int32_t i = most(left, x0 - x); i < end; ++i) {
      const uint32_t u = (uint32_t)(i - left);
      const uint32_t c = row_byte(&row,mirror ? row.wide - 1u - u : u);
      if (c > 15u) art_dab(&px[(y + j) * W + x + i], c, light);
    }
    if (ROW_POLL(j)) demo_poll();
  }
  HI(hi_done());
}
static void place(DemoPixel *px, const Art *a, uint32_t frame, int32_t mid, int32_t bottom, int32_t light) {
  blit(px, a, frame, mid - (int32_t)a->w / 2, bottom - (int32_t)a->h, light, 0, W);
}
// Foxes in parts. A picture of a walking fox is 48 x 47: tail, body, scarf, head and halo, in this order. The body has a picture
// for every step, everything else has two: the second one is half a dot lower. The joints say where they go.
// `faces` also has a picture for every step: drops of sweat, or whole heads where every step has another expression.
// `shades`: 16 nibbles that make other greys of his 16. That is how CutieDot gets Kouzy's body, tail and halo.
typedef struct { FoxPartRef tail, body, scarf, head, faces, halo; FoxWordsRef joints, shades; } Fox;   // see FOX_PARTS() in engine/movie.h
static const Fox trots FLASH = {FOX_PARTS(kouzy_tail), FOX_PARTS(kouzy_trot_body), FOX_NONE, FOX_PARTS(kouzy_head), FOX_NONE, FOX_PARTS(kouzy_halo), FOX_WORDS(kouzy_trot_joints), FOX_NONE};
static const Fox runs FLASH = {FOX_PARTS(kouzy_run_tail), FOX_PARTS(kouzy_run_legs), FOX_PARTS(kouzy_run_scarf), FOX_PARTS(kouzy_run_head), FOX_NONE, FOX_PARTS(kouzy_run_halo), FOX_WORDS(kouzy_run_joints), FOX_NONE};
static const Fox flees FLASH = {FOX_PARTS(kouzy_run_tail), FOX_PARTS(kouzy_run_legs), FOX_PARTS(kouzy_run_scarf), FOX_PARTS(kouzy_flee_head), FOX_PARTS(kouzy_flee_drops), FOX_PARTS(kouzy_flee_halo), FOX_WORDS(kouzy_flee_joints), FOX_NONE};
static const Fox she_trots FLASH = {FOX_PARTS(kouzy_tail), FOX_PARTS(kouzy_trot_body), FOX_NONE, FOX_PARTS(cutiedot_head), FOX_NONE, FOX_PARTS(kouzy_halo), FOX_WORDS(kouzy_trot_joints), FOX_WORDS(cutiedot_shades)};
static const Fox she_flees FLASH = {FOX_PARTS(kouzy_run_tail), FOX_PARTS(kouzy_run_legs), FOX_PARTS(kouzy_run_scarf), FOX_PARTS(cutiedot_run_head), FOX_PARTS(cutiedot_run_drops), FOX_PARTS(kouzy_run_halo), FOX_WORDS(cutiedot_run_joints), FOX_WORDS(cutiedot_shades)};
static const Fox slopes[2][2] FLASH = {                 // uphill and downhill, four steps each: his, and hers
  {{FOX_PARTS(kouzy_up_tail), FOX_PARTS(kouzy_slope_legs), FOX_PARTS(kouzy_up_scarf), FOX_NONE, FOX_PARTS(kouzy_slope_heads), FOX_PARTS(kouzy_up_halo), FOX_WORDS(kouzy_up_joints), FOX_NONE},
   {FOX_PARTS(kouzy_down_tail), FOX_PARTS(kouzy_slope_legs) + 4, FOX_PARTS(kouzy_down_scarf), FOX_NONE, FOX_PARTS(kouzy_slope_heads) + 4, FOX_PARTS(kouzy_down_halo), FOX_WORDS(kouzy_down_joints), FOX_NONE}},
  {{FOX_PARTS(kouzy_up_tail), FOX_PARTS(kouzy_slope_legs), FOX_PARTS(kouzy_up_scarf), FOX_PARTS(cutiedot_up_head), FOX_NONE, FOX_PARTS(kouzy_up_halo), FOX_WORDS(kouzy_up_joints), FOX_WORDS(cutiedot_shades)},
   {FOX_PARTS(kouzy_down_tail), FOX_PARTS(kouzy_slope_legs) + 4, FOX_PARTS(kouzy_down_scarf), FOX_PARTS(cutiedot_down_head), FOX_NONE, FOX_PARTS(kouzy_down_halo), FOX_WORDS(kouzy_down_joints), FOX_WORDS(cutiedot_shades)}}};
static void piece(DemoPixel *px, const Part *p, const uint32_t *shades, int32_t left, int32_t top, int32_t dx, int32_t dy, int32_t light) {
  const int32_t w = p->w, h = p->h, x = left + (mirror ? 48 - p->x - dx - w : p->x + dx), y = top + p->y + dy;
  const uint32_t low = shades ? shades[0] : 0x76543210u, high = shades ? shades[1] : 0xFEDCBA98u;
  HI(hi_clip(0, ceiling > 0 ? EY(ceiling) >> 8 : -99, W, H); hi_image(p, 1, 0, 0, 0, 0, 0, EX(left), EY(y - p->y), eye.size, 0, light, 256, (mirror ? 1u : 0u) | (shades ? 2u : 0u) | (uint32_t)(uint8_t)(int8_t)(mirror ? -dx : dx) << 8));   // the whole cell: the page knows its size
  if (filtered_transform(EX(x), EY(y), w * eye.size, h * eye.size, w, h)) {
#if TLFS_FIELD_RENDERER
    FilterImage in = {.part=p, .w=w, .h=h, .min_y=ceiling > 0 || !eye.on ? most(0, ceiling-y) : 0, .mirror=mirror, .low=low, .high=high, .her=shades!=0};
#else
    FilterImage in = {.part=p, .w=w, .h=h, .min_y=ceiling > 0 || (!eye.on && !EXT_RECORD()) ? most(0, ceiling-y) : 0, .mirror=mirror, .low=low, .high=high, .her=shades!=0};
#endif
    filtered_image(px, &in, EX(x), EY(y), w*eye.size, h*eye.size, light, 256, 0, 0, W);
    HI(hi_done()); return;
  }
  if (eye.on) {
    const Span v = seen(y, h, eye.y, H), u = seen(x, w, eye.x, W); int32_t jj = v.from;
    if (u.first < u.last) for (int32_t j = v.first; j < v.last; ++j, jj += v.step) {
      const int32_t r = least(jj >> 16, h - 1); if (ceiling > 0 && y + r < ceiling) continue;
      int32_t ii = u.from;
      for (int32_t i = u.first; i < u.last; ++i, ii += u.step) {
        const int32_t k = least(ii >> 16, w - 1); const uint32_t c = part_pixel(p, (uint32_t)(r * w + (mirror ? w - 1 - k : k)), low, high, shades!=0);
        if (c > 15u) dab(&px[j * W + i],c,light);
      }
      if (ROW_POLL(j)) demo_poll();
    }
    HI(hi_done()); return;
  }
  for (int32_t j = most(0, ceiling - y); j < h && y + j < H; ++j) {
    const uint32_t line = (uint32_t)(j * w);
    for (int32_t i = most(0, -x); i < w && x + i < W; ++i) {
      const uint32_t c = part_pixel(p, line + (uint32_t)(mirror ? w - 1 - i : i), low, high, shades!=0);
      if (c > 15u) dab(&px[(y + j) * W + x + i],c,light);
    }
    if (ROW_POLL(j)) demo_poll();
  }
  HI(hi_done());
}
static void fox(DemoPixel *px, const Fox *f, uint32_t frame, int32_t mid, int32_t bottom, int32_t light) {
  if (light <= 0) return;
  const uint32_t *const joints = WORDS_OF(f->joints), back = joints[frame * 2u], front = joints[frame * 2u + 1u];
  const Part *const parts[6] = {PARTS_OF(f->tail), PARTS_OF(f->body), PARTS_OF(f->scarf), PARTS_OF(f->head), PARTS_OF(f->faces), PARTS_OF(f->halo)};
  const uint32_t at[6] = {back, 0, back >> 16, front, 0, front >> 16};
  for (uint32_t i = 0; i < 6u; ++i) if (parts[i]) {
    const int32_t dx = (int8_t)at[i], dy = (int8_t)(at[i] >> 8);
    piece(px, &parts[i][i == 1u || i == 4u ? frame : (uint32_t)dy & 1u], i == 3u || i == 4u ? 0 : WORDS_OF(f->shades), mid - 24, bottom - 43, dx, dy >> 1, light);
  }
}
static void on_a_slope(DemoPixel *px, uint32_t who, uint32_t down, uint32_t step, int32_t mid, int32_t ground) { fox(px, &slopes[who == CUTIEDOT][down], step & 3u, mid, ground + (down ? 9 : 5), 256); }
// The same in another size: 256 = as it is, for both directions.
static void stretch(DemoPixel *px, const Art *a, uint32_t frame, int32_t mid, int32_t bottom, int32_t zx, int32_t zy, int32_t light) {
  const int32_t w = (int32_t)a->w, h = (int32_t)a->h, dw = w * zx >> 8, dh = h * zy >> 8;
  if (dw < 1 || dh < 1 || light <= 0) return;
  const int32_t sx = w * 256 / dw, sy = h * 256 / dh, x = mid - dw / 2, y = bottom - dh;
  HI(hi_clip(0, -99, W, H); hi_image(a, 0, frame, 0, 0, w, h, mid * 256 - w * zx / 2 + hi_fx, bottom * 256 - h * zy + hi_fy, w * zx, h * zy, light, veil, (mirror ? 1u : 0u) | (uint32_t)whiten << 16));
  if (filtered_transform(x*256 + filter_dx + ((dw*256-w*zx) / 2), bottom*256 - h*zy + filter_dy, w*zx, h*zy, w, h)) {
    FilterImage in = {.art=a, .frame=frame, .w=w, .h=h, .mirror=mirror};
    filtered_image(px, &in, x*256+filter_dx+((dw*256-w*zx)/2), bottom*256-h*zy+filter_dy, w*zx, h*zy, light, veil, (uint32_t)whiten, 0, W);
    HI(hi_done()); return;
  }
  for (int32_t j = most(0, -y); j < dh && y + j < H; ++j) {
    const Row row = row_of(a, frame, least(j * sy >> 8, h - 1));
    for (int32_t i = most(0, -x); i < dw && x + i < W; ++i) {
      uint32_t c = dot_of(&row, mirror ? w - 1 - least(i * sx >> 8, w - 1) : least(i * sx >> 8, w - 1));
      if (c > 15u) art_dab(&px[(y + j) * W + x + i], c, light);
    }
    demo_poll();
  }
  HI(hi_done());
}
// A strip that repeats forever, or only from `begin` to `end` of its own way.
static void strip(DemoPixel *px, const Art *a, int32_t scroll, int32_t y, int32_t light, int32_t begin, int32_t end) {
#if TLFS_FIELD_RENDERER
  const int32_t w = (int32_t)a->w, h = (int32_t)a->h, from = most(eye.left, begin - scroll), to = least(eye.right, end - scroll), first = (int32_t)((uint32_t)(scroll + from + w * 64) % (uint32_t)w);
#else
  const int32_t w = (int32_t)a->w, h = (int32_t)a->h;
  const int32_t left=EXT_RECORD() ? (EXT_XMIN*256-eye.x)/eye.size-1 : eye.left;
  const int32_t right=EXT_RECORD() ? (EXT_XMAX*256-eye.x)/eye.size+1 : eye.right;
  const int32_t from=most(left,begin-scroll), to=least(right,end-scroll), first = (int32_t)((uint32_t)(scroll + from + w * 64) % (uint32_t)w);
#endif
  light = light * eye.seen >> 8;
  if (light <= 0 || from >= to) return;
  HI(hi_clip(most(EX(from) >> 8, 0), -99, least(EX(to) >> 8, W), H); for (int32_t x = from - first; x < to; x += w) hi_image(a, 0, 0, 0, 0, w, h, EX(x) + hi_fx, EY(y) + hi_fy, w * eye.size, h * eye.size, light, veil, (uint32_t)whiten << 16));
  if (filtered_transform(EX(from)+filter_dx, EY(y)+filter_dy, (to-from)*eye.size, h*eye.size, to-from, h)) {
    FilterImage in = {.art=a, .w=to-from, .h=h, .wrap=w, .origin=first};
    filtered_image(px, &in, EX(from)+filter_dx, EY(y)+filter_dy, (to-from)*eye.size, h*eye.size, light, veil, (uint32_t)whiten, 0, W);
    HI(hi_done()); return;
  }
  if (eye.on) {
    const Span v = seen(y, h, eye.y, H), u = seen(from, to - from, eye.x, W); const int32_t round = w << 16; int32_t jj = v.from;
    if (u.first < u.last) for (int32_t j = v.first; j < v.last; ++j, jj += v.step) {
      const Row row = row_of(a, 0, least(jj >> 16, h - 1)); int32_t ii = (first << 16) + u.from; while (ii >= round) ii -= round;
      if (row.wide) for (int32_t i = u.first; i < u.last; ++i) {
        const uint32_t c = dot_of(&row, ii >> 16);
        if (c > 15u) art_dab(&px[j * W + i], c, light);
        if ((ii += u.step) >= round) ii -= round;
      }
      demo_poll();
    }
    HI(hi_done()); return;
  }
  for (int32_t j = most(0, -y); j < h && y + j < H; ++j) {
    DemoPixel *out = &px[(y + j) * W];
    const Row row = row_of(a, 0, j);
    // Split at the wrap before drawing. Only visit the visible part of each copy.
    if (row.wide) for (int32_t base = from - first + row.from; base < to; base += w) {
      const int32_t end = least(to, base + (int32_t)row.wide);
      for (int32_t x = most(from, base); x < end; ++x) {
        const uint32_t c = row_byte(&row,(uint32_t)(x-base));
        if (c > 15u) art_dab(&out[x], c, light);
      }
    }
    demo_poll();
  }
  HI(hi_done());
}
#define ALWAYS -1000000, 1000000
// The same strip, as big as the camera sees it. mid: the middle of one of its pictures, 1/256 dot
static void band(DemoPixel *px, const Art *a, int32_t mid, int32_t bottom, int32_t size, int32_t light) {
  if (size > 253 && size < 259) { strip(px, a, (int32_t)a->w / 2 - (mid >> 8), bottom - (int32_t)a->h, light, ALWAYS); return; }
  const int32_t wide = most((int32_t)a->w * size, 2048); int32_t x = rem_signed_word(mid,(uint32_t)wide); while (x > wide / 2) x -= wide; while (x < -wide / 2) x += wide;
#if TLFS_FIELD_RENDERER
  for (; x < W * 256 + wide / 2; x += wide) stretch(px, a, 0, x >> 8, bottom, size + 1, size, light);
}
static void lamp(DemoPixel *px, int32_t cx, int32_t cy, int32_t r, int32_t dark) {   // dark: what is left of the light outside
#if SCENE_STRIPS
  uint8_t *map=recording ? record_map(LAMP_MAP,0) : 0;
  if (recording && !map) return;
#endif
#else
  if(EXT_RECORD())while(x>EXT_XMIN*256-wide/2)x-=wide;
  for (; x < (EXT_RECORD()?EXT_XMAX:W) * 256 + wide / 2; x += wide) stretch(px, a, 0, x >> 8, bottom, size + 1, size, light);
}
static void lamp(DemoPixel *px, int32_t cx, int32_t cy, int32_t r, int32_t dark) {   // dark: what is left of the light outside
#if DOUBLE_ART
  uint8_t *map=recording ? record_map(LAMP_MAP,0) : 0;
  if (recording && !map) return;
#endif
#endif
  const int32_t rr = r * r, k = 65536 / rr;
  HI(hi_lamp(cx, cy, r, dark));
  for (int32_t y = 0; y < H; ++y) {
    for (int32_t x = 0; x < W; ++x) {
      const int32_t in = rr - (x - cx) * (x - cx) - (y - cy) * (y - cy) * 2, q = in > 0 ? in * k >> 8 : 0;
      const int level=dark + ((256 - dark) * least(q * 2, 256) >> 8);
#if TLFS_FIELD_RENDERER
#if SCENE_STRIPS
      if (map) map[y*W+x]=256-level;
      else
#endif
#else
#if DOUBLE_ART
      if (map) map[y*W+x]=256-level;
      else
#endif
#endif
      px[y * W + x] = (DemoPixel)PIX_SCALE(px[y * W + x],level);
    }
    demo_poll();
  }
  HI(hi_done());
}
static void rays(DemoPixel *px, int32_t cx, int32_t cy, uint32_t turn, uint32_t many, int32_t light) {   // light beams around a point
  for (int32_t y = 0; y < H; ++y) {
    const int32_t dy = y - cy, ay = dy < 0 ? -1 - dy : dy;
    for (int32_t x = 0; x < W; ++x) {
      const int32_t dx = x - cx, ax = dx < 0 ? -1 - dx : dx;
      const uint32_t i = (uint32_t)(least(ay, 39) * 96 + least(ax, 95));
      uint32_t a = angle_map[i >> 1] >> ((i & 1u) * 16u) & 0xFFFFu;
      if (dx < 0) a = 32768u - a;
      if (dy < 0) a = 65536u - a;
      const int32_t v = size_of((int32_t)((a * many + turn) & 65535u) - 32768) / 128;   // 0 to 256
      add(px,x,y,(clip((v - 100) * 4) * light >> 8));
      if ((x & 31) == 31) demo_poll();
    }
  }
}

// ---- Time ------------------------------------------------------------------------------------
#ifdef LIVE                                              // in the studio every project can have its own song
extern const uint32_t *live_beats; extern uint32_t live_beats_many;
static inline int32_t beat_at(uint32_t i) { return (int32_t)live_beats[i]; }
#undef BEATS
#define BEATS live_beats_many
#else
static inline int32_t beat_at(uint32_t i) { return (int32_t)(beat_ms[i >> 1] >> ((i & 1u) * 16u) & 0xFFFFu) * BEAT_STEP; }
#endif
static int32_t beat_now(const Sync *s) {
  const int32_t at = (int32_t)s->ms;
  uint32_t low = 0, high = BEATS;
  if (at <= beat_at(0)) return 0;
  if (at >= beat_at(BEATS)) return (int32_t)BEATS * 256 + (at - beat_at(BEATS)) / 4;   // the clock goes on when the music is over
  while (high - low > 1u) { const uint32_t mid = (low + high) / 2u; if (beat_at(mid) <= at) low = mid; else high = mid; }
  return (int32_t)low * 256 + (at - beat_at(low)) * 256 / (beat_at(low + 1u) - beat_at(low));
}
#define B(x) ((int32_t)((x) * 256))
static int32_t between(int32_t b, int32_t from, int32_t to) { return b <= from ? 0 : b >= to ? 256 : (b - from) * 256 / (to - from); }   // 0 to 256
static int32_t fade(int32_t b, int32_t from, int32_t to) { return smooth(between(b, from, to)); }

// ---- Effects ---------------------------------------------------------------------------------
enum {STAR_FX = 0, GLINT_FX = 6, HEART_FX = 15, NOTE_FX, NOTES_FX, SHOOTING_FX, RAIN_FX, WISPS_FX, BURST_FX, RING_FX};
static void twinkles(DemoPixel *px, const Sync *s, uint32_t many, int32_t rows, int32_t light) {   // here and there, always somewhere else
  for (uint32_t i = 0; i < many; ++i) {
    const uint32_t t = s->ms + i * 977u, turn = t / 1900u, frame = t % 1900u / 95u, h = hash(turn, i + 60u);
    if (frame < 6u) place(px, ART(effects), (h >> 20 & 1u) * 6u + frame, (int32_t)(h & 127u), (int32_t)((h >> 8) % (uint32_t)rows) + 10, light);
  }
}
#if MOVIE_DOUBLE
// A picture of the engine in a strip of a big picture: where stretch() would put it, and twice as big
static void stretch_big(DemoPixel *px, const Art *a, uint32_t frame, int32_t mid, int32_t bottom, int32_t zoom, int32_t light) {
  const int32_t wide = (int32_t)a->w * zoom >> 7, high = (int32_t)a->h * zoom >> 7, left = mid * 2 - wide / 2, top = bottom * 2 - high;
  if (wide <= 0 || high <= 0) return;
  for (int32_t y = 0; y < 24; ++y) {
    const int32_t v = strip_top + y * strip_step - top; if (v < 0 || v >= high) continue;
    const Row row = row_of(a, frame, v * (int32_t)a->h / high);
    for (int32_t x = most(left, 0); x < least(left + wide, 2 * W); ++x) { const uint32_t c = dot_of(&row, (x - left) * (int32_t)a->w / wide); DemoPixel *const o = px + y * 2 * W + x; if (c) *o = rgb888_paint(*o, c, 256, 0, light); }
  }
}
#endif
static void script(DemoPixel *px, int32_t b) {            // the effects of the story
  for (uint32_t i = 0; i < EFFECTS; ++i) {
    const Effect *e = &effect[i]; const int32_t age = b - e->beat, kind = e->kind, slow = kind == SHOOTING_FX ? 256 : kind == WISPS_FX ? 900 : 600;
    if (age < 0) break;
    if (age >= slow) continue;
    const int32_t part = age * 256 / slow, out = least((256 - part) * 3, 256);
    int32_t x = e->x, y = e->y + 10;
#if MOVIE_DOUBLE
    if (strip_big && kind < 12) { stretch_big(px, ART(effects), (uint32_t)(kind + part * 6 / 256), x, y, 256, 256); continue; }
#endif
    if (kind < 12) { place(px, ART(effects), (uint32_t)(kind + part * 6 / 256), x, y, 256); continue; }
    if (kind == HEART_FX || kind == NOTE_FX || kind == NOTES_FX || kind == WISPS_FX) { y -= part * 14 >> 8; x += sn((uint32_t)part * 5u) >> 13; }
    if (kind == SHOOTING_FX) { x -= part * 56 >> 8; y += part * 18 >> 8; }
    if (kind == RAIN_FX) y += part * 16 >> 8;
    const int32_t zoom = kind == BURST_FX || kind == RING_FX ? 110 + part * 2 : least(120 + part * 4, 256);
#if MOVIE_DOUBLE
    if (strip_big) { stretch_big(px, ART(effects), (uint32_t)kind, x, y + (((20 * zoom >> 8) - 20) / 2), zoom, out); continue; }
#endif
    // Less light is a dark spot on a bright sky, so in colour they fade away. The Studio's big picture is in colour as well.
#if COLOR_ART
    const int32_t clear = 1;
#elif defined(LIVE)
    const int32_t clear = hi_on != 0;
#else
    const int32_t clear = 0;
#endif
    if (clear) veil = out;
    stretch(px, ART(effects), (uint32_t)kind, x, y + (((20 * zoom >> 8) - 20) / 2), zoom, zoom, clear ? 256 : out);
    veil = 256;
  }
}

// ---- Sun, moon and more: the `sky` lines of the story ---------
static void heavens_above(DemoPixel *px, int32_t b, int32_t aside_x) {
  for (uint32_t i = 0; i < HEAVENS; ++i) {
    const Heaven *o = &heaven[i];
    if (b < o->from || b >= o->to) continue;
    const int32_t p = (b - o->from) * 256 / (o->to - o->from), see = least(least((b - o->from) / 2, (o->to - b) / 2), 256);
    const int32_t x = o->x0 + ((o->x1 - o->x0) * p >> 8) + aside_x, y = o->y0 + ((o->y1 - o->y0) * p >> 8);
    if (o->what <= 5 || (o->what >= 17 && o->what <= 19)) glow(px, x, y, 24, o->light * see >> 10);   // moons and suns shine
    veil = see; stretch(px, ART(heavens), (uint32_t)o->what, x, y + (15 * o->zoom >> 8), o->zoom, o->zoom, o->light); veil = 256;
  }
}

// ---- Letters that move -----------------------------------------------------------------------
typedef struct { int32_t x, y, see, zoom; } Move;       // where a letter goes, how much of it is there, and how big it is (256 = all)
static int32_t spring(int32_t p) { return p >= 256 ? 256 : 256 - ((256 - p) * (256 - p) >> 8) + (sn((uint32_t)p * 2u) * 70 >> 14); }   // 0 to 256, and a bit too far on the way
// age: since this letter came, in beats * 256. t: a clock. strong: how far it may go, 256 = 4 pixels.
static Move move_letter(uint32_t style, int32_t i, int32_t age, uint32_t t, int32_t strong) {
  Move m = {0, 0, least(most(age, 0) * 4, 256), 256};
  const uint32_t n = (uint32_t)i;
  switch (style) {
    case WAVE_TEXT: m.y = sn(t + n * 150u) * strong >> 21; break;
    case BOUNCE_TEXT: m.y = 1 - (size_of(sn(t + n * 110u)) * strong >> 20); break;
    case SHAKE_TEXT: { const uint32_t h = hash(n, t / 24u); m.x = (int32_t)(h % 3u) - 1; m.y = ((int32_t)((h >> 4) % 5u) - 2) * strong >> 8; break; }
    case TREMBLE_TEXT: m.y = (int32_t)((t / 20u + n) & 1u); m.x = (hash(n, t / 40u) & 3u) == 0u; break;
    case DROP_TEXT: m.y = -(256 - spring(age)) * strong >> 12; break;
    case SLIDE_TEXT: m.x = (256 - smooth(age / 2)) >> 2; break;
    case FADE_TEXT: m.see = least(most(age, 0), 256); m.y = sn(t / 3u + n * 120u) * strong >> 22; break;
    case SINK_TEXT: m.y = (smooth(age / 2) * strong >> 15) + ((int32_t)(hash(n, 4u) & 1u)); break;
    case POP_TEXT: m.zoom = most(spring(age), 1); m.y = sn(t + n * 150u) >> 13; break;
    case FLOAT_TEXT: m.see = least(most(age, 0), 256); m.y = -(least(age, 1400) / 130) + (sn(t / 2u + n * 170u) >> 13); m.x = sn(t / 3u + n * 90u) >> 13; break;
    case QUIVER_TEXT: {                                  // now and then one letter slips by one dot, and the others stand still
      const uint32_t h = hash(n + 7u, t / 110u);
      if (h % 11u == 0u) { const int32_t to = h >> 8 & 1u ? 1 : -1; if (h >> 9 & 1u) m.x = to; else m.y = to; }
      break;
    }
    default: break;
  }
  return m;
}
static void letter(DemoPixel *px, uint32_t frame, int32_t x, int32_t y, int32_t zoom, int32_t see) {
  if (see <= 0 || x <= -40 || x >= W + 40) return;
  veil = see; stretch(px, ART(letters), frame, x + ((int32_t)ART(letters)->w * zoom >> 9), y + ((int32_t)ART(letters)->h * zoom >> 8), zoom, zoom, 256); veil = 256;
}
static void shout(DemoPixel *px, const Sync *s, int32_t b) {   // the shouts of the story: big letters in the picture
  for (uint32_t k = 0; k < SHOUTS; ++k) {
    const Shout *o = &shouts[k];
    if (b < o->from || b >= o->to) continue;
    int32_t x = o->x; const int32_t left = least((o->to - b) * 2, 256);
    if (o->style == MARQUEE_TEXT) {                     // from right to left, slower in the middle
      const int32_t p = (b - o->from) * 256 / (o->to - o->from) - 128; int32_t wide = 0;
      for (uint32_t i = 0, c; (c = byte_at(TEXT_OF(o->text), i)); ++i) wide += (int32_t)byte_at(letter_widths, c - 1u);
      wide = wide * o->zoom >> 8;
      x = 64 - wide / 2 - (p * p / 128 * p / 128 + p) * (W + wide) / 512;
    }
    for (uint32_t i = 0, c; (c = byte_at(TEXT_OF(o->text), i)); ++i) {
      const Move m = move_letter(o->style == MARQUEE_TEXT ? WAVE_TEXT : (uint32_t)o->style, (int32_t)i, b - o->from - (int32_t)i * 24, s->ms, 512);
      const int32_t zoom = o->zoom * m.zoom >> 8;
      if (c > 1u && b - o->from >= (int32_t)i * 24) letter(px, c - 1u, x + m.x, o->y + m.y + ((o->zoom - zoom) * 9 >> 8), zoom, m.see * left >> 8);
      x += (int32_t)byte_at(letter_widths, c - 1u) * o->zoom >> 8;
    }
    demo_poll();
  }
}

// ---- Who speaks ------------------------------------------------------------------------------
static int32_t arrive(const Say *s, int32_t b) {       // 0 to 256: comes and goes, but not between two pages of the same speech
  return smooth(least(s->pages & 1u ? 256 : (b - (int32_t)s->from) * 2, s->pages & 2u ? 256 : ((int32_t)s->to - b) * 2));
}
static const Say *saying(int32_t b) {
  for (uint32_t i = 0; i < SAYS; ++i) if (b >= (int32_t)story[i].from && b < (int32_t)story[i].to) return &story[i];
  return 0;
}
static int32_t on_the_left(const Say *s, int32_t b) { return s->who == KOUZY && b >= B(160); }   // when both are in the picture, everybody has a side
static int32_t side(const Say *s) { return on_the_left(s, (int32_t)s->from) ? 21 : -21; }
static int32_t aside(int32_t b) {
  if (b < B(160)) return 0;
  // A quick reply gets one camera move. Avoid a stop in the middle of
  // the frame, or an unnecessary trip back if both portraits are on the right.
  const Say *last = 0;
  for (uint32_t i = 0; i < SAYS; ++i) {
    const Say *s = &story[i];
    if (s->from < B(160)) continue;
    if (s->who == NOBODY) {
      if (b < (int32_t)s->from) break;
      last = 0; continue;
    }
    if (last && (int32_t)s->from - (int32_t)last->to <= B(.6) && b < (int32_t)s->from + B(.5)) {
      const int32_t p = fade(b, (int32_t)last->to - B(.5), (int32_t)s->from + B(.5));
      return side(last) + (((side(s) - side(last)) * p + 128) >> 8);
    }
    if (b < (int32_t)s->from) break;
    if (b < (int32_t)s->to - B(.5)) return side(s) * arrive(s, b) / 256;
    last = s;
  }
  return last && b < (int32_t)last->to ? side(last) * arrive(last, b) / 256 : 0;
}
// Give the words at most the first quarter of their page to appear.
// Portrait nods and letters share the same clock, including on short replies.
static int32_t characters(const Say *s) {
  int32_t n = 0;
  for (uint32_t i = 0, c; (c = byte_at(TEXT_OF(s->text), i)); ++i) if (c != ' ' || s->look & LOOK_BIG) ++n;
  return n;
}
static int32_t letter_step(const Say *s, int32_t count) {   // big letters with a place of their own hit at once
  return most(1, least(s->look & LOOK_BIG ? s->look >> 9 ? 8 : 28 : 16, (int32_t)(s->to - s->from) / (4 * most(1, count))));
}
static int32_t speaks(const Say *s, int32_t b) {
  const int32_t n = characters(s), since = b - (int32_t)s->from;
  return since >= 0 && since < n * letter_step(s, n) && (uint32_t)since % 96u < 40u;
}
static void portrait(DemoPixel *px, int32_t b) {
  const Say *s = saying(b);
  if (!s || s->who == NOBODY) return;
  const int32_t in = arrive(s, b);
  const int32_t left = on_the_left(s, b);
  const int32_t w = 42, x = left ? -w - 2 + (in * (w + 4) >> 8) : W + 2 - (in * (w + 4) >> 8), y = 4;
#if TLFS_FIELD_RENDERER
#if SCENE_STRIPS
  if (demo_recording()) rectangle(GRADIENT,x,y,x+w,y+39,24,63,39);
  else
#endif
#else
#if DOUBLE_ART
  if (demo_recording()) rectangle(GRADIENT,x,y,x+w,y+39,24,63,39);
  else
#endif
#endif
  for (int32_t j = 0; j <= 38; ++j) for (int32_t i = most(0, -x); i < w && x + i < W; ++i) px[(y + j) * W + x + i] = (DemoPixel)PIX_GRAY(24+j);
  HI(hi_box(x, y, x + w, y + 39, 24, 62); hi_done());
  demo_poll();
  const int32_t x0 = most(x, 0), x1 = least(x + w, W), nod = speaks(s, b);
  // Pictures end at the frame: at the sides by x0 and x1, below by drawing the edge again.
  if (s->who == VOICE) { blit(px, ART(voice), 0, x, y, 256, x0, x1); return; }
  ceiling = y;
  if (s->who == KOUZY) blit(px, ART(kouzy_faces), s->face, x, y + nod, 256, x0, x1);
  else blit(px, s->who == CUTIEDOT ? ART(cutiedot_faces) : ART(friend_faces), s->face, x, y + nod, 256, x0, x1);
  ceiling = 0;
  blit(px, ART(frame_face), s->who == KOUZY ? 0u : s->who == CUTIEDOT ? 1u : 3u, x - 2, y - 2, 256, 0, W);
#if TLFS_FIELD_RENDERER
#if SCENE_STRIPS
  if (demo_recording()) rectangle(SCALE,x0,45,x1,H,64,0,0);
  else
#endif
#else
#if DOUBLE_ART
  if (demo_recording()) rectangle(SCALE,x0,45,x1,H,64,0,0);
  else
#endif
#endif
  for (int32_t i = x0; i < x1; ++i) for (int32_t j = 45; j < H; ++j) px[j * W + i] = (DemoPixel)PIX_SCALE(px[j * W + i],64);
}

// Whoever speaks acts it out. Returns 0 if they have nothing to say, and somebody else has to draw them.
// Nobody freezes while speaking. A pose is one picture, and it comes alive by moving its rows: he breathes in, and first the
// chest goes up by a dot, then the head, then the halo. Only whole dots, so faces stay sharp. The tail leans to one side and the other.
enum {HALO_ROWS = 8, NECK = 27, WAIST = 33, TAIL_TOP = 24, TAIL_COLUMNS = 14};
#define MOOD(breath, wag, swing) ((breath) | (wag) << 8 | (swing) << 16)   // breaths and wags in 16 beats, and how far the tail swings
static const uint32_t moods[2][12] FLASH = {
  // calm, laughing, surprised, smug, scared, angry, curious, sad, excited, shy, sleepy, jumping
  {MOOD(4, 4, 1), MOOD(16, 16, 2), MOOD(8, 0, 0), MOOD(4, 6, 2), MOOD(24, 0, 0), MOOD(10, 12, 1), MOOD(5, 8, 1), MOOD(3, 0, 0), MOOD(12, 20, 2), MOOD(6, 5, 1), MOOD(2, 2, 1), MOOD(0, 0, 0)},
  // waving, laughing, surprised, loving, curious, worried, winking, determined, starry, shy, sleepy, jumping
  {MOOD(6, 16, 2), MOOD(16, 16, 2), MOOD(8, 0, 0), MOOD(4, 10, 2), MOOD(5, 8, 1), MOOD(12, 0, 0), MOOD(5, 12, 2), MOOD(8, 8, 1), MOOD(10, 20, 2), MOOD(6, 5, 1), MOOD(2, 2, 1), MOOD(0, 0, 0)}};
static int32_t lift(int32_t b, uint32_t pace) { return pace && sn((uint32_t)b * pace / 4u) > 0; }
static void alive(DemoPixel *px, const Art *a, uint32_t frame, int32_t mid, int32_t bottom, int32_t light, int32_t b, uint32_t mood, int32_t accent) {
  const int32_t w = (int32_t)a->w, h = (int32_t)a->h, left = mid - w / 2, top = bottom - h;
  const uint32_t pace = mood & 255u; const int32_t late = 240 / (int32_t)(pace + 2u), chest = lift(b, pace), head = most(lift(b - late, pace), accent), halo = most(lift(b - late * 3, pace), accent), swing = (int32_t)(mood >> 16 & 255u) * sn((uint32_t)b * (mood >> 8 & 255u) / 4u);
  HI(hi_clip(0, -99, W, H); for (int32_t j = -1; j < h; ++j) {
    const int32_t row = j + (j < HALO_ROWS ? halo : j < NECK ? head : j < WAIST ? chest : 0), lean = j > TAIL_TOP ? swing * (h - j) / ((h - TAIL_TOP) * 47) : 0, tail = lean ? TAIL_COLUMNS : 0;
    if (row < 0) continue;
    if (tail) hi_image(a, 0, frame, 0, row, tail, 1, EX(mirror ? left + w - tail : left) + (mirror ? -lean : lean) * eye.size / 256, EY(top + j), tail * eye.size, eye.size, light, 256, mirror ? 1u : 0u);
    hi_image(a, 0, frame, tail, row, w - tail, 1, EX(mirror ? left : left + tail), EY(top + j), (w - tail) * eye.size, eye.size, light, 256, mirror ? 1u : 0u);
  });
  if (filtered_transform(EX(left), EY(top-1), w*eye.size, (h+1)*eye.size, w, h+1)) {
    FilterImage in = {.art=a, .frame=frame, .w=w, .h=h+1, .mirror=mirror, .alive=1, .chest=chest, .head=head, .halo=halo, .swing=swing};
    filtered_image(px, &in, EX(left), EY(top-1), w*eye.size, (h+1)*eye.size, light, 256, 0, 0, W);
    HI(hi_done()); return;
  }
  const Span v = eye.on ? seen(top - 1, h + 1, eye.y, H) : (Span){most(top - 1, 0), least(top + h, H), most(1 - top, 0) << 16, 65536}, u = eye.on ? seen(left, w, eye.x, W) : (Span){most(left, 0), least(left + w, W), most(0, -left) << 16, 65536};
  int32_t jj = v.from;
  for (int32_t y = v.first; y < v.last; ++y, jj += v.step) {
    const int32_t j = least(jj >> 16, h) - 1, row = j + (j < HALO_ROWS ? halo : j < NECK ? head : j < WAIST ? chest : 0);
    const int32_t lean = j > TAIL_TOP ? swing * (h - j) / ((h - TAIL_TOP) * 12000) : 0;
    if (row < 0) continue;
    const Row line = row_of(a, frame, row); int32_t ii = u.from;
    for (int32_t i = u.first; i < u.last; ++i, ii += u.step) {
      const int32_t k = least(ii >> 16, w - 1); int32_t x = mirror ? w - 1 - k : k;
      if (lean && x < TAIL_COLUMNS) { x -= lean; if (x < 0) continue; }
      const uint32_t c = dot_of(&line, x);
      if (c > 15u) dab(&px[y * W + i], c, light);
    }
    if (y & 1) demo_poll();
  }
  HI(hi_done());
}
static int32_t act(DemoPixel *px, uint32_t who, int32_t x, int32_t bottom, int32_t b, int32_t light) {
  const Say *s = saying(b);
  if (!s || s->who != who || !s->pose) return 0;
  const int32_t since = s->pages & 1u ? 999 : b - (int32_t)s->from, up = since < 160 ? sn((uint32_t)since * 512u / 160u) * 4 >> 14 : 0;   // a little hop when it starts
  const int32_t shiver = who == KOUZY && s->pose == 5u ? (b >> 4 & 1) : 0;
  // Keep the chosen expression. A spoken syllable lifts the head and halo
  // together, but never changes a frightened, sleepy or airborne face.
  const int32_t quiet = s->pose == 11u || s->pose == 12u ||
    (who == KOUZY && (s->pose == 5u || s->pose == 8u)) ||
    (who == CUTIEDOT && s->pose == 6u);
  const int32_t accent = !quiet && speaks(s, b);
  alive(px, who == KOUZY ? ART(kouzy_poses) : ART(cutiedot_poses), s->pose - 1u, x + shiver, bottom - up, light, b, moods[who == CUTIEDOT][s->pose - 1u], accent);
  return 1;
}

static const Sync *music; static int32_t beat;           // now

// Listening is acting, too. The front sheets already have their own
// tiny ear movements and blinks; hold the eyes open between those blinks.
static void idle_front(DemoPixel *px, uint32_t who, int32_t x, int32_t bottom, int32_t light) {
  place(px, who == KOUZY ? ART(kouzy_front) : ART(cutiedot_front),
        acting_idle_frame(music->ms, who == CUTIEDOT), x, bottom, light);
}
static int32_t listen(DemoPixel *px, uint32_t who, int32_t x, int32_t bottom, int32_t b) {
  const Say *s = saying(b);
  if (!s || s->who == who || s->who == NOBODY) return 0;
  const int32_t age = b - (int32_t)s->from;
  int32_t pose = -1;
  // Delayed reactions rather than copying the speaker or changing every beat.
  if (age >= B(.65) && age < B(1.8)) {
    if (who == KOUZY && b >= B(193) && b < B(198)) pose = 2;  // surprised
    else if (who == CUTIEDOT && b >= B(234) && b < B(238)) pose = 3; // loving
    else if (who == KOUZY && b >= B(238.5) && b < B(243)) pose = 9; // shy
    else if (b >= B(243.5) && b < B(249)) pose = 8; // excited for the encore
  }
  if (pose >= 0) alive(px, who == KOUZY ? ART(kouzy_poses) : ART(cutiedot_poses),
    (uint32_t)pose, x, bottom, 256, b, moods[who == CUTIEDOT][pose], 0);
  else idle_front(px, who, x, bottom, 256);
  return 1;
}

// ---- The world -------------------------------------------------------------------------------
static inline int32_t cell(int32_t x, int32_t y) { return x < 0 || x >= WORLD_W || y < 0 || y >= WORLD_H ? 0 : (int32_t)byte_at(world_cells, (uint32_t)(y * WORLD_W + x)); }
static uint32_t way;                                    // how he goes there: WALK, TROT, RUN, FLEE
static int32_t walked(int32_t b, int32_t *moving) {     // where Kouzy is, in pixels
  uint32_t i = 0;
  while (i + 1u < STEPS && b >= (int32_t)walk[i + 1u].beat) ++i;
  const int32_t x = (int32_t)walk[i].x;
  *moving = 0; way = walk[i].how;
  if (i + 1u >= STEPS || b < (int32_t)walk[i].beat) return x;
  const int32_t there = (int32_t)walk[i + 1u].x, far = (int32_t)(walk[i + 1u].beat - walk[i].beat);
  *moving = there != x;
  return x + (there - x) * (b - (int32_t)walk[i].beat) / far;
}
static void tiles_at(DemoPixel *px, int32_t camx, int32_t camy, int32_t light) {
  const int32_t top = eye.on ? (eye.y > 0 ? -(eye.y / eye.size) - 1 : -eye.y / eye.size) : 0, low = eye.on ? (H * 256 - eye.y) / eye.size : H - 1;
  for (int32_t ty = (camy + top) >> 4; ty <= (camy + low) >> 4; ++ty) for (int32_t tx = (camx + eye.left) >> 4; tx <= (camx + eye.right - 1) >> 4; ++tx) {
    const int32_t c = cell(tx, ty);
    if (c) blit(px, ART(tiles), (uint32_t)c - 1u, tx * 16 - camx, ty * 16 - camy, light, 0, W);
  }
}
static void fly_notes(DemoPixel *px, const Sync *s, uint32_t voice, int32_t x, int32_t y, int32_t drift) {   // a note for a note
  const int32_t age = s->voice_since[voice];
  if (age >= 900) return;
  // Keep each note's silhouette through its flight. The next onset chooses a new one.
  // Count 9.984 ms audio blocks, since voice_since uses 10 per block.
  const uint32_t onset = (s->ms * 1000u + 4992u) / 9984u - (uint32_t)age / 10u;
  const int32_t light = least(256, (900 - age) / 2);
  place(px, onset & 32u ? ART(notes) : ART(note), 0, x + (age * drift >> 7) + (sn((uint32_t)age) >> 12), y - age / 48, light);
}
static uint32_t breath(int32_t b) {                     // half a beat for every picture
  static const uint32_t order[] FLASH = {0, 1, 2, 5, 4, 7, 1, 3, 5, 2, 4, 6};
  return order[(uint32_t)(b >> 7) % 12u];
}
static void play(DemoPixel *px, const Sync *s, int32_t b, int32_t x, int32_t bottom) {   // he bows a little with every note
  place(px, ART(kouzy_play), breath(b), x + (s->voice_since[1] < 130), bottom, 256);
  fly_notes(px, s, 1, x + 22, bottom - 31, 2);
}
// His tune: it was in his tail all the time. After it he holds the clarinet until the two of them agree.
static void clarinet(DemoPixel *px, const Sync *s, int32_t b, int32_t x, int32_t bottom) {
  static const uint32_t steps[][2] FLASH = {   // until this beat, this picture: 0-7 pull, 8-15 ready
    {(uint32_t)B(165.6), 0}, {(uint32_t)B(166.1), 1}, {(uint32_t)B(166.7), 2}, {(uint32_t)B(167.1), 3}, {(uint32_t)B(167.7), 4}, {(uint32_t)B(168.5), 5}, {(uint32_t)B(169), 7}, {(uint32_t)B(169.4), 10},
    {(uint32_t)B(169.7), 11}, {(uint32_t)B(170), 12}, {(uint32_t)B(175.2), 99}, {(uint32_t)B(176), 14}, {(uint32_t)B(183.2), 9}, {(uint32_t)B(187.5), 8},
    {(uint32_t)B(190.4), 9}, {(uint32_t)B(191), 10}, {(uint32_t)B(191.5), 11}, {(uint32_t)B(1000), 99}};
  uint32_t i = 0;
  while (i + 1u < sizeof steps / sizeof steps[0] && b >= (int32_t)steps[i][0]) ++i;
  const uint32_t p = steps[i][1];
  if (p == 99u) { play(px, s, b, x, bottom); return; }
  const int32_t since = i ? b - (int32_t)steps[i - 1u][0] : 999, up = (p == 5u || (p == 9u && b < B(184))) && since < 160 ? sn((uint32_t)since * 512u / 160u) * 4 >> 14 : 0;   // tadaa, and: huh?!
  place(px, p < 8u ? ART(kouzy_pull) : ART(kouzy_ready), p & 7u, x, bottom - up, 256);
}
// Hers. It was all around him the whole time. She is drawn mirrored, so that she looks at him.
static void her_play(DemoPixel *px, const Sync *s, int32_t b, int32_t x, int32_t bottom) {
  place(px, ART(cutiedot_play), breath(b + B(1.5)), x - (s->voice_since[0] < 130), bottom, 256);
  fly_notes(px, s, 0, x - 22, bottom - 31, -2);
}
static void flute(DemoPixel *px, const Sync *s, int32_t b, int32_t x, int32_t bottom) {
  static const uint32_t steps[][2] FLASH = {   // until this beat, this picture: 0-7 pull, 8-15 ready
    {(uint32_t)B(178.2), 98}, {(uint32_t)B(178.4), 0}, {(uint32_t)B(178.7), 1}, {(uint32_t)B(178.9), 2}, {(uint32_t)B(179.1), 3}, {(uint32_t)B(179.4), 4}, {(uint32_t)B(180.1), 5}, {(uint32_t)B(180.4), 6}, {(uint32_t)B(180.7), 10}, {(uint32_t)B(181), 11},
    {(uint32_t)B(183.3), 99}, {(uint32_t)B(183.6), 11}, {(uint32_t)B(184.4), 10}, {(uint32_t)B(185.5), 9}, {(uint32_t)B(186.4), 8}, {(uint32_t)B(187.5), 9}, {(uint32_t)B(187.9), 8}, {(uint32_t)B(188.2), 9}, {(uint32_t)B(188.4), 10}, {(uint32_t)B(188.7), 13},
    {(uint32_t)B(189), 12}, {(uint32_t)B(1000), 99}};
  uint32_t i = 0;
  while (i + 1u < sizeof steps / sizeof steps[0] && b >= (int32_t)steps[i][0]) ++i;
  const uint32_t p = steps[i][1];
  if (p == 99u) { her_play(px, s, b, x, bottom); return; }
  if (p == 98u) {   // first she waves
    if (!act(px, CUTIEDOT, x, bottom, b, 256)) idle_front(px, CUTIEDOT, x, bottom, 256);
    return;
  }
  const int32_t since = i ? b - (int32_t)steps[i - 1u][0] : 999, up = p == 5u && since < 160 ? sn((uint32_t)since * 512u / 160u) * 4 >> 14 : 0;   // tadaa
  place(px, p < 8u ? ART(cutiedot_pull) : ART(cutiedot_ready), p & 7u, x, bottom - up, 256);
}
static void close_up(DemoPixel *px, const Sync *s, int32_t b) {   // the clarinet is small, so there is a second picture of it
  const int32_t in = smooth(least((b - B(170.3)) * 2, (B(173.8) - b) * 2)), left = W + 2 - (in * 48 >> 8);
  if (in <= 0) return;
#if TLFS_FIELD_RENDERER
#if SCENE_STRIPS && CAMERA_STRIPS
  const int view_before=screen_overlay;
  if(recording)screen_overlay=OVERLAY_CENTER;
#endif
#if SCENE_STRIPS
  if (recording) rectangle(GRADIENT,left,4,left+42,43,20,59,39);
  else
#endif
#else
#if DOUBLE_ART && ILI_FULLSCREEN && !ILI_EXACT
  const int view_before=screen_overlay;
  if(recording)screen_overlay=61;
#endif
#if DOUBLE_ART
  if (recording) rectangle(GRADIENT,left,4,left+42,43,20,59,39);
  else
#endif
#endif
  for (int32_t j = 4; j < 43; ++j) for (int32_t i = left; i < least(left + 42, W); ++i) px[j * W + i] = (DemoPixel)PIX_GRAY(16+j);
  HI(hi_box(left, 4, left + 42, 43, 20, 58); hi_done());
  demo_poll();
  blit(px, ART(kouzy_solo), breath(b), left, 4 + (s->voice_since[1] < 130), 256, 0, W);
  blit(px, ART(frame_face), 0, left - 2, 2, 256, 0, W);
#if TLFS_FIELD_RENDERER
#if SCENE_STRIPS && CAMERA_STRIPS
  screen_overlay=view_before;
#endif
#else
#if DOUBLE_ART && ILI_FULLSCREEN && !ILI_EXACT
  screen_overlay=view_before;
#endif
#endif
  fly_notes(px, s, 1, left - 4, 24, -4);
}
// "Is somebody following me?" Three times he looks the wrong way while somebody looks out on the other side. The fourth time he does not.
static uint32_t looks_around(int32_t b) {
  static const uint32_t steps[][2] FLASH = {   // until this beat, this picture: 1 and 6 look right, 3 and 4 left, 5: h-huh?
    {(uint32_t)B(119.8), 0}, {(uint32_t)B(120), 3}, {(uint32_t)B(121.3), 4}, {(uint32_t)B(121.5), 2}, {(uint32_t)B(126.2), 6}, {(uint32_t)B(126.5), 7}, {(uint32_t)B(126.8), 3}, {(uint32_t)B(128.3), 4}, {(uint32_t)B(128.5), 2}, {(uint32_t)B(130), 1},
    {(uint32_t)B(137.1), 0}, {(uint32_t)B(137.3), 3}, {(uint32_t)B(138.5), 4}, {(uint32_t)B(142.3), 2}, {(uint32_t)B(142.6), 7}, {(uint32_t)B(143.3), 1}, {(uint32_t)B(1000), 5}};
  uint32_t i = 0;
  while (i + 1u < sizeof steps / sizeof steps[0] && b >= (int32_t)steps[i][0]) ++i;
  return steps[i][1];
}
// Two pictures in one: his legs walk, and his head looks around in its own time.
static void sightseeing(DemoPixel *px, uint32_t step, uint32_t look, int32_t mid, int32_t bottom) {
  const int32_t top = bottom - (int32_t)ART(kouzy_stroll)->h, before = ceiling;
  ceiling = most(top + 27, 0); place(px, ART(kouzy_stroll), step, mid, bottom, 256); ceiling = before;
  place(px, ART(kouzy_sights), look, mid, bottom, 256);
}
static void petals(DemoPixel *px, const Sync *s, int32_t scroll, int32_t many) {
  for (int32_t i = 0; i < many; ++i) {
    const uint32_t h = hash((uint32_t)i, 5u); const int32_t fall = (int32_t)(s->ms / (24u + (h & 15u)) + (h >> 8)) & 63;
    const int32_t x = ((int32_t)(h >> 4 & 255u) - scroll + (sn(s->ms / 3u + h) >> 11) - (int32_t)(s->ms >> 6)) & 127;
    add(px, x, fall - 8, 150); add(px, x + 1, fall - 8, 90);
  }
}
// ---- Curtain ---------------------------------------------------------------------------------
// The theatre. What has been drawn is on its stage. `near`: 0 = the whole curtain can be seen, 256 = we are through it.
// The curtain is closer than the stage, so it grows faster. open: 0 = closed, 256 = tied back.
static void theatre(DemoPixel *px, int32_t open, int32_t near) {
  if (near >= 256) return;
  const int32_t z = 256 + near * 350 / 256, inv = 65536 / z, size_ = least(168 * z >> 8, 256), back = 65536 / size_;
  const int32_t down = 5120 * (z - 256) / z * 606 / 350;  // the row of the curtain that is at the top, * 256
  const uint32_t frame = (uint32_t)least(open * 8 >> 8, 7);
#if TLFS_FIELD_RENDERER
#if SCENE_STRIPS && CAMERA_STRIPS
  if(recording){
    // Reproject the already planned stage layers, then draw both curtain
    // sheets at their actual native output coordinates (as Studio does).
    record_theatre(size_);
    rectangle(SOLID,0,0,W,((6*256-down)*z>>16)+1,0,0,0);
    FilterImage a={.art=ART(stage),.frame=frame,.w=56,.h=48};
    filtered_image(px,&a,64*256-56*z+z/3,-(down*z>>8),56*z,48*z,256,256,0,0,W);
    a.mirror=1;
    filtered_image(px,&a,64*256-z/3,-(down*z>>8),56*z,48*z,256,256,0,0,W);
    return;
  }
#endif
#else
#if DOUBLE_ART && ILI_FULLSCREEN
  if(recording){
    // Reproject the already planned stage layers, then draw both curtain
    // sheets at their actual native output coordinates (as Studio does).
    record_theatre(size_);
    rectangle(SOLID,0,0,W,((6*256-down)*z>>16)+1,0,0,0);
    FilterImage a={.art=ART(stage),.frame=frame,.w=56,.h=48};
    filtered_image(px,&a,64*256-56*z+z/3,-(down*z>>8),56*z,48*z,256,256,0,0,W);
    a.mirror=1;
    filtered_image(px,&a,64*256-z/3,-(down*z>>8),56*z,48*z,256,256,0,0,W);
    return;
  }
#endif
#endif
  REQUIRE_CANVAS();
  HI(hi_zoom(size_); hi_box(0, 0, W, ((6 * 256 - down) * z >> 16) + 1, 0, 0); hi_clip(0, -99, W, H); hi_image(ART(stage), 0, frame, 0, 0, 56, 48, 64 * 256 - 56 * z + z / 3, -(down * z >> 8), 56 * z, 48 * z, 256, 256, 0); hi_image(ART(stage), 0, frame, 0, 0, 56, 48, 64 * 256 - z / 3, -(down * z >> 8), 56 * z, 48 * z, 256, 256, 1));
  const uint32_t *from = (const uint32_t *)(const void *)px;
#if DOUBLE_ART
  detail_clear();
#endif
  LEND_OLD(0);
  for (uint32_t i = 0; i < PICTURE_WORDS; ++i) old[i] = from[i];
  for (int32_t y = 0; y < H; ++y) {
    const int32_t v = most(H - ((H - y) * back >> 8), 0), v1 = least(v + 1, H - 1), r = (down + y * inv) >> 8;
    const Row row = row_of(ART(stage), frame, r);
    demo_poll();
    for (int32_t d = 0; d < 64; ++d) {                  // from the middle to both sides
      const int32_t c = 55 - (d * inv >> 8), u = d * back >> 8; const uint32_t cloth = c < 0 ? SAMPLE_OPAQUE : dot_of(&row, c);
      if (d == 32) demo_poll();
      for (int32_t side = 0; side < 2; ++side) {
        DemoPixel *o = &px[y * W + (side ? 64 + d : 63 - d)];
        if ((cloth & SAMPLE_OPAQUE) != SAMPLE_OPAQUE) {
          const int32_t x = side ? 64 + u : 63 - u, x1 = side ? least(x + 1, W - 1) : most(x - 1, 0);
          *o = u > 63 || r < 6 ? 0 :       // beside the stage and above the rod it is dark
                size_ == 256 ? (DemoPixel)was(x, y) : (DemoPixel)PIX_AVG4(was(x,v),was(x1,v),was(x,v1),was(x1,v1));
        }
        if (cloth > 15u) dab(o, cloth, 256);
      }
    }
  }
  HI(hi_done());
}
static void ring(DemoPixel *px, int32_t cx, int32_t cy, int32_t age) {   // a call through the mist
  if (age < 0 || age > 1500) return;
  const int32_t r = age / 16 + 2, v = (1500 - age) / 9;
  // Outside r+2 the squared distance is already beyond the outer band.
  // Scan only the clipped bounding box, and step x^2 with 2*x+1.
  const int32_t left=most(0,cx-r-1), right=least(W,cx+r+2);
  const int32_t rr=r*r;
  for (int32_t y = 0; y < H; ++y) {
    const int32_t dy=y-cy;
    if (size_of(dy)<=r+1 && left<right) {
      int32_t dx=left-cx, distance=dx*dx+dy*dy-rr;
      for (int32_t x=left; x<right; ++x) {
        unsigned d=ring_band((unsigned)size_of(distance),(unsigned)r);
        if (d<4) add(px,x,y,v*(4-(int32_t)d)/4);
        distance+=2*dx+1; ++dx;
      }
    }
    demo_poll();
  }
}
static inline int32_t mist_sample(int32_t x,int32_t y,int32_t deep,int32_t wave,uint32_t t,int32_t thick) {
  return most(0,deep+((sn((uint32_t)(x*9+wave)+t)+sn((uint32_t)(x*5+y*22)-t*2u))>>9))*thick>>8;
}
static void mist(DemoPixel *px, const Sync *s, int32_t thick) {
#if TLFS_FIELD_RENDERER
#if SCENE_STRIPS
  uint8_t *map=recording ? record_map(MIST_MAP,0) : 0;
  if (recording && !map) return;
#endif
#else
#if DOUBLE_ART && ILI_EXTENDED
  if (recording) {record_mist_extended(s->ms/20u,thick);return;}
#endif
#if DOUBLE_ART
  uint8_t *map=recording ? record_map(MIST_MAP,0) : 0;
  if (recording && !map) return;
#endif
#endif
  const uint32_t t = s->ms / 20u;
  for (int32_t y = 0; y < H; ++y) {
    const int32_t deep = 60 + y * 4, wave = sn(t + (uint32_t)y * 30u) >> 7;
#if SCENE_STRIPS || DOUBLE_ART
    if(map && !((uintptr_t)map&3u) && (unsigned)thick<=256u) {
      _Static_assert(W%4==0,"word-aligned mist row");
      uint8_t *row=__builtin_assume_aligned(map+y*W,4);
      for(int32_t x=0;x<W;x+=4) {
        uint32_t a=(uint32_t)least(mist_sample(x,y,deep,wave,t,thick),240);
        uint32_t b=(uint32_t)least(mist_sample(x+1,y,deep,wave,t,thick),240);
        uint32_t c=(uint32_t)least(mist_sample(x+2,y,deep,wave,t,thick),240);
        uint32_t d=(uint32_t)least(mist_sample(x+3,y,deep,wave,t,thick),240);
        uint32_t packed=a|(b<<8)|(c<<16)|(d<<24);
        __builtin_memcpy(row+x,&packed,4);
        if(!(x&63))demo_poll();
      }
      continue;
    }
#endif
    for (int32_t x = 0; x < W; ++x) {
      const int32_t m = mist_sample(x,y,deep,wave,t,thick);
#if TLFS_FIELD_RENDERER
#if SCENE_STRIPS
      if (map) { map[y*W+x]=least(m,240); if (!(x&63)) demo_poll(); continue; }
#endif
#else
#if DOUBLE_ART
      if (map) { map[y*W+x]=least(m,240); if (!(x&63)) demo_poll(); continue; }
#endif
#endif
      DemoPixel *o = &px[y * W + x]; *o = (DemoPixel)(
#if COLOR_ART
      PIX_MIX_GRAY(*o,165,least(m,240),256)
#else
      *o + ((165 - *o) * least(m, 240) >> 8)
#endif
    );
      if ((x & 63) == 63) demo_poll();
    }
  }
}
// The night before the game: soft hills, and he is still on four legs. x is on the way, 64 is where he hears the voice.
static int32_t mound(int32_t x) {                        // how high the ground is
  if (x > 4 && x < 80) return 0;
  const int32_t k = rem_signed_word(x+88*4+8,88u);               // one hill he comes from, and more where he goes
  return ((16384 - cs((uint32_t)(k * 1024 / 88))) * 11 + 16384) >> 15;
}
static void night_ground(DemoPixel *px, int32_t way_, int32_t y, int32_t light) {
#if TLFS_FIELD_RENDERER
#if SCENE_STRIPS
#if ST_RGBA
  REQUIRE_CANVAS(); // direct RGBA ground has no byte palette
#endif
  uint8_t *map=recording ? record_map(GROUND_MAP,light) : 0;
  if (recording && (!map || !ART(ground)->palette || color_texel(0,ART_PAL(ART(ground))))) { demo_fallback(); return; }
#endif
#else
#if DOUBLE_ART && ILI_EXTENDED
  if (recording) {record_ground_extended(way_,y,light);return;}
#endif
#if DOUBLE_ART
  uint8_t *map=recording ? record_map(GROUND_MAP,light) : 0;
  if (recording && (!map || ART_PAL(ART(ground))[0])) { demo_fallback(); return; }
#endif
#endif
  HI(hi_clip(0, -99, W, H); hi_group(light); for (int32_t i = eye.left; i < eye.right; ++i) {
    const int32_t x = way_ + i, k = rem_signed_word(x+88*4+8,88u), up = x > 4 && x < 80 ? 0 : (16384 - cs((uint32_t)(k * 1024 / 88))) * 11 / 128;
    hi_image(ART(ground), 0, 0, (int32_t)((uint32_t)(x + 344 * 4 + 200) % ART(ground)->w), 0, 1, (int32_t)ART(ground)->h, EX(i), EY(y) - up * eye.size / 256, eye.size, (int32_t)ART(ground)->h * eye.size, light, 256, 0);
  } hi_group(-1));
  const Span v = seen(y - 11, 200, eye.y, H), u = seen(eye.left - 2, eye.right - eye.left + 4, eye.x, W); int32_t jj = v.from;
  int32_t across[W], high[W]; int32_t ii = u.from;   // the hills once for all rows: what of the picture is here, and how high
  for (int32_t i = u.first; i < u.last; ++i, ii += u.step) { const int32_t x = way_ + eye.left - 2 + (ii >> 16); high[i] = mound(x); across[i] = (int32_t)((uint32_t)(x + 344 * 4 + 200) % ART(ground)->w); if (!(i & 31)) demo_poll(); }
  for (int32_t j = v.first; j < v.last; ++j, jj += v.step) {
    int32_t is = -99; Row row = {0};
    for (int32_t i = u.first; i < u.last; ++i) {
      const int32_t deep = least((jj >> 16) - 11 + high[i], (int32_t)ART(ground)->h - 1);
      if (i == 64) demo_poll();
      if (deep < 0) continue;
      if (deep != is) { row = row_of(ART(ground), 0, deep); is = deep; }
#if TLFS_FIELD_RENDERER
#if SCENE_STRIPS
      if (map) {
        const unsigned offset=across[i]-row.from;
        if (offset<row.wide) map[j*W+i]=byte_at(row.data,row.at+offset);
        continue;
      }
#endif
#else
#if DOUBLE_ART
      if (map) {
        const unsigned offset=across[i]-row.from;
        if (offset<row.wide) map[j*W+i]=byte_at(row.data,row.at+offset);
        continue;
      }
#endif
#endif
      const uint32_t c = dot_of(&row, across[i]);
      if (c > 15u) dab(&px[j * W + i], c, light);
    }
    demo_poll();
  }
  HI(hi_done());
}
// ---- Layers ----------------------------------------------------------------------------------
// The scenes come from the Fox studio (overture/studio/overture.fox.json). They are made of layers: pictures of art/, foxes, words, and the
// pieces of code below. studio/layers.js gives them their names and says what x, y, turn, start and so on mean for each.
static int32_t whole_(int32_t v) { return v >> 8; }
static int32_t share(int32_t v) { return v / 100; }      // percent of the studio (* 256) to 0 .. 256
// The world: he walks, and everything else goes by. The first layer of this kind that is drawn finds out where he is.
static struct { int32_t for_, wx, moving, foot, jump, rise, camx, camy, fx, fy, pose, day, night, open, light; uint32_t how; } at;
static struct { int32_t pan, solo; } hall;
#define WOOD (beat >= B(108) && beat < B(160))
#define CLEARING (beat >= B(160))
static void world_light(int32_t day, int32_t night, int32_t open) {
  at.day = day; at.night = night; at.open = open; at.light = CLEARING ? 150 + (open * 90 >> 8) : day - (night * (day - 120) >> 8);
}
static void where(void) {
  if (at.for_ == beat + 1) return;
  const int32_t b = beat; at.for_ = b + 1;
  const int32_t wx = walked(b, &at.moving), i = least(wx, WORLD_W * 16 - 2) >> 1; at.wx = wx; at.how = way;
  const uint32_t p = world_path[i], q = world_path[least(i + 1, WORLD_W * 8 - 1)];
  at.foot = (wx & 1 ? (int32_t)((p & 255u) + (q & 255u)) / 2 : (int32_t)(p & 255u)); at.jump = (int32_t)(p >> 16 & 255u); at.pose = (int32_t)(p >> 24);
  const int32_t climb = (int32_t)(world_path[most(i - 3, 0)] & 255u) - (int32_t)(world_path[least(i + 3, WORLD_W * 8 - 1)] & 255u);
  at.rise = at.jump || (climb > -3 && climb < 3) ? 0 : climb;   // uphill, downhill
  const int32_t meet = fade(b, B(174), B(178));         // the camera makes room for two
  at.camx = wx - 40 - (meet * 5 >> 8) - (b < B(174) ? aside(b) * 3 / 2 : aside(b));
  // Keep the scripted follow inside the 48-row stage, including the paw offset.
  const int32_t follow = (int32_t)(p >> 8 & 255u);
  // Upright poses need the top three rows for the star. In a jump the
  // tucked frame already lifts the paws, so keep its halo inside the stage.
  const int32_t tall = !at.moving || !at.how || at.pose == 2;
  at.camy = most(at.foot - 44, least(follow, at.foot - (tall ? 44 : 41)));
  // A half-step back at the last pair of eyes, then room for the shadow to chase him.
  at.camx += (fade(b, B(142.5), B(143.5)) - fade(b, B(143.8), B(144.7))) * 6 >> 8;
  at.camx -= (fade(b, B(145), B(150)) - fade(b, B(157), B(160))) * 12 >> 8;
  // An authored, seek-safe loose follow: allow the scenery to lead the shot.
  if (b >= B(48) && b < B(94)) {
    const int32_t loose = fade(b, B(48), B(53)) - fade(b, B(85), B(94));
    at.camx += ((sn((uint32_t)b / 5u) * 9 >> 14) * loose) >> 8;
  }
  at.fx = wx - at.camx; at.fy = at.foot - at.camy;
}
// Blend the sky layers by coverage. Scaling their brightness alone turns
// the first opaque night pixel black, hiding the sunlit hills in one frame.
static void sky_band(DemoPixel *px, const Art *a, int32_t scroll, int32_t height, int32_t light, int32_t alpha) {
  const int32_t w = (int32_t)a->w;
  veil = alpha;
#if TLFS_FIELD_RENDERER
  for (int32_t x = -(int32_t)wrap_signed_word(scroll,(uint32_t)w); x < W; x += w)
#else
  int32_t first=-(int32_t)wrap_signed_word(scroll,(uint32_t)w);
  if(EXT_RECORD())while(first>EXT_XMIN)first-=w;
  for (int32_t x=first; x < (EXT_RECORD()?EXT_XMAX:W); x += w)
#endif
    stretch(px, a, 0, x + w / 2, height, 256, (height * 256 + (int32_t)a->h - 1) / (int32_t)a->h, light);
  veil = 256;
}
static void world_sky(DemoPixel *px, const FoxSprite *q) {
  const int32_t dusk = smooth(at.night * 2), stars = smooth(at.night * 2 - 256);
  const Row sky = row_of(ART(hills_day), 0, 0);
#if TLFS_FIELD_RENDERER
#if COLOR_ART
  const DemoPixel bg=(DemoPixel)rgb888_paint(0,dot_of(&sky,0)|SAMPLE_OPAQUE,at.day*(256-dusk)>>8,0,256);
#if SCENE_STRIPS
  if (demo_recording()) demo_background(bg);
  else
#endif
  for(uint32_t i=0;i<W*H;++i){px[i]=bg;if(!(i&255u))demo_poll();}
#else
  fill(px, (uint32_t)((int32_t)(dot_of(&sky, 0) & 15u) * 17 * (at.day * (256 - dusk) >> 8) >> 8));
#endif
#else
#if COLOR_ART
  const DemoPixel bg=(DemoPixel)rgb888_paint(0,dot_of(&sky,0)|SAMPLE_OPAQUE,at.day*(256-dusk)>>8,0,256);
#if DOUBLE_ART
  if (demo_recording()) demo_background(bg);
  else
#endif
  for(uint32_t i=0;i<W*H;++i){px[i]=bg;if(!(i&255u))demo_poll();}
#else
  fill(px, (uint32_t)((int32_t)(dot_of(&sky, 0) & 15u) * 17 * (at.day * (256 - dusk) >> 8) >> 8));
#endif
#endif
  if (dusk < 256) {
    look(q, 256 / 6);
    strip(px, ART(hills_day), at.camx / 6, (64 - at.camy) / 3 - 4, at.day, ALWAYS);
  }
  if (dusk && stars < 256) sky_band(px, ART(dusk_sky), at.camx / 8, H, 245, dusk);
  if (stars) {
    const int32_t level = CLEARING ? 130 + (at.open >> 1) : 190;
    if (stars < 256 || q->cam_y < 0) {
      const int32_t h = least(H, (int32_t)ART(sky_night)->h + most(0, -q->cam_y / 512));
      sky_band(px, ART(sky_night), at.camx / 12 + 14, h, level, stars);
    } else {
      look(q, 256 / 12); strip(px, ART(sky_night), at.camx / 12 + 14, 0, level, ALWAYS);
    }
  }
}
static void world_hills(DemoPixel *px, const FoxSprite *q) {
  const int32_t camx = at.camx, night = at.night, open = at.open, light = at.light;
  look(q, 256 / 3); if (night < 256) strip(px, ART(trees_pink), camx / 3, 6 + (64 - at.camy) / 2, (light * 150) >> 8, -200, 330);
  if (CLEARING) { look(q, 64); strip(px, ART(mountains), camx / 4, 9, light / 2, 150, 1000000); look(q, 128); strip(px, ART(wood_mid), camx / 2, 20, light * 3 / 4, ALWAYS); }
  else if (camx > 500) {                                // the wood: far, not so far, and here. By day it is still friendly
    look(q, 256 / 6); strip(px, ART(wood_far), camx / 6, 8 + (256 - night) / 9, 200, ALWAYS);
    look(q, 64); strip(px, ART(wood_mid), camx / 4, 16 + (256 - night) / 9, 190, ALWAYS);
    look(q, 128); strip(px, ART(wood_trees), camx / 2, 9, 250 - (night * 60 >> 8), 400, 1000000);
  }
  look(q, 128); if (CLEARING) strip(px, ART(trees_pink), camx / 2, 48 - (open * 40 >> 8), open * 200 >> 8, ALWAYS);
}
static void world_gate(DemoPixel *px, int32_t shut) {      // two old trees close around him, and open when he is not alone any more
  if (!shut || !at.night) return;
  const int32_t out = 22 + ((256 - shut) * 116 >> 8), light = 230 - (at.open >> 1);
  strip(px, ART(wood_gate), out, 0, light, 0, 100); strip(px, ART(wood_gate), 336 - W - out, 0, light, 222, 336);
}
static void world_ground(DemoPixel *px) {
  HI(hi_group(at.light));
  for (uint32_t i = 0; i < THINGS; ++i) {
    const Thing *o = &world_things[i]; const int32_t x = (int32_t)o->x - at.camx;
    if (x > eye.left - 26 && x < eye.right + 26) place(px, THING_ART(o), 0, x, (int32_t)o->y - at.camy + 1, at.light);
  }
  tiles_at(px, at.camx, at.camy, at.light);
  HI(hi_group(-1));
}
static void world_shadow(DemoPixel *px, int32_t x) {       // somebody else is running, too. Only a shadow, for now
  const int32_t i = least(most(at.camx + x, 0), WORLD_W * 16 - 2) >> 1;
  fox(px, &she_flees, (uint32_t)(beat >> 4) & 7u, x, (int32_t)(world_path[i] & 255u) - at.camy + 3, 110);
}
static void world_kouzy(DemoPixel *px) {
  const Sync *s = music; const int32_t b = beat, wx = at.wx, fx = at.fx, fy = at.fy, moving = at.moving, steps = wx * 8 / 26; const uint32_t how = at.how;   // eight frames are two steps
  if (b >= B(48) && b < B(51.5)) {
    // A little disorientation: look left, blink, then discover the hills.
    const uint32_t head = b < B(49.5) ? 2u : b < B(50) ? 5u : b < B(50.7) ? 3u : 6u;
    sightseeing(px, 0, head, fx, fy + 2);
  }
  else if (b >= B(142.85) && b < B(143.8)) {
    const int32_t flinch = sn((uint32_t)(b - B(142.85)) * 2u) * 3 >> 14;
    place(px, ART(kouzy_poses), 2, fx, fy + 2 - flinch, 256);
  }
  else if (b >= B(100) && b < B(102)) place(px, ART(kouzy_look), 1, fx, fy + 2, 256);
  else if (b >= B(108) && b < B(109.4)) place(px, ART(kouzy_look), 5, fx, fy + 2, 256);
  else if (b >= B(165)) clarinet(px, s, b, fx, fy + 2);
  else if (!moving && act(px, KOUZY, fx, fy + 2, b, 256)) {}
  else if (moving && at.pose) {
    place(px, b >= B(108) ? ART(kouzy_scare) : wx < 23 * 16 || how == WALK ? ART(kouzy_hop) : ART(kouzy_jump), (uint32_t)at.pose - 1u, fx, fy + 3, 256);   // small jumps with a small smile, and none in the dark wood
  }
  else if (moving && how == TROT && at.rise) on_a_slope(px, KOUZY, at.rise < 0, (uint32_t)(wx / 5), fx, fy);
  else if (moving && how) fox(px, how == TROT ? &trots : how == RUN ? &runs : &flees, (uint32_t)(wx / (how == TROT ? 4 : 9)) & 7u, fx, fy + 3, 256);
  else if (moving && b < B(60)) sightseeing(px, (uint32_t)steps & 7u, (uint32_t)(b >> 8) & 7u, fx, fy + 2);   // a new world!
  else if (moving) place(px, b >= B(108) && b < B(160) ? ART(kouzy_creep) : ART(kouzy_stroll), (uint32_t)steps & 7u, fx, fy + 2, 256);
  else if (WOOD) place(px, ART(kouzy_look), looks_around(b), fx, fy + 2, 256);
  else place(px, ART(kouzy_idle), (uint32_t)(b >> 7) & 7u, fx, fy + 2, 256);
}
static void world_cutiedot(DemoPixel *px, int32_t x, int32_t still) {   // and there she is
  const int32_t b = beat, y = at.fy; x += aside(b);
  mirror = 1;                                           // she looks at him
  if (!still) fox(px, &she_trots, (uint32_t)(b >> 5) & 7u, x, y + 4, 256);
  else flute(px, music, b, x, y + 2);
  mirror = 0;
  if (b >= B(176) && b < B(181)) fly_notes(px, music, 0, x + 18, y - 27, 1);
}
// Close to us: dark plants, and four times somebody looks out from behind one, when the flute plays. Only his halo gives light.
// `trees`: the beats at which a plant stands right of Kouzy, and which. `looks`: when somebody looks out, and from which tree.
static void world_plants(DemoPixel *px, const FoxSprite *q) {
  static const uint32_t trees[][2] FLASH = {{(uint32_t)B(100), 3}, {(uint32_t)B(124), 0}, {(uint32_t)B(133), 3}, {(uint32_t)B(140), 0}, {(uint32_t)B(148), 5}, {(uint32_t)B(152), 0}, {(uint32_t)B(156), 7}};
  static const uint32_t looks[][3] FLASH = {{(uint32_t)B(118.8), 1, 1}, {(uint32_t)B(126.3), 1, 2}, {(uint32_t)B(136), 3, 3}, {(uint32_t)B(142.3), 3, 6}};   // a rabbit, a squirrel, a mouse, and somebody with eyes
  const int32_t b = beat, camx = at.camx; const int32_t here = look(q, 384);
  if (here) for (uint32_t k = 0; k < 7u; ++k) {
    int32_t unused; const int32_t x = 74 - ((at.wx - walked((int32_t)trees[k][0], &unused)) * 3 >> 1);
    if (x < eye.left - 40 || x > eye.right + 40) continue;
    for (uint32_t i = 0; i < 4u; ++i) if (looks[i][1] == k) {
      const int32_t from = (int32_t)looks[i][0], up = smooth(least((b - from) * 2, (from + B(2.8) - b) * 2));
      if (up > 0) place(px, ART(hider), looks[i][2], x + 4 + (up * 28 >> 8), 46, eye.seen);
    }
    place(px, ART(near), trees[k][1], x, 50, eye.seen);
  }
  if (WOOD) {                                           // leaves above and flowers below go by
    if (here) for (int32_t x = 150 - rem_signed_word(camx*3/2,170u), n = (camx * 3 / 2) / 170; x < eye.right + 40; x += 170, ++n) place(px, ART(near), n & 1 ? 4u : 2u, x, 44 - most(0, eye.y / eye.size) - (256 - fade(b, B(108), B(110))) * 40 / 256, 230 * eye.seen >> 8);
    if (look(q, 320)) strip(px, ART(wood_floor), camx * 5 / 4, 37, 150, ALWAYS);
  }
}
static void eyes(DemoPixel *px, int32_t many) {
  const int32_t b = beat;
  for (int32_t i = 0; i < many; ++i) {
    const uint32_t h = hash((uint32_t)i, (uint32_t)(b >> 10)); const int32_t x = (int32_t)(h & 127u), y = 6 + (int32_t)(h >> 8 & 15u), on = (b & 1023) > 160 && (b & 1023) < 860 && ((h >> 12) + (uint32_t)(b >> 6)) % 13u != 0u;
    if (on) { box(px, x, y, x + 2, y + 1, 255); box(px, x + 4, y, x + 6, y + 1, 255); }
  }
}
static void world_lamp(DemoPixel *px) {
  // The thunder follows the last light. A brief, soft flash catches his ears.
  if (beat >= B(108) && beat < B(108.5)) {
    const int32_t left = 128 - (beat - B(108));
    flash(px, left * left / 220);
  }
  if (!CLEARING) { if (at.night) lamp(px, EX(at.fx + 12) >> 8, EY(at.fy - 28) >> 8, least((84 + fades(music->voice_since[14], 300) / 24) * eye.size >> 8, 180), 256 - (at.night * 150 >> 8)); }
  else if (at.open < 256) lamp(px, EX(at.fx + 6) >> 8, EY(at.fy - 16) >> 8, least((72 + at.open / 2) * eye.size >> 8, 220), 70 + (at.open * 186 >> 8));
  if (CLEARING || at.night > 128) glow(px, EX(at.fx) >> 8, EY(at.fy - 40) >> 8, 9 * eye.size >> 8, 90);
}
static void paws(DemoPixel *px) {                          // little paws, left and right, with the plucked strings
  const int32_t b = beat;
  for (int32_t k = 0; k < 6; ++k) {
    const int32_t when = (b - B(2) / 3) & ~255, old_beat = when - k * 256 + B(2) / 3, age = b - old_beat;
    if (old_beat < B(160.5) || age < 0) continue;
    const int32_t n = old_beat >> 8, side = n & 1;
    place(px, ART(paw), 0, side ? 104 - (n * 5 & 15) : 12 + (n * 7 & 15), 44 - (n * 3 & 3), 256 - age / 5);
  }
}
// The night before the game: he comes on four legs. x is on the way, `from` is what stands at the left edge.
static void night_fox(DemoPixel *px, int32_t x, int32_t at_, int32_t y) {   // x: on the way, at_ and y: on the screen
  const int32_t foot = y + 44 - mound(x), rise = mound(x + 7) - mound(x - 7);
  if (rise > 2 || rise < -2) on_a_slope(px, KOUZY, rise < 0, (uint32_t)(x + 32) / 5u, at_, foot);
  else fox(px, &trots, (uint32_t)(x + 32) / 4u & 7u, at_, foot + 3, 256);
}
// Along the orchestra and back; whoever speaks gets the camera, and the two in front step out of the way.
static void orchestra(DemoPixel *px, int32_t calm) {
  const Sync *s = music; const int32_t b = beat;
  static const ArtRef friends[] FLASH = {ART_REF(friend_violin), ART_REF(friend_cello), ART_REF(friend_harp), ART_REF(friend_horn), ART_REF(friend_trumpet), ART_REF(friend_bass), ART_REF(friend_drum), ART_REF(friend_cymbal)};
  static const uint32_t voices[] FLASH = {0x0432u, 0x0056u, 0x00CDu, 0x0089u, 0x00ABu, 0x0077u, 0x00EEu, 0x00FFu};
  const Say *say = saying(b); int32_t solo = 0, spot = 0;
  if (say && say->who >= VIXEN) {
    static const uint32_t seat[] FLASH = {0, 1, 5, 3, 4, 2, 6, 7};
    const int32_t here = (int32_t)seat[say->who - VIXEN] * 41 + 20 - 44, start = (b - (int32_t)say->from) * 3 / 2, stop = ((int32_t)say->to - b) * 3 / 2;
    const Say *before = say > story && say[-1].who >= VIXEN && say[-1].to == say->from ? say - 1 : 0, *after = say < story + SAYS - 1 && say[1].who >= VIXEN && say[1].from == say->to ? say + 1 : 0;
    solo = smooth(least(before ? 256 : start, after ? 256 : stop)); spot = here;
    if (before) { const int32_t there = (int32_t)seat[before->who - VIXEN] * 41 + 20 - 44; spot = there + ((here - there) * smooth(start) >> 8); }   // straight on to the next one
  }
  int32_t pan = 100 + (sn((uint32_t)(b - B(192)) / 14u + 768u) * (100 - (calm * 80 >> 8)) >> 14);
  pan += (spot - pan) * solo >> 8; hall.pan = pan; hall.solo = solo;
  for (int32_t i = 0; i < 8; ++i) {
    const uint32_t v = voices[i]; int32_t loud = 0, since = 9999;
    for (uint32_t k = 0; k < 12u; k += 4u) { const uint32_t n = v >> k & 15u; if (k == 8u && !n) break; loud = most(loud, s->voice_loud[n]); since = least(since, s->voice_since[n]); }
    const int32_t up = fades((uint32_t)since, 260) * 3 / 255, x = i * 41 + 20 - pan;
    // The speaking musician stands at x=44. Crossfade the light during a pan.
    const int32_t focus = most(0, 128 - size_of(x - 44) * 3);
    const int32_t light = 126 + (solo * (focus - 28) >> 8) + loud / 8;
    const Art *a = ART_AT(friends[i]);
    if (x > eye.left - 21 && x < eye.right + 21) place(px, a, a->frames > 1u && since < 240 ? 1u : 0u, x, 41 + (solo * 4 >> 8) - up, least(light, 256));
  }
}
// The woodland concert cuts between the whole cast, a featured player and
// the two leads. The portrait takes the last 42 columns on solo shots.
static void spotlight(DemoPixel *px, int32_t from, int32_t x, int32_t power) {
  for (int32_t y = 4; y < 44; ++y) {
    const int32_t mid = from + (x - from) * (y - 4) / 39, radius = 3 + y / 3;
    for (int32_t i = -radius; i <= radius; ++i)
      add(px, mid + i, y, power * least(4, radius - size_of(i)) / 4);
    if (!(y & 7)) demo_poll();
  }
  for (int32_t j = -2; j <= 2; ++j) {
    const int32_t w = 16 - 3 * j * j;
    for (int32_t i = -w; i <= w; ++i) add(px, x + i, 43 + j, power);
  }
}
static void musician(DemoPixel *px, uint32_t i, int32_t x, int32_t bottom, int32_t size, int32_t light) {
  static const ArtRef players[] FLASH = {ART_REF(friend_violin), ART_REF(friend_cello), ART_REF(friend_bass), ART_REF(friend_horn), ART_REF(friend_trumpet), ART_REF(friend_harp), ART_REF(friend_drum), ART_REF(friend_cymbal)};
  static const uint32_t voices[] FLASH = {0x0432u, 0x0056u, 0x0077u, 0x0089u, 0x00ABu, 0x00CDu, 0x00EEu, 0x00FFu};
  int32_t since = 9999;
  for (uint32_t v = voices[i]; v; v >>= 4) since = least(since, music->voice_since[v & 15u]);
  const int32_t up = fades((uint32_t)since, 230) * size >> 15;
  const Art *a = ART_AT(players[i]);
  const uint32_t pose = since < 190 || ((uint32_t)beat / 128u + i) % 2u;
  stretch(px, a, pose % a->frames, x, bottom - up, size, size, light);
}
static void concert(DemoPixel *px, int32_t light) {
  const int32_t b = beat, over = aside(b), accent = fades(music->voice_since[15], 300);
  const Say *s = saying(b);
  const int32_t guest = s && s->who >= VIXEN;
  hall.solo = guest ? 256 : 0;
  if (guest) {
    const uint32_t i = s->who - VIXEN;
    const int32_t opening = fade(b, (int32_t)s->from, (int32_t)s->from + B(.48));
    const int32_t focus = 44 + (sn((uint32_t)b / 3u) >> 13);
    spotlight(px, 26, focus, light * 57 >> 8);
    spotlight(px, 66, focus, light * 35 >> 8);
    musician(px, (i + 7u) & 7u, 13, 40, 134, 122);
    musician(px, (i + 1u) & 7u, 74, 40, 134, 122);
    musician(px, i, focus, 46, 205 + (opening * 51 >> 8), 256);
    return;
  }
  // After the whispered question, bring the players up in two tiers.
  const int32_t wide = b < B(205) ? fade(b, B(196.7), B(198)) : fade(b, B(248.8), B(250));
  const int32_t level = light * (31 + accent / 12) >> 8;
  spotlight(px, 12, 45 + over, level);
  spotlight(px, 116, 83 + over, level);
  if (wide > 0) {
    for (int32_t i = 0; i < 8; ++i) {
      const int32_t right = i >= 4, column = 11 + 15 * (i & 1), x = right ? 128 - column : column;
      const int32_t foot = (i & 2 ? 44 : 25) + ((256 - wide) * 42 >> 8);
      musician(px, (uint32_t)i, x, foot, 108, i & 2 ? 229 : 203);
    }
  }
}
static void duo(DemoPixel *px) {                           // the two in front: they dance, act, and play
  const Sync *s = music; const int32_t b = beat, over = aside(b);   // hop, on every beat
  const int32_t hop = size_of(sn((uint32_t)b * 2u)) * 3 >> 14, wild = b >= B(250) && b < B(255), low = 47 + (hall.solo * 52 >> 8);       // LOUDER!!!
  if (hall.solo == 256) return;
  if (b >= B(197.8) && b < B(198.5)) {
    // The whole band answers CutieDot before the camera finds the owl.
    for (int32_t i = 0; i < 2; ++i) {
      mirror = i; eye_set(199, (i ? 80 : 48) * 256, 46 * 256);
      place(px, i ? ART(cutiedot_play) : ART(kouzy_play), breath(b + i * 128), 0, 0, 256);
    }
    eye_set(256, 0, 0); mirror = 0;
    return;
  }
  if (wild) {
    // Stagger the jumps. Settle on both pairs of paws before the scene changes.
    for (int32_t i = 0; i < 2; ++i) {
      const int32_t phase = (b - B(250) + i * 128) & 255;
      const int32_t high = most(0, sn((uint32_t)phase * 3u)) * 6 >> 14;
      const int32_t x = i ? 80 : 48, y = 46 - high;
      mirror = i; eye_set(199, x * 256, y * 256);
      if (phase < 165) place(px, i ? ART(cutiedot_poses) : ART(kouzy_poses), 11, 0, 0, 256);
      else place(px, i ? ART(cutiedot_front) : ART(kouzy_front), 0, 0, 0, 256);
    }
    eye_set(256, 0, 0); mirror = 0;
    return;
  }
  const int32_t both = b < B(193);
  if (b >= B(255)) {
    const int32_t bow = size_of(sn((uint32_t)(b - B(255)) * 2u)) * 2 >> 14;
    for (int32_t i = 0; i < 2; ++i) {
      mirror = i; eye_set(199, (i ? 80 : 48) * 256, 46 * 256);
      place(px, i ? ART(cutiedot_front) : ART(kouzy_front), 5, 0, bow, 256);
    }
    eye_set(256, 0, 0); mirror = 0;
    return;
  }
  if ((b >= B(210) && b < B(217)) || both) play(px, s, b, 46 + over, low);   // and he while she tells the story
  else if (!act(px, KOUZY, 46 + over, low, b, 256) && !listen(px, KOUZY, 46 + over, low, b)) idle_front(px, KOUZY, 46 + over, low - hop, 256);
  mirror = 1;
  if (both || (b >= B(205) && b < B(210)) || (b >= B(223.5) && b < B(234))) her_play(px, s, b, 83 + over, low);   // so THAT was the noise
  else if (!act(px, CUTIEDOT, 83 + over, low, b, 256) && !listen(px, CUTIEDOT, 83 + over, low, b)) idle_front(px, CUTIEDOT, 83 + over, low - (3 - hop), 256);
  mirror = 0;
}
static void confetti(DemoPixel *px, int32_t many) {
  const uint32_t ms = music->ms;
#if MOVIE_DOUBLE
  if (strip_big) {                                        // the same, twice as big, and half steps to the side
    for (int32_t i = 0; i < many; ++i) {
      const uint32_t h = hash((uint32_t)i, 91u), slow = 14u + (h & 7u); const int32_t y = (int32_t)((ms * 2u / slow + (h >> 5 & ~1u)) % 120u) - 12 - strip_top, x = (int32_t)(h >> 12 & 127u) * 2 + (sn(ms / 2u + h) >> 11);
      if ((ms / 90u + h) & 3u) for (int32_t v = y < 0 ? 0 : strip_step == 2 ? (y + 1) >> 1 : y; v * strip_step < y + 2 && v < 24; ++v) for (int32_t u = most(x, 0); u < least(x + 4, 2 * W); ++u) px[v * 2 * W + u] = (DemoPixel)PIX_ADD(px[v * 2 * W + u], u < x + 2 ? 200 : 160);
    }
    return;
  }
#endif
  for (int32_t i = 0; i < many; ++i) {
    const uint32_t h = hash((uint32_t)i, 91u); const int32_t y = (int32_t)((ms / (14u + (h & 7u)) + (h >> 6)) % 60u) - 6, x = (int32_t)(h >> 12 & 127u) + (sn(ms / 2u + h) >> 12);
    if ((ms / 90u + h) & 3u) { add(px, x, y, 200); add(px, x + 1, y, 160); }
  }
}
static void bursts(DemoPixel *px) {                        // with every cymbal
  const Sync *s = music;
  if (s->voice_since[15] >= 700u || s->voice_loud[15] <= 40u) return;
  const uint32_t h = hash((s->ms - s->voice_since[15]) / 60u, 17u); const int32_t part = s->voice_since[15] * 256 / 700, zoom = 100 + part * 2;
  stretch(px, ART(effects), BURST_FX, 12 + (int32_t)(h % 104u), 14 + (20 * zoom >> 9), zoom, zoom, least((256 - part) * 2, 256));
}
// A drifting pair of pixels and a soft pulse. All motion comes from the
// show clock, so scrubbing back never needs to simulate earlier frames.
static void fireflies(DemoPixel *px, int32_t count, int32_t mid, int32_t spread, int32_t light, int32_t scroll) {
  for (int32_t i = 0; i < least(count, 24); ++i) {
    const uint32_t h = hash((uint32_t)i, 37u);
    const uint32_t t = music->ms / (3u + (h & 3u)) + h;
    const int32_t pulse = sn(t);
    if (pulse <= 0) continue;
    const int32_t x = ((int32_t)(h >> 9 & 127u) - scroll + (sn(t / 2u) >> 11)) & 127;
    const int32_t y = mid + (sn(h >> 3) * spread >> 14) + (sn(t + 200u) >> 12);
    const int32_t v = pulse * light >> 14;
    add(px, x, y, v); add(px, x + 1, y, v / 2);
    if (v > 112) glow(px, x, y, 3, (v - 112) / 2);
  }
}
static void moonlight(DemoPixel *px, int32_t mid, int32_t top) {   // on the water
  for (int32_t i = 0; i < 9; ++i) {
    const int32_t y = top + i * 2, w = 2 + i + (sn(music->ms / 2u + (uint32_t)i * 300u) >> 13);
    const int32_t centre = mid + (sn(music->ms / 3u + (uint32_t)i * 200u) >> 13);
    const int32_t glint = sn(music->ms / 2u + (uint32_t)i * 380u) * w >> 14;
    for (int32_t x = -w; x <= w; ++x) {
      const int32_t edge = w - size_of(x), spark = size_of(x - glint);
      add(px, centre + x, y, least(64, edge * 20) + most(0, 115 - spark * 55));
    }
  }
}
static int32_t slope(int32_t x) { return 33 + x * 11 / 64; }
static void down_the_hill(DemoPixel *px, int32_t x, int32_t mid, int32_t y) {   // the two of them. x: how far down, mid and y: on the screen
  const uint32_t step = (uint32_t)(beat >> 6);
  // Leave room for the dialogue portrait without walking back off the left edge.
  const int32_t over = most(aside(beat), least(0, 22 - mid));
  on_a_slope(px, KOUZY, 1, step >> 1, mid + over, y + slope(x + over) + 1);
  on_a_slope(px, CUTIEDOT, 1, (step + 3u) >> 1, mid + 38 + over, y + slope(x + 38 + over) + 1);
}
static void asleep(DemoPixel *px, int32_t left, int32_t top, int32_t size) {   // z
  for (int32_t i = 0; i < 4; ++i) {
    const int32_t age = (int32_t)((music->ms + (uint32_t)i * 700u) % 2800u), x = left + aside(beat) + ((i & 1 ? 94 : 30) + (sn((uint32_t)age / 2u) >> 12)) * size / 256, y = top + (14 - age / 220) * size / 256;
    if (y > -8) text(px, "z", x, y, 1, 220 - age / 16);
  }
}
void demo_layer(DemoPixel *px, const FoxSprite *q) {
  const int32_t grown = q->size != 256 && (q->what == ACTS_LAYER || q->what == HILL_LAYER || q->what == NIGHT_FOX_LAYER || q->what == NIGHT_GROUND_LAYER || q->what == VOICE_NOTES_LAYER);
  if (grown) eye_set(q->size, q->x, q->y);            // it draws around 0, 0 and is seen where it is
  const Sync *s = music; const int32_t b = beat, x = grown ? 0 : whole_(q->x), y = grown ? 0 : whole_(q->y), z = q->size, r = q->turn / 16, n = q->frame, light = q->visible + (q->visible >> 7);
  if ((q->what >= WORLD_LIGHT_LAYER && q->what <= WORLD_LAMP_LAYER) || q->what == PETALS_LAYER) where();
  switch (q->what) {
    case HEAVENS_LAYER: heavens_above(px, b, q->mirror ? aside(b) / 2 : 0); break;
    case GRADIENT_LAYER: sky(px, x, y, H); break;
    case BOX_LAYER: box(px, 0, y, W, H, (uint32_t)light); break;
    case DIM_LAYER: dim(px, share(q->x)); break;
    case FLASH_LAYER: if (share(q->x) >= 255) fill(px, 255); else flash(px, share(q->x)); break;
    case GLOW_LAYER: glow(px, x, y, clip(most(r * z >> 8, 2)), light); break;
    case RAYS_LAYER: rays(px, x, y, (uint32_t)(b * r), (uint32_t)n, light + (q->mirror ? fades(s->voice_since[15], 260) / 8 : 0)); break;
    case RING_LAYER: ring(px, x, y, (uint32_t)n < 16u ? s->voice_since[n] : (int32_t)(s->ms % 700u) + 100); break;
    case MIST_LAYER: mist(px, s, share(q->x)); break;
    case FIREFLIES_LAYER:
      if (q->mirror) where();
      fireflies(px, n, y, least(size_of(r), 48), light, q->mirror ? at.camx / 2 : 0);
      break;
    case TWINKLES_LAYER: twinkles(px, s, (uint32_t)n, most(y, 1), light); break;
    case PETALS_LAYER: petals(px, s, q->mirror ? at.camx + whole_(q->cam_x) : 0, n * share(q->x) >> 8); break;
    case THEATRE_LAYER: theatre(px, share(q->x), share(q->y)); break;
    case CONFETTI_LAYER: confetti(px, n); break;
    case BURSTS_LAYER: bursts(px); break;
    case MOONLIGHT_LAYER: moonlight(px, x, y); break;
    case SEA_LAYER: band(px, ART(sea), q->x + (34 - (sn(s->ms / 9u) >> 13)) * z, y + ((int32_t)ART(sea)->h * z >> 8), z, light); break;
    case ASLEEP_LAYER: asleep(px, x, y, z); break;
    case EYES_LAYER: eyes(px, n); break;
    case PAWS_LAYER: paws(px); break;
    case CLARINET_LAYER: close_up(px, s, b); break;
    case VOICE_NOTES_LAYER: fly_notes(px, s, (uint32_t)n & 15u, x, y, r); break;
    case NIGHT_GROUND_LAYER: night_ground(px, -x, y, light); break;
    case NIGHT_FOX_LAYER: night_fox(px, whole_(q->way), x, y); break;
    case ACTS_LAYER: if (!act(px, n ? CUTIEDOT : KOUZY, x, y, b, light)) { if (n) place(px, ART(cutiedot_front), (uint32_t)(b >> 7) & 7u, x, y, light); else place(px, ART(kouzy_idle), (uint32_t)(b >> 7) & 7u, x, y, light); } break;
    case HILL_LAYER: down_the_hill(px, whole_(q->way), x, y); break;
    case CONCERT_LAYER: concert(px, light); break;
    case ORCHESTRA_LAYER: if (look(q, 200)) orchestra(px, share(q->x)); break;
    case STAGE_FLOOR_LAYER: if (look(q, 200)) strip(px, ART(ground), 200 + hall.pan / 2, 24 + (hall.solo * 6 >> 8), light, ALWAYS); break;
    case DUO_LAYER: if (look(q, 256)) duo(px); break;
    case WORLD_LIGHT_LAYER: world_light(share(q->x), share(q->y), r * 256 / 100); break;
    case WORLD_SKY_LAYER: world_sky(px, q); break;
    case WORLD_HILLS_LAYER: world_hills(px, q); break;
    case WORLD_GATE_LAYER: if (look(q, 230)) world_gate(px, share(q->x)); break;
    case WORLD_GROUND_LAYER: if (look(q, 256)) world_ground(px); break;
    case WORLD_SHADOW_LAYER: if (look(q, 256)) world_shadow(px, x); break;
    case WORLD_KOUZY_LAYER: if (look(q, 256)) world_kouzy(px); break;
    case WORLD_CUTIEDOT_LAYER: if (look(q, 256)) world_cutiedot(px, x, n || q->mirror); break;
    case WORLD_NOTES_LAYER: if (look(q, 256)) fly_notes(px, s, (uint32_t)n & 15u, q->mirror ? at.fx + x : x, y, r); break;
    case WORLD_PLANTS_LAYER: world_plants(px, q); break;
    case WORLD_LAMP_LAYER: if (look(q, 256)) world_lamp(px); break;
    default: break;
  }
  eye_set(256, 0, 0);
  demo_poll();
}
// A picture of art/: its middle and its foot, or again and again to both sides. Its light is how visible it is.
void demo_art(DemoPixel *px, const Art *a, const FoxSprite *q) {
#if TLFS_FIELD_RENDERER
#if SCENE_STRIPS && CAMERA_STRIPS
  const int view_before=screen_overlay;
  // The logo was laid out for the whole wide source picture, not the 4:3 crop.
  if(recording && a==ART(logo))screen_overlay=OVERLAY_CENTER;
#endif
#else
#if DOUBLE_ART && ILI_FULLSCREEN && !ILI_EXACT
  const int view_before=screen_overlay;
  // The logo was laid out for the whole wide source picture, not the 4:3 crop.
  if(recording && a==ART(logo))screen_overlay=61;
#endif
#endif
  int32_t x = whole_(q->x), y = whole_(q->y), f = q->frame; const int32_t light = q->visible + (q->visible >> 7), size = q->size;
  if (q->repeats & 2u) f += (beat * q->letters / 100) >> 8;   // so many pictures a beat, on the beat
  if (q->repeats & 4u) x += aside(beat);                // makes room for a portrait
  const int32_t sleeper = (q->repeats & 8u) && !(q->repeats & 1u) && !q->mirror &&
    (a == ART(kouzy_asleep) || a == ART(cutiedot_asleep));
  if ((q->repeats & 8u) && !sleeper) y += sn(music->ms / 4u + (uint32_t)x) > 0 ? 1 : 0;   // breathes
  const uint32_t frame = (uint32_t)f % a->frames;
  whiten = q->white; veil = 256 - (q->transparent + (q->transparent >> 7));
#if TLFS_FIELD_RENDERER
#if ST_STRIPS
  const int fractional=filter_mode || recording;
#else
  const int fractional=filter_mode || DOUBLE_ART;
#endif
  if (fractional) { filter_dx = q->repeats & 1u ? 0 : q->x & 255; filter_dy = q->y & 255; }
#else
  if (filter_mode || DOUBLE_ART) { filter_dx = q->repeats & 1u ? 0 : q->x & 255; filter_dy = q->y & 255; }
#endif
  mirror = q->mirror;
  HI(hi_fx = q->x & 255; hi_fy = q->y & 255; if (q->repeats & 1u) hi_fx = 0);
  if (q->repeats & 1u) {
    if (size > 253 && size < 259) strip(px, a, (int32_t)a->w / 2 - x, y - (int32_t)a->h, light, ALWAYS); else band(px, a, x * 256 + (q->x & 255), y, size, light);
  } else if (sleeper) {
    // The paws remain on the same baseline, even as the chest rises.
    const int32_t sy = size * acting_sleep_scale(music->ms, a == ART(cutiedot_asleep)) / 256;
    if (size == 256 && sy == 256) place(px, a, frame, x, y, light);
    else stretch(px, a, frame, x, y, size, sy, light);
  } else if (size == 256) place(px, a, frame, x, y, light);
  else stretch(px, a, frame, x, y, size, size, light);
  whiten = 0; veil = 256; mirror = 0;
#if TLFS_FIELD_RENDERER
  if (fractional) filter_dx = filter_dy = 0;
  HI(hi_fx = hi_fy = 0);
#if SCENE_STRIPS && CAMERA_STRIPS
  screen_overlay=view_before;
#endif
#else
  if (filter_mode || DOUBLE_ART) filter_dx = filter_dy = 0;
  HI(hi_fx = hi_fy = 0);
#if DOUBLE_ART && ILI_FULLSCREEN && !ILI_EXACT
  screen_overlay=view_before;
#endif
#endif
  demo_poll();
}

// ---- Triggers of the scenes that the code hears: DEMO_HOOKS in studio/layers.js ------------------
void demo_hook(DemoPixel *px, uint32_t hook, uint32_t age, const Heard *a) {
  switch (hook) {
    case SPARKLE_HOOK: {                                  // its own value[0]: 0 a star, 1 a glint
      const uint32_t slow = 70000u / (uint32_t)most(a->speed, 1);
      if (age < slow) place(px, ART(effects), (a->value[0] ? GLINT_FX : STAR_FX) + age * 6u / slow, a->x, a->y + 10, least(a->visible, 100) * 256 / 100);
      break;
    }
    default: break;
  }
  demo_poll();
}

// ---- All of it -------------------------------------------------------------------------------
void studio_picture(DemoPixel *px, const Sync *s, int32_t b, uint32_t which);   // made by studio/build.mjs
static void scene(DemoPixel *px, const Sync *s, int32_t b, uint32_t which) {
  music = s; beat = b; hall.pan = 100; hall.solo = 0; world_light(256, 0, 0);
#ifdef LIVE
  fill(px, 0);
#endif
  if (which < SHOWS) studio_picture(px, s, b, which); else fill(px, 0);   // SHOWS: nothing
  demo_poll();
}
// From one scene to the next. Two scenes are too much work for one picture, so every picture draws only one of them anew and takes the
// other from memory. The more there is to see of a scene, the more often it is its turn: three times out of four, down to once.
#if !COLOR_ART
static uint32_t fresh[PICTURE_WORDS] SPARE;
#endif
static uint32_t ahead;          // the new scene as it was drawn last; ahead = its number, 0 = nothing there
static void copy(uint32_t *to, const uint32_t *from) { for (uint32_t i = 0; i < PICTURE_WORDS; ++i) to[i] = from[i]; }
static void change_scene(DemoPixel *px, const Sync *s, int32_t b, uint32_t was_, uint32_t part, uint32_t kind, int32_t p) {
#if TLFS_FIELD_RENDERER
#if SCENE_STRIPS && CAMERA_STRIPS
  if (recording) {
    scene(px,s,b,was_);
    if (!save_transition_plan(kind,p)) { demo_fallback(); return; }
    scene(px,s,b,part);
    new_end=used;
    lights=0; batch=0;
    return;
  }
#endif
#else
#if DOUBLE_ART && ILI_FULLSCREEN
  if (recording) {
    scene(px,s,b,was_);
    if (!save_transition_plan(kind,p)) { demo_fallback(); return; }
    scene(px,s,b,part);
    new_end=used;
    lights=0; batch=0;
    return;
  }
#endif
#endif
  REQUIRE_CANVAS();
#if OLD_HALF
#ifdef MOVIE_TRACK
  if (movie.packed && movie_as_chip) {
#else
  if (movie.packed) {
#endif
                                     // pictures in squares need room on both sides of the change
    LEND_OLD(1); scene(px, s, b, was_);
    movie_far_room(old + PICTURE_WORDS / 2u, PICTURE_WORDS / 2u);
    const uint32_t *const from = (const uint32_t *)(void *)px;
    for (uint32_t i = 0; i < PICTURE_WORDS; i += 2u) { const uint32_t x = i % W, y = i / W; old[i >> 1] = rgb888_bayer565(from[i], x, y) | rgb888_bayer565(from[i + 1u], x + 1u, y) << 16; if (!x) demo_poll(); }
    scene(px, s, b, part); old_half = 1; change(px, kind, p, 0); old_half = 0;
    return;
  }
#endif
  LEND_OLD(0);
#if COLOR_ART
  // Recompute both sides for this phase, so a cut never mixes two phases.
  scene(px, s, b, was_);
#if DOUBLE_ART
  detail_clear();
  transition_active = 1;
#endif
  copy(old, (const uint32_t *)(void *)px);
  scene(px, s, b, part);
  change(px, kind, p, 0);
#if DOUBLE_ART
  transition_active = 0;
#endif
#else
  static int32_t turn;
  uint32_t *const words = (uint32_t *)(void *)px;
#ifdef LIVE
  // The editor can jump into the middle of a transition from any beat.
  // Refresh both sides on every seek, including in the OLED preview.
  if (!hi_on) {
    scene(px, s, b, was_); copy(old, words);
    scene(px, s, b, part); change(px, kind, p, 0);
    ahead = 0;
    return;
  }
  if (hi_on) {                                          // both of them, and how much of the new one there is
    static uint32_t both[PICTURE_WORDS];
    scene(px, s, b, was_); hi_keep(0); copy(both, words); scene(px, s, b, part); hi_keep(1); copy(fresh, words);
    for (uint32_t i = 0; i < PICTURE_WORDS; ++i) { old[i] = 0; words[i] = 0xFFFFFFFFu; }
    change(px, kind, p, 0); hi_mix(); copy(words, fresh); copy(old, both); change(px, kind, p, 0); ahead = 0; hi_done(); return;
  }
#endif
  const uint32_t first = ahead != part + 1u;
  turn = first ? 0 : turn + 64 + p / 2;
  if (first || turn < 256) {                            // the old one
    scene(px, s, b, was_); copy(old, words); demo_poll();
    if (first && p < 16) { ahead = part + 1u; turn = 256; return; }   // there is nothing to see of the new one yet. It is next
    if (!first) { copy(words, fresh); change(px, kind, p, 0); return; }
  } else turn -= 256;
  scene(px, s, b, part); copy(fresh, words); ahead = part + 1u; demo_poll();
  change(px, kind, p, 0);
#endif
}
static int32_t off(const Sync *s) { return s->row256 >= 0xFFFFFF00u; }   // before the song, and between two times
typedef struct { uint32_t now, before, kind; int32_t in, long_; } Showing;
static Showing showing(int32_t b) {
  uint32_t now = SHOWS, before = SHOWS, kind = NONE; int32_t in = 0, long_ = 0;
  for (uint32_t i = 0; i < SHOWS; ++i) {                // which scene is on, and which one was before it
    const Show *w = &shows[i]; if (b < w->from) break;
    before = i && shows[i - 1u].to == w->from ? i - 1u : SHOWS; now = i; in = b - w->from; kind = (uint32_t)w->how; long_ = w->beats;
    if (b >= w->to) { before = i; now = SHOWS; in = b - w->to; }   // it is over, and nothing comes
  }
  return (Showing){now, before, kind != NONE && in < long_ ? kind : NONE, in, long_};
}
#if MOVIE_DOUBLE
// The same picture 256 x 96 big, strip by strip, as long as it has nothing but pictures that are twice as fine: scenes.h
int demo_can_double(const Sync *s) {
  if (off(s)) return 0;
  const int32_t b = beat_now(s); const Showing q = showing(b); const Say *const words_ = saying(b);
  if (SHOUTS || (words_ && words_->who != NOBODY) || q.now == SHOWS || !studio_can_double(q.now)) return 0;
  return q.kind == NONE || (q.kind != FALL && q.kind != RISE && q.before != SHOWS && studio_can_double(q.before));
}
void demo_double(DemoPixel *px, const Sync *s, uint32_t strip, uint32_t field) {
  const int32_t b = beat_now(s); const Showing q = showing(b); ahead = 0; strip_big = 1; strip_step = field ? 2 : 1; strip_top = (int)strip * 24 * strip_step + (field == 2u); LEND_OLD(1);
  if (q.kind != NONE) {
    scene(px, s, b, q.before); movie_far_room(old + PICTURE_WORDS / 2u, PICTURE_WORDS / 2u);
    for (uint32_t i = 0; i < PICTURE_WORDS; i += 2u) { const uint32_t x = i % (2u * W), y = i / (2u * W) * (uint32_t)strip_step + (uint32_t)strip_top; old[i >> 1] = rgb888_bayer565(px[i], x, y) | rgb888_bayer565(px[i + 1u], x + 1u, y) << 16; if (!(i & 127u)) demo_poll(); }
  }
  scene(px, s, b, q.now);
  if (q.kind != NONE) { old_half = 1; change(px, q.kind, q.in * 256 / q.long_, 0); old_half = 0; }
  script(px, b);
  strip_big = 0;
  if (b < B(2)) dim(px, b / 2);
}
#endif
void demo_picture(DemoPixel *px, const Sync *s) {
  if (off(s)) { fill(px, 0); return; }
  const int32_t b = beat_now(s); const Showing q = showing(b);
  if (q.kind != NONE) change_scene(px, s, b, q.before, q.now, q.kind, q.in * 256 / q.long_);
  else { ahead = 0; LEND_OLD(1); scene(px, s, b, q.now); }
  script(px, b);
#if TLFS_FIELD_RENDERER
#if SCENE_STRIPS && CAMERA_STRIPS
  if(recording)screen_overlay=1; // title at the top, at its designed width
#endif
  shout(px, s, b);
#if SCENE_STRIPS && CAMERA_STRIPS
  if(recording)screen_overlay=OVERLAY_CENTER; // portrait centered vertically, never cropped
#endif
  portrait(px, b);
#if SCENE_STRIPS && CAMERA_STRIPS
  screen_overlay=0;
#endif
#else
#if DOUBLE_ART && ILI_FULLSCREEN && !ILI_EXACT
  if(recording)screen_overlay=1; // title at the top, at its designed width
#endif
  shout(px, s, b);
#if DOUBLE_ART && ILI_FULLSCREEN && !ILI_EXACT
  if(recording)screen_overlay=61; // portrait centered vertically, never cropped
#endif
  portrait(px, b);
#if DOUBLE_ART && ILI_FULLSCREEN
  screen_overlay=0;
#endif
#endif
  if (b < B(2)) dim(px, b / 2);
}
// The yellow rows: what they say, letter by letter, and every letter in the mood of whoever says it. They are the same in all
// planes, so nothing can be grey here: letters fade in and out as dots.
static void dot(uint32_t rows[16][4], int32_t x, int32_t y, int32_t see) {
  static const uint32_t order[4] FLASH = {0xA8288808u, 0x68E848C8u, 0x9818B838u, 0x58D878F8u};
  if (x < 0 || x >= W || y < 0 || y > 15 || see <= (int32_t)(order[y & 3] >> ((x & 3) * 8) & 255u)) return;
  rows[y][x >> 5] |= 0x80000000u >> (x & 31);
}
static int32_t bubble(const Say *s) {                    // how wide the frame around these words is
  int32_t n = 7 + 17;
  for (uint32_t i = 0, c; (c = byte_at(TEXT_OF(s->text), i)); ++i) n += (int32_t)(title_font[c - 32u][1] >> 24);
  return least(n, W);
}
// Where a line without a frame stands: its left end, how wide its letters are, and how much air goes between them
typedef struct { int32_t x, wide, air, last; uint32_t spread; } Line;
// Words that stand or move in one of the new ways get a wider space. All others stay as they always were
static int32_t space_more(const Say *s) { return (s->look & 255u) != QUIVER_TEXT && (s->look >> 9 || (s->look & 255u) >= SWING_TEXT); }
#define WORD_AIR 3                                       // between two words there is this much more of it
static Line line_of(const Say *s, int32_t open) {        // open: 0 to 256, how far the letters have moved apart
  Line l = {2, 0, 0, 0, s->look & LOOK_SPREAD};
  for (uint32_t i = 0, c; (c = byte_at(TEXT_OF(s->text), i)); ++i) {
    if (s->look & LOOK_BIG) { l.wide += (int32_t)byte_at(letter_widths, c - 1u); ++l.last; }
    else { l.wide += (int32_t)(title_font[c - 32u][1] >> 24) + (c == ' ' && space_more(s)); l.last += c == ' ' ? WORD_AIR : 1; }
  }
  l.last = most(l.last - 1, 1);
  if (s->look & (LOOK_SPACED | LOOK_SPREAD)) l.air = most(least(l.last * (l.spread ? 4 : 3), W - 6 - l.wide), 0) * open >> 8;
  else if ((s->look & 255u) == SHAKE_TEXT && s->look >> 9 && !(s->look & LOOK_BIG)) l.air = most(least(l.last, W - 6 - l.wide), 0);
  if (s->look & LOOK_CENTER) l.x = (W - l.wide - l.air) / 2;
  if (s->look & LOOK_RIGHT) l.x = W - 2 - l.wide - l.air;
  return l;
}
static int32_t air_before(const Line *l, int32_t i) { return l->spread ? l->air * i / l->last * i / l->last : l->air * i / l->last; }
// swing: the line hangs like a sign. glide: letter after letter sails in and out. run: in from the left, and off to the right
static Move move_line(uint32_t style, const Say *s, int32_t b, uint32_t t, int32_t n, int32_t age, int32_t pace, int32_t side, int32_t half) {
  Move m = {0, 0, 256, 256};
  const int32_t since = b - (int32_t)s->from, rest = (int32_t)s->to - b, far = s->who == NOBODY ? W : 24;
  if (style == SWING_TEXT) {
    const int32_t wide = most(110, 420 - since / 3), now = sn((uint32_t)since * 2u) * wide >> 15;   // 256 = 4 pixels at its ends, less and less
    m.y = now * side / (half * 64); m.x = -now / 90;
    if (!(s->pages & 4u)) m.y -= (256 - spring(since * 2)) * 15 >> 8;
    if (!(s->pages & 8u)) m.y -= (256 - smooth(rest * 3)) * 15 >> 8;
  } else if (style == GLIDE_TEXT) {
    const int32_t in = most(256 - age, 0), out = s->pages & 8u ? 0 : most(208 - rest - n * least(pace, 5), 0);   // from the right, so that it can be read while it comes
    m.x = ((far * in >> 8) * in >> 8) - ((far * out >> 8) * out >> 8);
  } else {                                               // run
    const int32_t in = s->pages & 4u ? 0 : most(256 - since * 2, 0), all = (int32_t)(s->to - s->from), out = s->pages & 8u ? 0 : most(since * 2 - all, 0) * 256 / most(all, 1);
    m.x = ((far * out >> 8) * out >> 7) - ((far * in >> 8) * in >> 8); m.y = 1 - (size_of(sn(t * 2u + (uint32_t)n * 190u)) * 3 >> 15);
  }
  return m;
}
#define SAYING(c) ((c) == '.' ? 5 : 2)
void demo_scroller(uint32_t rows[16][4], const Sync *s) {
  for (uint32_t r = 0; r < 16u; ++r) for (uint32_t w = 0; w < 4u; ++w) rows[r][w] = 0;
  if (off(s)) return;
  const int32_t b = beat_now(s);
  const Say *say = saying(b);
  if (!say) return;
  const uint32_t style = say->look & 255u, large = say->look & LOOK_BIG, moves = style >= SWING_TEXT && style <= RUN_TEXT;
  int32_t edge = W, start = 0, x = large ? 2 : say->who == NOBODY ? 2 : 7, y = large ? 0 : 4, n = 0;
  if (!large && say->who != NOBODY) {                   // a frame around the words, on the speaker's side; its middle stretches
    const uint32_t which = say->who == KOUZY ? 0u : say->who == VOICE ? 2u : 1u;
    int32_t wide = bubble(say);
    if (say->pages & 1u) { const int32_t before = bubble(say - 1); wide = before + ((wide - before) * smooth(least((b - (int32_t)say->from) * 3, 256)) >> 8); }
    wide = most(wide * arrive(say, b) >> 8, 12);
    const int32_t left = on_the_left(say, b) ? 0 : W - wide;
    x = left + 7; edge = left + wide - 5; start = left + 6;                // the words stay inside while it grows
    Row row = {0};
    for (int32_t j = 0; j < 16; ++j) for (int32_t k = 0; k < wide; ++k) {
      if (!k) { row = row_of(ART(frame_text), which, j); if (ROW_POLL(j)) demo_poll(); }
      const uint32_t from = (uint32_t)(k < wide / 2 ? k : W - wide + k);
      if ((say->pages & 2u) && from > 114 && from < 124 && j > 2 && j < 14) continue;
      if ((dot_of(&row, (int32_t)from) & 15u) > 7u) rows[j][(left + k) >> 5] |= 0x80000000u >> ((left + k) & 31);
    }
    if ((say->pages & 2u) && (int32_t)say->to - b < 700 && (b & 128)) for (int32_t j = 0; j < 3; ++j) for (int32_t k = -2 + j; k <= 2 - j; ++k) dot(rows, left + wide - 9 + k, 8 + j, 256);   // there is more
    demo_poll();
  }
  const int32_t end = say->pages & 8u || style == SWING_TEXT ? 256 : least(((int32_t)say->to - b) * 4, 256);
  const int32_t there = say->pages & 4u ? characters(say - 1) : 0;    // a line that goes on: these letters stand there already
  const int32_t pace = letter_step(say, characters(say) - there);
  const int32_t since = b - (int32_t)say->from, goes = smooth(least(since * 3, 256));
  const Line now = line_of(say, say->pages & 4u || say->look & LOOK_TYPED ? 256 : smooth(least(since * 512 / (int32_t)(say->to - say->from), 256))), was = say->pages & 4u ? line_of(say - 1, 256) : now;
  const int32_t half = most((now.wide + now.air) / 2, 20), frame = !large && say->who != NOBODY;
  // typed: one letter after the other, as slowly as the line lasts, and the dots take their time
  int32_t said = 0, unit = 0;
  if (say->look & LOOK_TYPED) {
    int32_t k = 0;
    for (uint32_t i = 0, c; (c = byte_at(TEXT_OF(say->text), i)); ++i) { if (k >= there) unit += SAYING(c); k += c != ' ' || large; }
    unit = (int32_t)(say->to - say->from) * 218 / most(unit, 1);
    if (say->look & LOOK_QUICK) unit = least(unit, 14 * 256);   // 18 letters to the second at 120 beats to the minute
  }
  int32_t along = 0, steps = 0;                          // how wide the letters before this one are, and how much air is between them
  for (uint32_t i = 0, c; (c = byte_at(TEXT_OF(say->text), i)); ++i) {
    int32_t age = since + (n < there ? 1024 : (there - n) * pace);
    if (style == SWING_TEXT || style == RUN_TEXT) age = 1024;       // they come as a whole
    if (unit && n >= there) { age = since - (said * unit >> 8); said += SAYING(c); }
    if (age < 0) break;
    int32_t at_x = x + along;
    if (!frame) {                                         // without a frame it stands where it wants to. A line that goes on glides over to its new place
      const int32_t from = was.x + air_before(&was, steps), to = now.x + air_before(&now, steps);
      at_x = along + from + ((to - from) * goes >> 8);
    }
    if (large) {
      const int32_t wide = (int32_t)byte_at(letter_widths, c - 1u);
      Move m = moves ? move_line(style, say, b, s->ms, n, age, pace, at_x + wide / 2 - now.x - half, half) : move_letter(style, n, age, s->ms, style == DROP_TEXT ? 220 : 170);
      if (!moves) m.y = most(-1, least(m.y, 1));
      if (c > 1u) for (int32_t j = 1; j < 17; ++j) {
        const Row row = row_of(ART(letters), c - 1u, j);
        for (int32_t k = 0; k <= wide; ++k) { const uint32_t p = dot_of(&row, k); if ((p&255u) >= 0x80u && (p & 15u) > 7u) dot(rows, at_x + k + m.x, y + j - 1 + m.y, m.see * end >> 8); }
      }
      along += wide; ++n; ++steps; demo_poll();
      continue;
    }
    const uint32_t *glyph = title_font[c - 32u];
    const int32_t wide = (int32_t)(glyph[1] >> 24);
    if (c != ' ') {
      Move m = moves ? move_line(style, say, b, s->ms, n, age, pace, frame ? 0 : at_x + wide / 2 - now.x - half, half) : move_letter(style, n, age, s->ms, 150);
      // A dotted fade takes too much of a short cue on a one-bit text strip.
      if (style == FADE_TEXT) m.see = least(256, age * 3);
      else if (style != FLOAT_TEXT) m.see = least(256, age * 8);
      if (style == SLIDE_TEXT) m.x = (256 - smooth(age)) >> 3;
      if (style == SHAKE_TEXT) {   // small letters must stay readable: up and down only, or every way if line_of() gave them room
        const uint32_t h = hash((uint32_t)n, s->ms / 45u);
        m.x = say->look >> 9 ? (int32_t)(h % 3u) - 1 : 0; m.y = say->look >> 9 ? (int32_t)((h >> 8) % 3u) - 1 : m.y / 2;
      }
      if (!moves || frame) m.y = most(-2, least(m.y, 2));
      for (int32_t k = 0; k < wide; ++k) {
        const uint32_t bits = glyph[k >> 2] >> ((k & 3) * 8) & 255u;
        for (int32_t j = 0; j < 8; ++j) if (bits >> j & 1u && at_x + k + m.x < edge && at_x + k + m.x >= start) dot(rows, at_x + k + m.x, y + j + m.y, m.see * end >> 8);
      }
      ++n;
    }
    along += wide + (c == ' ' && !frame && space_more(say)); steps += c == ' ' ? WORD_AIR : 1;
  }
}
#ifdef LIVE
// ---- For the Fox studio: the same scene, layer by layer, with what the studio draws in between -------------------------------
int32_t demo_beat(const Sync *s) { return beat_now(s); }
void demo_begin(DemoPixel *px, const Sync *s) { music = s; beat = beat_now(s); at.for_ = 0; hall.pan = 100; hall.solo = 0; world_light(256, 0, 0); fill(px, 0); }
void demo_story(DemoPixel *px, const Sync *s) { const int32_t b = beat_now(s); script(px, b); shout(px, s, b); portrait(px, b); if (b < B(2)) dim(px, b / 2); }   // what the story puts on top
#endif
