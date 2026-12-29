// Opens a movie package (.espmovie): checks it, then points the view of engine/movie.h at it. The bytes stay where they are
// (memory on the PC, mapped flash on the chip); only the active song and bank headers are copied, because the player wants Song with pointers.
// Nothing here writes into the movie, and a movie that fails a check changes nothing. docs/espmovie-format.md has the layout.
#include "movie.h"
#if MOVIE
#include "player.h"
#include "esptb.h"

MovieView movie;
uint32_t movie_world_w, movie_world_h, movie_things, movie_beats, movie_beat_step;
const uint32_t *world_cells, *world_path, *beat_ms, *letter_widths;
const Thing *world_things;
const Effect *effect; const Say *story; const Step *walk; const Heaven *heaven; const Shout *shouts; const Show *shows;
uint32_t effect_many, story_many, walk_many, heaven_many, shouts_many, shows_many;
static Song active_song SPARE, bank_song SPARE; // whole words, filled before use
static const uint32_t *song_records;

static const char *const errors[MOVIE_ERRORS] = {"fine", "its size is wrong", "it is no movie", "it is a version that this player does not know",
  "its header is broken", "its checksum is wrong", "its list of sections is broken", "a section is broken", "a section is missing",
  "a record points outside", "a picture that the player needs is missing", "a song is broken", "it needs more than the player has room for"};
const char *movie_error(uint32_t code) { return code < MOVIE_ERRORS ? errors[code] : "?"; }

// CRC-32/ISO-HDLC, a word at a time: flash on the ESP8266 only gives whole words. skip: the byte offset of a word that counts as zero.
static uint32_t crc32_words(const uint32_t *w, uint32_t from, uint32_t to, uint32_t skip) {
  uint32_t c = 0xFFFFFFFFu;
  for (uint32_t at = from; at < to; at += 4u) {
    const uint32_t v = at == skip ? 0u : w[at >> 2];
    for (uint32_t k = 0; k < 4u; ++k) { c ^= v >> (k * 8u) & 255u; for (uint32_t b = 0; b < 8u; ++b) c = c & 1u ? 0xEDB88320u ^ (c >> 1) : c >> 1; }
  }
  return ~c;
}

typedef struct { uint32_t start, end, count, stride, table, payload; } Sec;   // byte offsets in the file
typedef struct { const uint32_t *w; uint32_t bytes, sections; } File;
static uint32_t word_at(const File *f, uint32_t at) { return f->w[at >> 2]; }
static const uint32_t *movie_words_of(const uint32_t *w, uint32_t offset) { return w + (offset >> 2); }
// A section by its tag, with its prefix checked: one schema, the stride the player knows, a table inside the section.
static uint32_t find(const File *f, uint32_t tag, uint32_t stride, Sec *s) {
  for (uint32_t i = 0; i < f->sections; ++i) {
    const uint32_t e = MOVIE_HEADER_BYTES + i * MOVIE_DIR_STRIDE;
    if (word_at(f, e) != tag) continue;
    s->start = word_at(f, e + 8u); s->end = s->start + word_at(f, e + 12u);
    if (word_at(f, s->start) != 1u || word_at(f, s->start + 4u) != stride) return MOVIE_BAD_SECTION;
    s->count = word_at(f, s->start + 8u); s->stride = stride; s->table = word_at(f, s->start + 12u);
    if (s->count != word_at(f, e + 16u)) return MOVIE_BAD_SECTION;
    if (!s->count) { s->table = s->payload = s->start + MOVIE_PREFIX_BYTES; return MOVIE_OK; }
    if (s->table != s->start + MOVIE_PREFIX_BYTES || s->count > (s->end - s->table) / stride) return MOVIE_BAD_SECTION;
    s->payload = s->table + s->count * stride;
    return MOVIE_OK;
  }
  return MOVIE_MISSING_SECTION;
}
// An array inside the words of a section: `many` items of `stride` bytes at `at`. 0 items may be anywhere, or 0.
static int inside(const Sec *s, uint32_t at, uint32_t many, uint32_t stride) {
  if (!many) return 1;
  if (at & 3u || at < s->payload || at >= s->end || many > (s->end - at) / stride) return 0;
  return 1;
}
static const uint32_t *rec(const File *f, const Sec *s, uint32_t i) { return f->w + ((s->table + i * s->stride) >> 2); }
static int read_mem(void *ctx, uint32_t i, uint32_t *out) { *out = ((const uint32_t *)ctx)[i]; return 1; }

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

