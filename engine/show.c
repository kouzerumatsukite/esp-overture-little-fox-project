// Plays the scenes of the Fox studio in the show, with fox_scene.h and fox_art.h: the one that the story wants now, its triggers fired at their
// times, and what the code hears of them (demo_hook). Once this was made by studio/build.mjs with the tables; now the tables are content and
// this is the player. MOVIE=1: a scene of the movie is bound to the few pointers that fox_scene.h wants when its turn comes.
#include "show.h"
#include "layers.h"
typedef struct { const FoxScene *scene; const FoxArt *art; const Fire *fires; const int32_t *hooks; uint32_t many, again, ms; int32_t from, fit; } Now;
#if !MOVIE
static const Art *const *arts_now;
const Art *show_art(int32_t what) { return arts_now[what]; }
static void bind(uint32_t which, Now *w) {
  const Played *p = &played[which]; arts_now = p->arts;
  w->scene = p->scene; w->art = p->art; w->fires = p->fires; w->hooks = p->hooks; w->many = p->many; w->again = p->again; w->ms = p->ms; w->from = p->from; w->fit = p->fit;
}
#else
// The records of the movie, as engine/movie.c has checked them. Every field is a word.
typedef struct { uint32_t w, h, zoom, ms, loops, follow_up; int32_t follow; uint32_t items, items_many, triggers, triggers_many, rigs, rigs_many, grounds, grounds_many,
  cam, cam_many, cues, cues_many, arts, arts_many, hooks, art, spare; } SceneRecord;
typedef struct { uint32_t pixels, pixels_many, pics, pics_many, placed, placed_many, steps, steps_many, rig_from, rig_from_many, tiles, tiles_many, big, big_many,
  words, words_many, ends, ends_many, palette, palette_many; int32_t back, fine, halves; } ArtRecord;
typedef struct { uint32_t cells, cells_many, kinds, kinds_many; int32_t w, h, layers, wide, up, down, side; } TilesRecord;
typedef struct { uint32_t scene, fires, fires_many, again, ms; int32_t from, fit; uint32_t spare; } PlayedRecord;
_Static_assert(sizeof(SceneRecord) == 96 && sizeof(FoxItem) == 60 && sizeof(ArtRecord) == 92 && sizeof(TilesRecord) == 44 && sizeof(PlayedRecord) == 32, "records of the movie");
_Static_assert(sizeof(FoxKey) == 52 && sizeof(FoxArgs) == 52 && sizeof(FoxCue) == 60 && sizeof(Fire) == 60 && sizeof(FoxColumn) == 12 && sizeof(FoxPic) == 20 &&
  sizeof(FoxBig) == 8 && sizeof(FoxWords) == 20, "fox_scene.h with FOX_WIDE: whole words, as in the movie");
