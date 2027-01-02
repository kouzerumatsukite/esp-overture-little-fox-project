// The demo inside the Fox studio: the same scenes.c, player and quant.c as on the chip, for WebAssembly. See studio/make-live.sh.
// The page renders the song once and keeps what the pictures need to know about every 10 ms of it. After that it can draw any moment.
#include "sync.h"
#include "sounds.h"
#include "quant.h"
#include "art.h"
#include "fox_scene.h"
extern uint32_t hi_on;
#define OUT __attribute__((visibility("default")))
#define BLOCKS 60600u                                    // ten minutes
void demo_art(uint8_t *px, const Art *a, const FoxSprite *q); void demo_layer(uint8_t *px, const FoxSprite *q);
int32_t demo_beat(const Sync *s); void demo_begin(uint8_t *px, const Sync *s); void demo_story(uint8_t *px, const Sync *s);
const Effect *effect; const Say *story; const Step *walk; const Heaven *heaven; const Shout *shouts; const Show *shows;
uint32_t effect_many, story_many, walk_many, heaven_many, shouts_many, shows_many;
static uint32_t space[32768]; static Sync kept[BLOCKS]; static uint32_t have;
static uint8_t px[W * H] __attribute__((aligned(4))), lit[W * 64]; static uint32_t rows[16][4]; static Planes shown; static int16_t sound[AUDIO_BLOCK]; static int32_t mix[SIDES][AUDIO_BLOCK];
static Player player; static Sync now;
void demo_poll(void) {}
OUT void live_full(uint32_t on) { hi_on = on; }
extern void demo_set_filter(uint32_t mode);
OUT void live_filter(uint32_t mode) { demo_set_filter(mode); }
extern void quant_dither(uint32_t on);
OUT void live_dither(uint32_t on) { quant_dither(on); }
OUT const void *live_art_at(uint32_t i) { return all_arts[i]; }
OUT const void *live_part_at(uint32_t i) { return all_parts[i]; }
OUT uint32_t *live_space(void) { return space; }         // room for the tables of the story
OUT uint32_t live_room(void) { return sizeof space / 4u; }
OUT void live_table(uint32_t which, uint32_t at, uint32_t many) {
  const void *p = &space[at];
  switch (which) { case 0: story = p; story_many = many; break; case 1: shouts = p; shouts_many = many; break; case 2: effect = p; effect_many = many; break;
    case 3: walk = p; walk_many = many; break; case 4: heaven = p; heaven_many = many; break; default: shows = p; shows_many = many; }
}
const uint32_t *live_beats; uint32_t live_beats_many; const Cue *cues; uint32_t cues_many; static Player trying;
OUT void live_cues(const Cue *c, uint32_t many) { cues = c; cues_many = many; }   // where another song begins
static const Song *playlist;                              // the page's songs, see studio/esptm.js. `data` == 0 stands for the Overture
static const Song *song_at(uint32_t i) { return playlist && playlist[i].data ? &playlist[i] : &songs[0]; }
// One sound of a bank alone. The page mixes it with the song
OUT void live_try(const Song *sounds, uint32_t macro, uint32_t base, uint32_t volume) { player_start(&trying, sounds, 625000, 13, 100); trying.ended = 1; player_strike(&trying, 0, macro, base, volume); }
OUT void live_try_on(uint32_t macro) { player_go_on(&trying, 0, macro); }
OUT const int16_t *live_try_block(void) { player_render(&trying, mix, AUDIO_BLOCK); for (uint32_t i = 0; i < AUDIO_BLOCK; ++i) sound[i] = (int16_t)(mix[0][i] >> 12); return sound; }
OUT void live_beat_table(const uint32_t *p, uint32_t many) { live_beats = p; live_beats_many = many; }
OUT uint32_t live_voice(uint32_t i, uint32_t v) { const Sync *s = &kept[i < have ? i : have ? have - 1u : 0u]; return s->voice_since[v & 15u] << 8 | s->voice_loud[v & 15u]; }
OUT void live_start(const Song *list) { playlist = list; player_start(&player, song_at(0), 625000, 13, 100); cues_start(625000, 13, 100); sync_start(&now); have = 0; }
OUT const int16_t *live_sound(void) {                     // the next 10 ms
  if (have >= BLOCKS) return 0;
  const int32_t song = cues_block(have); if (song >= 0) { player_start(&player, song_at((uint32_t)song), 625000, 13, 100); sync_song(); }
  if (song_rests) for (uint32_t i = 0; i < AUDIO_BLOCK; ++i) mix[0][i] = 0; else player_render(&player, mix, AUDIO_BLOCK);
  sync_note(&now, &player); kept[have++] = now;
  for (uint32_t i = 0; i < AUDIO_BLOCK; ++i) sound[i] = (int16_t)(mix[0][i] >> 12);
  return sound;
}
static const Sync *moment(uint32_t i) { return &kept[i < have ? i : have ? have - 1u : 0u]; }
OUT uint8_t *live_px(void) { return px; }
OUT const uint8_t *live_lit(uint32_t bits, uint32_t yellow) {   // as the display shows it: 0 to 255 is light, not what the eye sees
  quant_start(bits); quant_picture(&shown, px); if (yellow) quant_scroller(&shown, rows);
  for (uint32_t y = 0; y < 64u; ++y) for (uint32_t x = 0; x < W; ++x) {
    const uint32_t m = 63u - y, page = m >> 3; uint32_t l = 0;
    if (page > 5u) l = yellow && ((uint8_t *)shown.top)[(page - 6u) * W + x] >> (m & 7u) & 1u ? 255u : 0u;
    else { for (uint32_t k = 0; k < bits; ++k) l += (((uint8_t *)shown.planes[k])[page * W + x] >> (m & 7u) & 1u) * (8u >> k); l = l * 255u / (16u - (16u >> bits)); }
    lit[y * W + x] = (uint8_t)l;
  }
  return lit;
}
OUT const uint8_t *live_picture(uint32_t i, uint32_t bits) { demo_picture(px, moment(i)); demo_scroller(rows, moment(i)); return live_lit(bits, 1); }   // all of the demo
OUT int32_t live_beat(uint32_t i) { return demo_beat(moment(i)); }
OUT void live_begin(uint32_t i) { demo_begin(px, moment(i)); }
OUT void live_story(uint32_t i) { demo_story(px, moment(i)); demo_scroller(rows, moment(i)); }
// art < 0: a layer drawn by code. flags as in FoxSprite.repeats
OUT void live_item(int32_t art, int32_t what, int32_t x, int32_t y, int32_t size, int32_t turn, int32_t visible, int32_t frame, int32_t flags, int32_t speed, int32_t mirror, int32_t way, int32_t cam_x, int32_t cam_y, int32_t cam_z, int32_t cam_s, int32_t white, int32_t transparent) {
  FoxSprite q; q.way = way; q.cam_x = cam_x; q.cam_y = cam_y; q.cam_z = cam_z; q.cam_s = cam_s; q.x = x; q.y = y; q.size = size; q.turn = (int16_t)turn; q.what = (int16_t)what; q.frame = (int16_t)frame; q.letters = (int16_t)speed; q.item = 0;
  q.kind = art < 0 ? FOX_LAYER : FOX_ART; q.visible = (uint8_t)visible; q.mirror = (uint8_t)mirror; q.repeats = (uint8_t)flags; q.text = 0; q.white = (uint8_t)white; q.transparent = (uint8_t)transparent;
  if (art < 0) demo_layer(px, &q); else demo_art(px, all_arts[art], &q);
}
OUT void live_hook(uint32_t hook, uint32_t age, int32_t x, int32_t y, int32_t start, int32_t speed, int32_t size, int32_t turn, int32_t visible, int32_t mirror, int32_t v0, int32_t v1, int32_t v2, int32_t v3) {   // a trigger that the code hears, see demo_hook()
  const Heard h = {x, y, start, speed, size, turn, visible, mirror, {v0, v1, v2, v3}}; demo_hook(px, hook, age, &h);
}
OUT uint32_t live_dot(uint32_t art, uint32_t frame, int32_t x, int32_t y) {   // cover in the high half, light in the low half
  extern uint32_t live_art_dot(const Art *, uint32_t, int32_t, int32_t);
  return live_art_dot(all_arts[art], frame, x, y);
}