uint32_t movie_open(const uint32_t *w, uint32_t bytes) {
  if (!w || ((uintptr_t)w & 3u) || bytes < MOVIE_HEADER_BYTES || (bytes & 3u)) return MOVIE_BAD_SIZE;
  if (w[0] != MOVIE_MAGIC) return MOVIE_BAD_MAGIC;
  if ((w[1] & 0xFFFFu) != MOVIE_MAJOR || (w[1] >> 16) > MOVIE_MINOR) return MOVIE_BAD_VERSION;
  if (w[2] != MOVIE_HEADER_BYTES || w[3] != bytes || w[4] != MOVIE_HEADER_BYTES || w[6] != MOVIE_DIR_STRIDE || !w[5] || w[5] > MOVIE_DIR_MAX ||
      w[7] || w[9] != W || w[10] != H || w[12] != 256u || w[14] || w[15]) return MOVIE_BAD_HEADER;
  if (crc32_words(w, 0, bytes, 52u) != w[13]) return MOVIE_BAD_CHECKSUM;
  const File f = {w, bytes, w[5]};
  uint32_t last = MOVIE_HEADER_BYTES + f.sections * MOVIE_DIR_STRIDE;
  if (last > bytes) return MOVIE_BAD_DIRECTORY;
  for (uint32_t i = 0; i < f.sections; ++i) {             // in the order of the file, one after the other, nothing outside
    const uint32_t e = MOVIE_HEADER_BYTES + i * MOVIE_DIR_STRIDE, at = word_at(&f, e + 8u), n = word_at(&f, e + 12u);
    if (word_at(&f, e + 4u) > 1u || at < last || at > bytes || at & 3u || n & 3u || n < MOVIE_PREFIX_BYTES || n > bytes - at) return MOVIE_BAD_DIRECTORY;
    if (word_at(&f, e + 4u)) {
      switch (word_at(&f, e)) {
        case MOVIE_TAG('M','E','T','A'): case MOVIE_TAG('A','R','T','S'): case MOVIE_TAG('P','A','R','T'):
        case MOVIE_TAG('R','O','L','E'): case MOVIE_TAG('W','R','L','D'): case MOVIE_TAG('T','I','M','E'):
        case MOVIE_TAG('S','T','R','Y'): case MOVIE_TAG('S','C','E','N'): case MOVIE_TAG('P','L','A','Y'):
        case MOVIE_TAG('S','O','N','G'): case MOVIE_TAG('C','U','E','S'): break;
        default: return MOVIE_BAD_SECTION; // unknown mandatory content
      }
    }
    for (uint32_t k = 0; k < i; ++k) if (word_at(&f, MOVIE_HEADER_BYTES + k * MOVIE_DIR_STRIDE) == word_at(&f, e)) return MOVIE_BAD_DIRECTORY;
    if (crc32_words(w, at, at + n, MOVIE_NONE) != word_at(&f, e + 20u)) return MOVIE_BAD_CHECKSUM;
    last = at + n;
  }
  Sec meta, arts, part, role, wrld, time, stry, scen, play, song, cues; uint32_t e;
  if ((e = find(&f, MOVIE_TAG('M','E','T','A'), 64u, &meta)) || (e = find(&f, MOVIE_TAG('A','R','T','S'), 24u, &arts)) || (e = find(&f, MOVIE_TAG('P','A','R','T'), 20u, &part)) ||
      (e = find(&f, MOVIE_TAG('R','O','L','E'), 16u, &role)) || (e = find(&f, MOVIE_TAG('W','R','L','D'), 32u, &wrld)) || (e = find(&f, MOVIE_TAG('T','I','M','E'), 32u, &time)) ||
      (e = find(&f, MOVIE_TAG('S','T','R','Y'), 64u, &stry)) || (e = find(&f, MOVIE_TAG('S','C','E','N'), 96u, &scen)) || (e = find(&f, MOVIE_TAG('P','L','A','Y'), 32u, &play)) ||
      (e = find(&f, MOVIE_TAG('S','O','N','G'), 8u, &song))) return e;
  if ((e = find(&f, MOVIE_TAG('C','U','E','S'), 12u, &cues)) == MOVIE_MISSING_SECTION) { cues.count = 0; cues.table = 0; }
  else if (e) return e;
  if (meta.count != 1u || wrld.count != 1u || time.count != 1u || stry.count != 1u) return MOVIE_BAD_SECTION;
  // ---- Pictures and parts ----
  for (uint32_t i = 0; i < arts.count; ++i) {
    const Art *a = (const Art *)(const void *)rec(&f, &arts, i);
    if (!a->w || !a->h || !a->frames || a->w > 4096u || a->h > 4096u || a->frames > 4096u || !inside(&arts, a->boxes, a->frames * 3u, 4u) || !inside(&arts, a->data, a->bytes / 4u + (a->bytes % 4u != 0), 4u)) return MOVIE_BAD_RECORD;
  }
  for (uint32_t i = 0; i < part.count; ++i) {
    const Part *p = (const Part *)(const void *)rec(&f, &part, i);
    if (p->w < 0 || p->h < 0 || p->w > 255 || p->h > 255 || (p->w && p->h && !inside(&part, p->data, ((uint32_t)(p->w * p->h) + 3u) / 4u, 4u))) return MOVIE_BAD_RECORD;
  }
  if (role.count < MOVIE_ROLE_COUNT) return MOVIE_BAD_ROLE;
  static const uint8_t kinds[MOVIE_ROLE_COUNT] = {
#define MOVIE_ROLE_KIND(id, name, text, kind) [id] = MOVIE_ROLE_##kind,
    MOVIE_ROLES(MOVIE_ROLE_KIND)
#undef MOVIE_ROLE_KIND
  };
  for (uint32_t i = 1; i < MOVIE_ROLE_COUNT; ++i) {      // every role that the firmware knows, of the kind it expects
    const MovieRole *r = (const MovieRole *)(const void *)rec(&f, &role, i);
    if (!kinds[i]) continue;
    if (r->kind != kinds[i]) return MOVIE_BAD_ROLE;
    if (r->kind == MOVIE_ROLE_ART && r->index >= arts.count) return MOVIE_BAD_ROLE;
    if (r->kind == MOVIE_ROLE_PART && (!r->count || r->count > 255u || r->index >= part.count || r->count > part.count - r->index)) return MOVIE_BAD_ROLE;
    if (r->kind == MOVIE_ROLE_WORDS && (!r->count || !inside(&role, r->index, r->count, 4u))) return MOVIE_BAD_ROLE;
  }
  // ---- The world, time and story ----
  const uint32_t *q = rec(&f, &wrld, 0);
  if (!q[0] || !q[1] || q[0] > 4096u || q[1] > 256u || q[3] != q[0] * q[1] || !inside(&wrld, q[2], (q[3] + 3u) / 4u, 4u) || !inside(&wrld, q[4], q[5], 12u) ||
      q[7] != q[0] * 8u || !inside(&wrld, q[6], q[7], 4u)) return MOVIE_BAD_RECORD;
  for (uint32_t i = 0; i < q[5]; ++i) if (w[(q[4] >> 2) + i * 3u] >= arts.count) return MOVIE_BAD_RECORD;
  const uint32_t *t = rec(&f, &time, 0);
  if (!t[0] || t[0] > 60000u || !t[1] || !inside(&time, t[2], (t[0] + 2u) / 2u, 4u) || !inside(&time, t[3], t[4], 16u)) return MOVIE_BAD_RECORD;
  const uint32_t *s = rec(&f, &stry, 0);
  if (!s[1] || !inside(&stry, s[0], s[1] / 4u + (s[1] % 4u != 0), 4u) || !inside(&stry, s[2], s[3], sizeof(Say)) || !inside(&stry, s[4], s[5], sizeof(Shout)) || !inside(&stry, s[6], s[7], sizeof(Step)) ||
      !inside(&stry, s[8], s[9], sizeof(Heaven)) || !inside(&stry, s[10], s[11], sizeof(Effect))) return MOVIE_BAD_RECORD;
  const uint32_t *m = rec(&f, &meta, 0);
  if (m[1] > 80u || !inside(&meta, m[0], (m[1] + 4u) / 4u, 4u) || m[3] > 3u || !inside(&meta, m[5], m[6], 4u)) return MOVIE_BAD_RECORD;
  // Bound the native scene cache before any caller can bind it. Full nested
  // record semantics (keys, references, text, etc.) are still R2 work.
  for (uint32_t i = 0; i < scen.count; ++i) {
    const uint32_t *r = rec(&f, &scen, i);
    if (r[8] > MOVIE_ITEMS || r[10] > 8u || r[12] > MOVIE_RIGS || r[14] > MOVIE_GROUNDS) return MOVIE_TOO_BIG;
    if (!r[3] || !inside(&scen, r[7], r[8], 60u) || !inside(&scen, r[9], r[10], 56u) ||
        !inside(&scen, r[11], r[12], 16u) || !inside(&scen, r[13], r[14], 16u) ||
        !inside(&scen, r[15], r[16], 52u) || !inside(&scen, r[17], r[18], 60u) ||
        !inside(&scen, r[19], r[20], 4u) || !inside(&scen, r[22], 1u, 92u)) return MOVIE_BAD_RECORD;
    const uint32_t *a = w + (r[22] >> 2);
    if (a[11] > MOVIE_TILES) return MOVIE_TOO_BIG;
    if (!inside(&scen, a[10], a[11], 44u)) return MOVIE_BAD_RECORD;
  }
  for (uint32_t i = 0; i < play.count; ++i) {
    const uint32_t *r = rec(&f, &play, i);
    if (r[0] >= scen.count || !inside(&play, r[1], r[2], 60u)) return MOVIE_BAD_RECORD;
  }
  // ---- Songs: ESPTB, each one checked as the tracker checks it ----
  if (!song.count || song.count > MOVIE_SONGS) return MOVIE_TOO_BIG;
  if (m[3] ? m[4] != song.count - 1u : m[4] != MOVIE_NONE) return MOVIE_BAD_RECORD;
  for (uint32_t i = 0; i < song.count; ++i) {
    const uint32_t *r = rec(&f, &song, i);
    if (!inside(&song, r[0], r[1], 4u) || r[1] < 25u || !esptb_valid(read_mem, (void *)(uintptr_t)movie_words_of(w, r[0]), r[1])) return MOVIE_BAD_SONG;
  }
  const uint32_t songs_many = m[3] ? song.count - 1u : song.count;
  if (!songs_many) return MOVIE_BAD_RECORD;
  if (m[3]) {
    const uint32_t *h = movie_words_of(w, rec(&f, &song, song.count - 1u)[0]);
    if (h[11] != m[3]) return MOVIE_BAD_RECORD; // prevent SFX voice pool overflow
  }
  for (uint32_t i = 0; i < cues.count; ++i) {
    const uint32_t *r = rec(&f, &cues, i);
    if ((r[1] & 0x10000u) ? (r[1] & 0xFFFFu) >= songs_many : !m[3]) return MOVIE_BAD_RECORD;
  }
  // ---- All is well: point everything at it ----
  movie.base = w; movie.bytes = bytes;
  movie.arts = (const Art *)(const void *)rec(&f, &arts, 0); movie.arts_many = arts.count;
  movie.parts = (const Part *)(const void *)rec(&f, &part, 0); movie.parts_many = part.count;
  movie.roles = (const MovieRole *)(const void *)rec(&f, &role, 0); movie.roles_many = role.count;
  movie_world_w = q[0]; movie_world_h = q[1]; world_cells = w + (q[2] >> 2); world_things = (const Thing *)(const void *)(w + (q[4] >> 2)); movie_things = q[5]; world_path = w + (q[6] >> 2);
  movie_beats = t[0]; movie_beat_step = t[1]; beat_ms = w + (t[2] >> 2); shows = (const Show *)(const void *)(w + (t[3] >> 2)); shows_many = t[4];
  letter_widths = w + (s[0] >> 2); story = (const Say *)(const void *)(w + (s[2] >> 2)); story_many = s[3]; shouts = (const Shout *)(const void *)(w + (s[4] >> 2)); shouts_many = s[5];
  walk = (const Step *)(const void *)(w + (s[6] >> 2)); walk_many = s[7]; heaven = (const Heaven *)(const void *)(w + (s[8] >> 2)); heaven_many = s[9]; effect = (const Effect *)(const void *)(w + (s[10] >> 2)); effect_many = s[11];
  movie.title = w + (m[0] >> 2); movie.ms = m[2]; movie.sfx = m[3]; movie.hit_kinds = w + (m[5] >> 2); movie.hit_kinds_many = m[6];
  movie.scenes = rec(&f, &scen, 0); movie.scenes_many = scen.count; movie.played = rec(&f, &play, 0); movie.played_many = play.count;
  movie.cues = cues.count ? rec(&f, &cues, 0) : 0; movie.cues_many = cues.count;
  movie.songs_many = songs_many;
  song_records = rec(&f, &song, 0);
  movie.bank = m[3] ? movie_song_header(song.count - 1u, &bank_song) : 0;
  show_forget();
  return MOVIE_OK;
}
#endif