static struct {
  uint32_t which; const uint32_t *arts;
  FoxScene scene; FoxArt art; FoxTrigger trigger[FOX_MAX_TRIGGERS]; FoxRig rig[MOVIE_RIGS]; FoxGround ground[MOVIE_GROUNDS]; FoxTiles tiles[MOVIE_TILES];
} bound SPARE; // word-only, initialized by show_forget() after a successful movie_open()
#ifdef __XTENSA__
_Static_assert(sizeof(bound) % 4 == 0, "IRAM scene cache must be whole words");
#endif
#define AT(type, offset) ((const type *)(const void *)movie_words(offset))
static void words(void *to, const void *from, uint32_t many) {   // whole words: the flash of the ESP8266 gives nothing smaller
  uint32_t *t = (uint32_t *)to; const volatile uint32_t *f = (const volatile uint32_t *)from; for (uint32_t i = 0; i < many; ++i) t[i] = f[i];
}
const Art *show_art(int32_t what) { return &movie.arts[bound.arts[what]]; }
void show_forget(void) { bound.which = 0xFFFFFFFFu; }   // another movie: nothing that is bound holds any more
static void bind_scene(uint32_t which) {                  // the pointers of fox_scene.h and fox_art.h, to where the scene lies
  if (bound.which == which) return;
  const SceneRecord *r = (const SceneRecord *)(const void *)(movie.scenes + which * 24u); FoxScene *s = &bound.scene;
  const ArtRecord *a = AT(ArtRecord, r->art); FoxArt *g = &bound.art;
  for (uint32_t i = 0; i < r->triggers_many; ++i) { const uint32_t *q = movie_words(r->triggers) + i * 14u; bound.trigger[i].name = 0; bound.trigger[i].hold = q[0]; words(&bound.trigger[i].is, q + 1, 13u); }
  for (uint32_t i = 0; i < r->rigs_many; ++i) { const uint32_t *q = movie_words(r->rigs) + i * 4u; FoxRig *o = &bound.rig[i]; o->name = 0; o->frames = (fox_u16)q[0]; o->fps = (fox_u16)q[1]; o->loop = (fox_u8)q[2]; o->feet = (fox_u16)q[3]; }
  for (uint32_t i = 0; i < r->grounds_many; ++i) { const uint32_t *q = movie_words(r->grounds) + i * 4u; FoxGround *o = &bound.ground[i]; o->column = AT(FoxColumn, q[0]); o->w = (fox_u16)q[2]; o->bottom = (int32_t)q[3]; }
  for (uint32_t i = 0; i < a->tiles_many; ++i) {
    const TilesRecord *q = AT(TilesRecord, a->tiles) + i; FoxTiles *o = &bound.tiles[i];
    o->cells = movie_words(q->cells); o->kinds = AT(fox_u16, q->kinds); o->w = q->w; o->h = q->h; o->layers = q->layers; o->wide = q->wide; o->up = q->up; o->down = q->down; o->side = q->side;
  }
  g->pixels = movie_words(a->pixels); g->pic = AT(FoxPic, a->pics); g->placed = movie_words(a->placed); g->steps = AT(fox_u16, a->steps); g->rig_from = AT(fox_u16, a->rig_from);
  g->tiles = bound.tiles; g->big = AT(FoxBig, a->big); g->words = AT(FoxWords, a->words); g->ends = AT(fox_u16, a->ends); g->palette = a->palette ? AT(fox_u16, a->palette) : 0;
  g->back = a->back; g->fine = a->fine; g->halves = a->halves;
  s->w = (fox_u16)r->w; s->h = (fox_u16)r->h; s->zoom = (int32_t)r->zoom; s->ms = r->ms; s->loops = (fox_u8)r->loops; s->items = (fox_u8)r->items_many; s->triggers = (fox_u8)r->triggers_many;
  s->rigs = (fox_u8)r->rigs_many; s->cams = (fox_u8)r->cam_many; s->follow_up = (fox_u8)r->follow_up; s->follow = (fox_i16)r->follow;
  s->item = AT(FoxItem, r->items); s->trigger = bound.trigger; s->rig = bound.rig; s->ground = bound.ground; s->cam = AT(FoxKey, r->cam); s->cue = r->cues_many ? AT(FoxCue, r->cues) : 0; s->cues = (fox_u16)r->cues_many;
  bound.arts = r->arts_many ? movie_words(r->arts) : 0; bound.which = which;
}
static void bind(uint32_t which, Now *w) {
  const PlayedRecord *p = (const PlayedRecord *)(const void *)(movie.played + which * 8u);
  bind_scene(p->scene); const SceneRecord *r = (const SceneRecord *)(const void *)(movie.scenes + p->scene * 24u);
  w->scene = &bound.scene; w->art = &bound.art; w->fires = p->fires_many ? AT(Fire, p->fires) : 0; w->hooks = r->hooks ? AT(int32_t, r->hooks) : 0;
  w->many = p->fires_many; w->again = p->again; w->ms = p->ms; w->from = p->from; w->fit = p->fit;
}
#endif
#if SCENE_STRIPS
static void record_sprite(const FoxSprite *s, void *px) {
  if (s->kind >= FOX_ART) FOX_DEMO(px, s);
  else demo_fallback();
}
#endif
#if MOVIE_DOUBLE
int strip_big, strip_top, strip_step;                     // 24 rows of a big picture: from this one on, each of them or every second one
int studio_can_double(uint32_t which) {                   // has it pictures for that, and nothing that code draws? Confetti can be drawn big
  const PlayedRecord *p = (const PlayedRecord *)(const void *)(movie.played + which * 8u);
  const SceneRecord *r = (const SceneRecord *)(const void *)(movie.scenes + p->scene * 24u);
  if (AT(ArtRecord, r->art)->fine != 2 || r->hooks) return 0;
  const FoxItem *i = AT(FoxItem, r->items);
  for (uint32_t k = 0; k < r->items_many; ++k) if (i[k].kind == FOX_ART || (i[k].kind == FOX_LAYER && i[k].what != CONFETTI_LAYER)) return 0;
  return 1;
}
#endif
void studio_picture(DemoPixel *px, const Sync *s, int32_t b, uint32_t which) {
  Now n, *const w = &n; FoxPlayer play; bind(which, w);
  const uint32_t span = w->scene->ms, ms = s->ms;
  uint32_t now = w->fit ? (uint32_t)((int64_t)(b > w->from ? b - w->from : 0) * span / w->fit) : ms > w->ms ? ms - w->ms : 0;
  if (w->fit && now >= span) now = span - 1u;             // while the next scene comes in, its last picture stays
  const uint32_t turn = w->again ? now - now % span : 0;
  fox_begin(&play, w->scene, 0);
  for (uint32_t i = 0; i < w->many && turn + w->fires[i].at <= now; ++i) fox_fire(&play, (uint8_t)w->fires[i].trigger, turn + w->fires[i].at, &w->fires[i].with);
#if SCENE_STRIPS
  if (demo_recording()) {
    demo_background(w->art->palette ? rgb565_to888(w->art->palette[0]) : rgb888_gray(w->art->back));
    fox_draw(&play, now, record_sprite, px);
  } else
#endif
#if MOVIE_DOUBLE
  if (strip_big) fox_paint_big(&play, w->art, now, px, (int16_t)strip_top, 24, 2, strip_step);
  else
#endif
  fox_paint(&play, w->art, now, px, 0, H);
  if (w->hooks) for (uint32_t i = 0; i < w->many && turn + w->fires[i].at <= now; ++i) {   // what the code hears, on top
    const Fire *f = &w->fires[i]; const int32_t hook = w->hooks[f->trigger]; if (hook < 0) continue;
    const FoxArgs a = fox_with(w->scene, (uint8_t)f->trigger, &f->with); const Heard h = {a.x, a.y, a.start, a.speed, a.size, a.turn, a.visible, a.mirror, {a.value[0], a.value[1], a.value[2], a.value[3]}};
    demo_hook(px, (uint32_t)hook, now - turn - f->at, &h);
  }
}
