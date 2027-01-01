// Plays a scene of the Fox studio on a small chip: keys, triggers with arguments, a camera, and foxes that stand on the ground.
// Whole numbers only, no memory of its own, no display library: it tells your function what to draw, where, how big and which frame.
//
//   #include "fox_scene.h"
//   #include "walk.h"                       // exported from the scene studio: "This scene for code (C)"
//   FoxPlayer play;
//   fox_begin(&play, &walk, millis());
//   fox_fire(&play, WALK_HELLO, millis(), NULL);                                  // with its own values
//   FoxArgs a = fox_args(); a.has = FOX_X | FOX_START; a.x = 90; a.start = 3;     // or with yours
//   fox_fire(&play, WALK_HELLO, millis(), &a);
//   fox_draw(&play, millis(), my_sprite, NULL);                                   // once a picture
//
// The other way round: the flags of a trigger that "the code hears" are fired by the scene itself, and fox_play() tells your function.
//   static void heard(uint8_t trigger, const FoxArgs *a, uint32_t late, void *user) { if (trigger == WALK_SHAKE) shake(a->x, a->value[WALK_SHAKE_POWER]); }
//   fox_play(&play, millis(), heard, NULL);                                       // once a picture, before fox_draw
//
// MIT licence, as the rest of this repository.
#ifndef FOX_SCENE_H
#define FOX_SCENE_H
#include <stdint.h>
#include <stddef.h>
#ifndef FOX_MAX_TRIGGERS
#define FOX_MAX_TRIGGERS 16
#endif
#define FOX_VALUES 4                                       // arguments of its own that a trigger can have, besides the eight
#ifdef FOX_WIDE                                            // all tables in whole words, for flash that gives nothing else (ESP8266)
typedef int32_t fox_u8, fox_u16, fox_i8, fox_i16;          // signed, so that they calculate just like the narrow ones
#else
typedef uint8_t fox_u8; typedef uint16_t fox_u16; typedef int8_t fox_i8; typedef int16_t fox_i16;
#endif
#ifndef FOX_POLL
#define FOX_POLL() do {} while (0)                                         // called very often while drawing, for sound or a display that cannot wait
#endif
#ifdef __cplusplus
extern "C" {
#endif
enum { FOX_RIG, FOX_MAP, FOX_PICTURE, FOX_TEXT, FOX_ART, FOX_LAYER };               // kinds. The last two are only for the demo: a picture of overture/art, and a layer that code draws
enum { FOX_SOFT, FOX_EVEN, FOX_IN, FOX_OUT, FOX_OVER, FOX_JUMP };                   // movement to the next key
enum { FOX_X = 1, FOX_Y = 2, FOX_START = 4, FOX_SPEED = 8, FOX_SIZE = 16, FOX_TURN = 32, FOX_VISIBLE = 64, FOX_MIRROR = 128 };
#define FOX_VALUE(n) (256 << (n))                          // has: value[n], an argument of its own, named in the export
typedef struct { fox_u16 has; fox_i16 x, y, start, speed, size, turn, visible, mirror; fox_i16 value[FOX_VALUES]; } FoxArgs;   // dots, frames, percent, degrees
typedef struct { uint32_t t; int32_t x, y; fox_u16 s; fox_i16 r, what; fox_u8 o, ease, turn, mirror; fox_i16 z; fox_u8 white, transparent; } FoxKey;   // ms, 1/256 dot, 256 = whole size, 1/16 degree. ease: how it moves to the next key, turn: how it turns there. z: how far into the picture it has gone, 1024 = as far as it is from here to distance 1
#ifndef FOX_KEYS                                           // a player that has its scenes in a file may bring an item of its own, and say where its keys are
typedef struct { const FoxKey *key; const char *name, *text; fox_i16 what, on, trigger, depth; fox_u16 keys, speed, start, letters; fox_u8 kind, repeats, leans, glides; int32_t glide; fox_u8 screen; } FoxItem;   // glide: over how much way it passes steps and slopes, 1/256 dot, along the easing `glides`
#define FOX_KEYS(it) ((it)->key)
#define FOX_WORDS_OF(it) ((it)->text)
#endif
typedef struct { int32_t left, right; fox_i16 lean; } FoxColumn;                    // where the ground starts, 1/256 dot, and 1/16 degree
typedef struct { const FoxColumn *column; fox_u16 w; int32_t bottom; } FoxGround;
typedef struct { const char *name; fox_u16 frames, fps; fox_u8 loop; fox_u16 feet; } FoxRig;   // feet: how far down they are in its picture, 256 = at the bottom
typedef struct { const char *name; uint32_t hold; FoxArgs is; } FoxTrigger;         // is.has: what it accepts
typedef struct { uint32_t at; fox_u16 trigger; FoxArgs with; } FoxCue;              // a flag on the timeline that the code hears: ms from the start
typedef struct {
  fox_u16 w, h; int32_t zoom; uint32_t ms; fox_u8 loops, items, triggers, rigs, cams, follow_up; fox_i16 follow;
  const FoxItem *item; const FoxTrigger *trigger; const FoxRig *rig; const FoxGround *ground; const FoxKey *cam;
  const FoxCue *cue; fox_u16 cues;                       // in the order of their time. Older exports have none
} FoxScene;
typedef struct { const FoxScene *scene; uint32_t from, heard; struct { uint32_t at; FoxArgs a; uint8_t on; } fired[FOX_MAX_TRIGGERS]; } FoxPlayer;   // heard: fox_play() is done up to there, ms after `from`
typedef void (*FoxHook)(uint8_t trigger, const FoxArgs *a, uint32_t late, void *user);   // a: what it was fired with, its own values filled in. late: so many ms after its time
typedef struct {
  int32_t x, y;                       // 1/256 pixel of the screen: the feet of a fox (rig[what].feet), the foot of a picture or text, the top left corner of a map
  int32_t size;                       // 256 = the size it was drawn for (47 pixels for a fox)
  int16_t turn, what, frame, letters; // 1/16 degree; number of the rig, map or picture; frame of the rig; letters to show, -1 = all
  uint8_t item, kind, visible, mirror, repeats, white, transparent;   // visible: 255 = solid. repeats: again and again to the left and right
  const char *text;
  int32_t way;                        // where it is without the camera, 1/256 dot
  int32_t cam_x, cam_y, cam_z, cam_s; // and the camera: 1/256 dot, 1024 = all the way to distance 1, 256 = no zoom
} FoxSprite;
typedef void (*FoxDraw)(const FoxSprite *, void *);

static inline FoxArgs fox_args(void) { FoxArgs a = {0, 0, 0, 0, 100, 100, 0, 100, 0, {0}}; return a; }
static inline void fox_begin(FoxPlayer *p, const FoxScene *s, uint32_t now) { p->scene = s; p->from = now; p->heard = 0; for (int i = 0; i < FOX_MAX_TRIGGERS; i++) p->fired[i].on = 0; }
static inline void fox_hush(FoxPlayer *p, uint8_t trigger) { if (trigger < FOX_MAX_TRIGGERS) p->fired[trigger].on = 0; }   // hide what it shows
static inline FoxArgs fox_with(const FoxScene *s, uint8_t trigger, const FoxArgs *with) {   // what a trigger would play with: its own values, and yours where it accepts them
  FoxArgs a = s->trigger[trigger].is; const uint16_t m = with ? a.has & with->has : 0;
  if (m & FOX_X) a.x = with->x;
  if (m & FOX_Y) a.y = with->y;
  if (m & FOX_START) a.start = with->start;
  if (m & FOX_SPEED) a.speed = with->speed;
  if (m & FOX_SIZE) a.size = with->size;
  if (m & FOX_TURN) a.turn = with->turn;
  if (m & FOX_VISIBLE) a.visible = with->visible;
  if (m & FOX_MIRROR) a.mirror = with->mirror;
  for (int i = 0; i < FOX_VALUES; i++) if (m & FOX_VALUE(i)) a.value[i] = with->value[i];
  return a;
}
static inline void fox_fire(FoxPlayer *p, uint8_t trigger, uint32_t now, const FoxArgs *with) {
  if (trigger >= p->scene->triggers || trigger >= FOX_MAX_TRIGGERS) return;
  p->fired[trigger].a = fox_with(p->scene, trigger, with); p->fired[trigger].at = now; p->fired[trigger].on = 1;
}
static inline int32_t fox_since(const FoxPlayer *p, uint8_t trigger, uint32_t now) {   // ms since it was last fired, or -1
  return trigger < FOX_MAX_TRIGGERS && p->fired[trigger].on ? (int32_t)(now - p->fired[trigger].at) : -1;
}
// Fires the flags that came since the last call, each at its own time, and tells `hook` (NULL: nobody). A scene that loops fires them again
// with every turn. Call it before fox_draw. After a long pause it only catches up on the last turn.
static inline void fox_play(FoxPlayer *p, uint32_t now, FoxHook hook, void *user) {
  const FoxScene *s = p->scene; const uint32_t e = now - p->from, n = s->ms ? s->ms : 1u;
  if (!s->cues || e < p->heard) return;
  uint32_t turn = p->heard / n, last = s->loops ? e / n : 0u;
  if (last > turn + 1u) { turn = last - 1u; p->heard = turn * n; }
  for (; turn <= last; turn++) for (fox_u16 i = 0; i < s->cues; i++) {
    const FoxCue *c = s->cue + i; const uint32_t at = turn * n + c->at;
    if (at > e) break;
    if (at < p->heard || (s->loops && c->at >= n) || c->trigger >= s->triggers) continue;
    fox_fire(p, (uint8_t)c->trigger, p->from + at, &c->with);
    if (hook && c->trigger < FOX_MAX_TRIGGERS) hook((uint8_t)c->trigger, &p->fired[c->trigger].a, e - at, user);
  }
  p->heard = e + 1u;
}

// ---- Inside ----
typedef struct { int32_t x, y, s, r, o; uint32_t at; int16_t what, start; uint8_t mirror; uint16_t key; int32_t z, white, transparent; } FoxNow_;
static inline int32_t fox_ease_(uint8_t e, int32_t t) {              // 0 to 4096
  const int32_t q = t - 4096, qq = (q * q) >> 12;
  switch (e) {
    case FOX_EVEN: return t;
    case FOX_IN: return (t * t) >> 12;
    case FOX_OUT: return (t * (8192 - t)) >> 12;
    case FOX_OVER: return 4096 + ((((qq * q) / 4096) * 2765) / 1024) + ((qq * 1741) / 1024);
    case FOX_JUMP: return 0;
    default: return (((t * t) >> 12) * (12288 - 2 * t)) >> 12;
  }
}
static inline int32_t fox_mix_(int32_t a, int32_t b, int32_t u) { return a + (int32_t)(((int64_t)(b - a) * u) / 4096); }
static inline FoxNow_ fox_key_(const FoxKey *k, uint16_t n, uint32_t t) {
  uint16_t i = 0; while (i + 1 < n && k[i + 1].t <= t) i++;
  FoxNow_ q = {k[i].x, k[i].y, (int32_t)k[i].s, k[i].r, (int32_t)k[i].o, t, (int16_t)k[i].what, 0, (uint8_t)k[i].mirror, i, k[i].z, k[i].white, k[i].transparent};
  if (i + 1 < n && t > k[i].t) {
    const FoxKey *a = k + i, *b = a + 1; const int32_t v = (int32_t)(((uint64_t)(t - a->t) << 12) / (b->t - a->t)), u = fox_ease_(a->ease, v);
    q.x = fox_mix_(a->x, b->x, u); q.y = fox_mix_(a->y, b->y, u); q.s = fox_mix_(a->s, b->s, u); q.r = fox_mix_(a->r, b->r, fox_ease_(a->turn, v)); q.o = fox_mix_(a->o, b->o, u); q.z = fox_mix_(a->z, b->z, u);
    if (a->white != b->white) q.white = fox_mix_(a->white, b->white, u);
    if (a->transparent != b->transparent) q.transparent = fox_mix_(a->transparent, b->transparent, u);
    if (q.white < 0) q.white = 0;
    if (q.white > 255) q.white = 255;
    if (q.transparent < 0) q.transparent = 0;
    if (q.transparent > 255) q.transparent = 255;
    if (q.o < 0) q.o = 0;
    if (q.o > 255) q.o = 255;
  }
  return q;
}
static inline int fox_now_(const FoxPlayer *p, const FoxItem *it, uint32_t t, uint32_t now, FoxNow_ *q) {
  if (it->trigger < 0) { *q = fox_key_(FOX_KEYS(it), it->keys, t); return 1; }
  if (it->trigger >= FOX_MAX_TRIGGERS || !p->fired[it->trigger].on) return 0;
  const FoxArgs *a = &p->fired[it->trigger].a; const uint32_t hold = p->scene->trigger[it->trigger].hold;
  const uint32_t l = (uint32_t)((uint64_t)(now - p->fired[it->trigger].at) * (a->speed < 1 ? 1 : a->speed) / 100);
  if (hold && l >= hold) return 0;
  *q = fox_key_(FOX_KEYS(it), it->keys, l); q->start = a->start;
  if (a->has & FOX_X) q->x += a->x * 256 - FOX_KEYS(it)->x;
  if (a->has & FOX_Y) q->y += a->y * 256 - FOX_KEYS(it)->y;
  q->s = (int32_t)((int64_t)q->s * (a->size < 1 ? 1 : a->size) / 100); q->r += a->turn * 16; q->o = q->o * a->visible / 100;
  if (q->o > 255) q->o = 255;
  if (a->mirror) q->mirror = !q->mirror;
  return 1;
}
static inline FoxNow_ fox_calm_(const FoxPlayer *p, const FoxItem *it, uint32_t t, uint32_t now) { FoxNow_ q; if (!fox_now_(p, it, t, now, &q)) q = fox_key_(FOX_KEYS(it), it->keys, 0); return q; }
static inline int32_t fox_ground_(const FoxGround *g, int32_t x, int16_t *lean) {
  int32_t c = x >> 12; if (c < 0) c = 0; if (c >= (int32_t)g->w) c = (int32_t)g->w - 1;
  const FoxColumn *q = g->column + c; int32_t f = x - c * 4096; if (f < 0) f = 0; if (f > 4096) f = 4096;
  if (q->left == INT32_MAX) { *lean = 0; return g->bottom; }
  *lean = q->lean; return fox_mix_(q->left, q->right, f);
}
static inline int32_t fox_glide_(const FoxGround *g, int32_t x, int32_t span, uint8_t ease, uint8_t flip, int16_t *lean) {   // every edge is passed along the easing
  if (span <= 0) return fox_ground_(g, x, lean);
  const int32_t l = x - span / 2, end = l + span; int64_t y = 0, r = 0; int32_t was = 0;
  for (int32_t c = l >> 12;; c++) {
    const int32_t a = c * 4096 > l ? c * 4096 : l, b = c * 4096 + 4096 < end ? c * 4096 + 4096 : end, u = (int32_t)(((int64_t)(b - l) * 4096) / span);
    const int32_t e = b == end ? 4096 : flip ? 4096 - fox_ease_(ease, 4096 - u) : fox_ease_(ease, u); int16_t k;
    y += (int64_t)fox_ground_(g, a + (b - a) / 2, &k) * (e - was); r += (int64_t)k * (e - was); was = e;
    if (b == end) { *lean = (int16_t)(r / 4096); return (int32_t)(y / 4096); }
  }
}
static inline int32_t fox_floor_(const FoxPlayer *p, const FoxItem *it, int32_t x, uint32_t t, uint32_t now, int32_t glide, uint8_t flip, int16_t *lean) {
  const FoxItem *m = p->scene->item + it->on; const FoxNow_ o = fox_calm_(p, m, t, now); const int32_t s = o.s ? o.s : 1;
  return o.y + (int32_t)((int64_t)fox_glide_(p->scene->ground + m->what, (int32_t)((int64_t)(x - o.x) * 256 / s), (int32_t)((int64_t)glide * 256 / s), it->glides, flip, lean) * o.s / 256);
}
static inline uint32_t fox_time(const FoxPlayer *p, uint32_t now) { const uint32_t t = now - p->from, n = p->scene->ms; return p->scene->loops ? t % n : t < n ? t : n; }
static inline void fox_draw(const FoxPlayer *p, uint32_t now, FoxDraw draw, void *user) {
  const FoxScene *s = p->scene; const uint32_t t = fox_time(p, now); FoxNow_ c = fox_key_(s->cam, s->cams, t); int16_t lean;
  const int32_t cx = (int32_t)((int64_t)s->w * 32768 / s->zoom), cy = (int32_t)((int64_t)s->h * 32768 / s->zoom);     // the middle, in 1/256 dot
  if (s->follow >= 0) {
    const FoxItem *f = s->item + s->follow; const FoxNow_ q = fox_calm_(p, f, t, now); c.x += q.x - cx;
    if (s->follow_up) { int32_t y = q.y; if (f->on >= 0) { int64_t sum = 0; for (int i = -4; i < 5; i++) { sum += fox_floor_(p, f, q.x + i * 7 * 256, t, now, 0, 0, &lean); if (i & 1) FOX_POLL(); } y = (int32_t)(sum / 9); } c.y += y - 2 * cy + 2560; }
  }
  for (uint8_t i = 0; i < s->items; i++) {
    if (i & 1) FOX_POLL();                                  // hidden items take their time too
    const FoxItem *it = s->item + i; FoxNow_ q; if (!fox_now_(p, it, t, now, &q) || q.o <= 0) continue;
    if (it->on >= 0) { q.y += fox_floor_(p, it, q.x, t, now, it->glide, q.mirror, &lean); if (it->leans) q.r += lean; }
    // Its distance is 1 / depth: depth 1 is where the foxes are, 0 is so far away (or goes with the camera) that nothing moves it. `left`: how
    // much of that distance is left, 262144 = all. Half of it: twice as big, and twice as fast. What the camera has passed is gone.
    const int32_t d = it->screen ? 0 : it->depth, left = 262144 + (q.z - c.z) * d; if (left < 26214) continue;
    if (left < 91750) q.o = (int32_t)((int64_t)q.o * (left - 26214) / 65536);
    const int32_t z = (int32_t)((int64_t)(256 + (c.s - 256) * (d < 256 ? d : 256) / 256) * 262144 / left);
    FoxSprite o; o.way = q.x; o.cam_x = it->screen ? 0 : c.x; o.cam_y = it->screen ? 0 : c.y; o.cam_z = it->screen ? 0 : c.z; o.cam_s = it->screen ? 256 : c.s; o.white = (uint8_t)q.white; o.transparent = (uint8_t)q.transparent; o.item = i; o.kind = it->kind; o.repeats = it->repeats; o.text = FOX_WORDS_OF(it); o.what = it->kind == FOX_RIG ? q.what : it->what; o.frame = 0; o.letters = -1;
    o.x = (int32_t)(((int64_t)(q.x - cx - (int64_t)c.x * d / 256) * z / 256 + cx) * s->zoom / 256);
    o.y = (int32_t)(((int64_t)(q.y - cy - (int64_t)c.y * d / 256) * z / 256 + cy) * s->zoom / 256);
    o.size = (int32_t)((int64_t)q.s * z / 256 * s->zoom / 256); o.turn = (int16_t)q.r; o.visible = (uint8_t)q.o; o.mirror = q.mirror;
    if (it->kind == FOX_RIG) {
      const FoxRig *r = s->rig + q.what; uint16_t k = q.key; while (k && FOX_KEYS(it)[k - 1].what == q.what) k--;
      const uint32_t n = (uint32_t)((uint64_t)(q.at - (q.at < FOX_KEYS(it)[k].t ? q.at : FOX_KEYS(it)[k].t)) * r->fps * it->speed / 100000) + it->start + q.start;
      o.frame = (int16_t)(r->loop ? n % (uint32_t)r->frames : n < (uint32_t)r->frames ? n : (uint32_t)r->frames - 1u);
    } else if (it->kind == FOX_LAYER) o.frame = (int16_t)(it->start + q.start);
    else if (it->kind == FOX_ART) {                       // speed: pictures a second * 100, or a beat. The key says which picture it begins with
      o.frame = (int16_t)(q.what + it->start + q.start + (it->repeats & 2 ? 0 : (int32_t)((uint64_t)q.at * it->speed / 100000 % 27720))); o.letters = (int16_t)it->speed;
    } else if (it->kind == FOX_TEXT && it->letters) o.letters = (int16_t)((uint64_t)q.at * it->letters / 1000 > 32000 ? 32000 : (uint64_t)q.at * it->letters / 1000);
    draw(&o, user);
  }
}
#ifdef __cplusplus
}
#endif
#endif
