// Opens a movie package (.tlfsmovie): checks it, then points the view of engine/movie.h at it. The bytes stay where they are
// (memory on the PC, mapped flash on the chip); only the active song and bank headers are copied, because the player wants Song with pointers.
// Nothing here writes into the movie, and a movie that fails a check changes nothing. docs/espmovie-format.md has the layout.
#include "movie.h"
#if MOVIE
#include "player.h"
#include "esptb.h"
#include "fox_scene.h"
#include "layers.h"

MovieView movie;
const Art movie_no_art FLASH = {.w = 1, .h = 1};           // for a picture that the movie left out
const uint32_t movie_no_words[16] FLASH = {0};
#ifdef MOVIE_TRACK
uint8_t movie_role_used[MOVIE_ROLE_COUNT];
#endif
uint32_t movie_world_w, movie_world_h, movie_things, movie_beats, movie_beat_step;
const uint32_t *world_cells, *world_path, *beat_ms, *letter_widths;
const Thing *world_things;
const Effect *effect; const Say *story; const Step *walk; const Heaven *heaven; const Shout *shouts; const Show *shows;
uint32_t effect_many, story_many, walk_many, heaven_many, shouts_many, shows_many;
static Song active_song SPARE, bank_song SPARE; // whole words, filled before use
static const uint32_t *song_records;

static const char *const errors[MOVIE_ERRORS] = {"fine", "its size is wrong", "it is no movie", "it is a version that this player does not know",
  "its header is broken", "its checksum is wrong", "its list of sections is broken", "a section is broken", "a section is missing",
  "a record points outside", "a picture that the player needs is missing", "a song is broken", "it needs more than the player has room for",
  "it cannot be read"};
const char *movie_error(uint32_t code) { return code < MOVIE_ERRORS ? errors[code] : "?"; }

#include "movie-validate.h"
uint32_t movie_fail_line;

// The active music and the SFX bank are independent. The only music selection
// callers immediately restart the Player; its song pointer remains valid until
// the next selection. The SFX bank stays bound throughout the movie.
static const Song *movie_song_header(uint32_t i, Song *g) {
  const uint32_t *h = movie_words(song_records[i * 2u]), *d = h + 24;
  g->name = 0; g->bytes = d + h[4]; g->macros = d + h[5]; g->patterns = d + h[6]; g->order = d + h[7]; g->curves_at = h[8]; g->notes_at = h[9];
  g->order_count = h[10]; g->voices = h[11]; g->hz_milli = h[12]; g->frames_per_row = h[13]; g->tempo = h[14]; g->seconds = h[15]; g->unit = SIDES == 1u ? h[16] : h[17];
  g->groove = h[18] == MOVIE_NONE ? 0 : d + h[18]; g->groove_count = h[19]; g->data = d; g->slot_grooves = h[20] == MOVIE_NONE ? 0 : d + h[20]; g->mix = h[21] == MOVIE_NONE ? 0 : d + h[21]; g->wide = h[23] >> 31;
  return g;
}
const Song *show_song(uint32_t i) { return movie_song_header(i, &active_song); }

// A movie that is not in memory: the same checks, through src, 256 bytes at a time. Binds nothing.
uint32_t movie_check_source(const TlfsSource *src, uint8_t scratch[TLFS_READ_CHUNK], uint32_t *reads) {
  In m = {0, src, scratch, MOVIE_NONE, src ? src->bytes : 0u, 0, 0, 0, 0};
  Layout L;
  uint32_t code = !src || !src->read_at || !scratch ? MOVIE_BAD_SIZE : check_all(&m, &L);
  movie_fail_line = m.line;
  if (reads) *reads = m.reads;
  return code;
}

uint32_t movie_open(const uint32_t *w, uint32_t bytes) {
  movie_fail_line = 0;
  if (!w || ((uintptr_t)w & 3u) || bytes < MOVIE_HEADER_BYTES || (bytes & 3u)) return MOVIE_BAD_SIZE;
  In in = {w, 0, 0, MOVIE_NONE, bytes, 0, 0, 0, 0};
  Layout L;
  const uint32_t code = check_all(&in, &L);
  movie_fail_line = in.line;
  if (code) return code;
  // ---- All is well: point everything at it. Every offset below was checked. ----
  const uint32_t *q = w + (L.wrld.table >> 2), *t = w + (L.time.table >> 2), *s = w + (L.stry.table >> 2), *m = w + (L.meta.table >> 2);
  movie.base = w; movie.bytes = bytes;
  movie.arts = (const Art *)(const void *)(w + (L.arts.table >> 2)); movie.arts_many = L.arts.count;
  movie.parts = (const Part *)(const void *)(w + (L.part.table >> 2)); movie.parts_many = L.part.count;
  movie.roles = (const MovieRole *)(const void *)(w + (L.role.table >> 2)); movie.roles_many = L.role.count;
  movie_world_w = q[0]; movie_world_h = q[1]; world_cells = w + (q[2] >> 2); world_things = (const Thing *)(const void *)(w + (q[4] >> 2)); movie_things = q[5]; world_path = w + (q[6] >> 2);
  movie_beats = t[0]; movie_beat_step = t[1]; beat_ms = w + (t[2] >> 2); shows = (const Show *)(const void *)(w + (t[3] >> 2)); shows_many = t[4];
  letter_widths = w + (s[0] >> 2); story = (const Say *)(const void *)(w + (s[2] >> 2)); story_many = s[3]; shouts = (const Shout *)(const void *)(w + (s[4] >> 2)); shouts_many = s[5];
  walk = (const Step *)(const void *)(w + (s[6] >> 2)); walk_many = s[7]; heaven = (const Heaven *)(const void *)(w + (s[8] >> 2)); heaven_many = s[9]; effect = (const Effect *)(const void *)(w + (s[10] >> 2)); effect_many = s[11];
  movie.title = w + (m[0] >> 2); movie.ms = m[2]; movie.sfx = m[3]; movie.hit_kinds = w + (m[5] >> 2); movie.hit_kinds_many = m[6];
  movie.scenes = w + (L.scen.table >> 2); movie.scenes_many = L.scen.count; movie.played = w + (L.play.table >> 2); movie.played_many = L.play.count;
  movie.cues = L.cues.count ? w + (L.cues.table >> 2) : 0; movie.cues_many = L.cues.count;
  movie.songs_many = L.songs_many;
  song_records = w + (L.song.table >> 2);
  movie.bank = m[3] ? movie_song_header(L.song.count - 1u, &bank_song) : 0;
  show_forget();
  return MOVIE_OK;
}
#endif
