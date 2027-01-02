// What the scenes of the Overture see of a movie: its pictures, parts, world, beats, story, scenes and songs.
// MOVIE=0 (./build.sh): all of it is C that the build made (art.h, story.c, studio.c, cues.c, songs.c), as it always was.
// MOVIE=1: the same from a movie package (.tlfsmovie, docs/espmovie-format.md), opened by movie_open() and read where it lies.
// scenes.c is the same file in both; the few places that follow a pointer of the content do it through the macros below.
#pragma once
#include <stdint.h>
#ifndef MOVIE
#define MOVIE 0
#endif
#if !MOVIE
#include "art.h"
#define ART(name) (&name)                                 // a picture that the code draws by name
typedef const Art *ArtRef;                                // the same in a table of the code
#define ART_REF(name) (&name)
#define ART_AT(ref) (ref)
#define FOX_PARTS(name) name                              // in the table of a fox: its pieces, and lists of words
#define FOX_WORDS(name) name
#define FOX_NONE 0
typedef const Part *FoxPartRef;
typedef const uint32_t *FoxWordsRef;
#define PARTS_OF(ref) (ref)
#define WORDS_OF(ref) (ref)
#define ART_DATA(a) ((a)->data)
#define ART_BOXES(a) ((a)->boxes)
#define PART_DATA(p) ((p)->data)
#define ART_PAL(a) ((a)->palette)                         // colour artwork: its RGBA colours, or 0 for a picture in greys
#define PART_PAL(p) ((p)->palette)
#define PART_HER(p) ((p)->her)                            // the same picture in CutieDot's colours
#define THING_ART(t) ((t)->art)
#define TEXT_OF(t) (t)
#else
#include "scenes.h"
#include "movie-roles.h"
// ---- The package: header, directory and sections. All words, little endian, offsets from the start of the file ----
#define MOVIE_MAGIC 0x4d464c54u                           // "TLFM"
#define MOVIE_MAJOR 1u
#define MOVIE_MINOR 0u
#define MOVIE_HEADER_BYTES 64u
#define MOVIE_DIR_STRIDE 24u
#define MOVIE_DIR_MAX 32u
#define MOVIE_PREFIX_BYTES 16u
#define MOVIE_NONE 0xFFFFFFFFu
#define MOVIE_FEATURE_RGBA 1u                             // required_features, bit 0: artwork in colour, docs/espmovie-format.md
#define MOVIE_FEATURE_FAR 2u                              // bit 1: some dots of the scenes lie in the section DOTS, behind all the rest
#if COLOR_ART && (CACHE_MOVIE || defined(MOVIE_TRACK))
#define MOVIE_SQUARES_TOO 1                               // this player can unpack them
#else
#define MOVIE_SQUARES_TOO 0
#endif
// A movie whose pictures have two dots for each dot of the scene can be shown 256 x 96 big, in four strips of 24 rows (demo_double() in scenes.h)
#if COLOR_ART && ((CACHE_MOVIE && TFT == 1) || defined(MOVIE_TRACK))
#define MOVIE_DOUBLE 1
#ifndef MOVIE_FIELDS
#define MOVIE_FIELDS 1                                    // 0: whole pictures, half as many
#endif
#else
#define MOVIE_DOUBLE 0
#endif
#define MOVIE_FEATURE_SQUARES 4u                          // bit 2: pictures in packed squares, which lie in DOTS as well
#define MOVIE_TAG(a, b, c, d) ((uint32_t)(a) | (uint32_t)(b) << 8 | (uint32_t)(c) << 16 | (uint32_t)(d) << 24)
// What the player has room for. A movie that needs more is refused (and studio/export-movie.mjs refuses to make it).
#define MOVIE_ITEMS 48u                                   // things in one scene of the TLFS Studio
#define MOVIE_RIGS 16u
#define MOVIE_GROUNDS 8u
#define MOVIE_TILES 8u
#define MOVIE_SONGS 8u                                    // songs, and the bank of sounds after them
// ---- Records that are used where they lie: every field is a whole word ----
// A movie in colour (MOVIE_FEATURE_RGBA) has a palette of 256 RGBA8888 words with its pictures and parts; a grey one does not have these fields.
#if COLOR_ART
#if ST_PALETTE != 3
#error "a movie in colour needs ST_PALETTE=3: one byte a dot, and RGBA palettes"
#endif
#define MOVIE_PAL , palette
#define MOVIE_HER ; uint32_t palette, her
#define MOVIE_FEATURES MOVIE_FEATURE_RGBA
#else
#define MOVIE_PAL
#define MOVIE_HER
#define MOVIE_FEATURES 0u
#endif
typedef struct { uint32_t data, bytes, boxes, w, h, frames MOVIE_PAL; } Art;   // data, boxes: offsets of words in the movie. Boxes: three words a frame, as in art.h
typedef struct { uint32_t data; int32_t x, y, w, h MOVIE_HER; } Part;   // data: offset of its bytes, w * h of them (twice, if it has her colours); 0 if the frame is empty
typedef struct { uint32_t art, x, y; } Thing;                               // art: a picture of the movie; x is its middle, y its bottom
typedef struct { uint32_t kind, index, count, spare; } MovieRole;          // kind: 1 picture (index), 2 parts (first, count), 3 words (offset, count)
enum { MOVIE_ROLE_NONE, MOVIE_ROLE_ART, MOVIE_ROLE_PART, MOVIE_ROLE_WORDS };
enum { ROLE_none = 0,
#define MOVIE_ROLE_ENUM(id, name, text, kind) ROLE_##name = id,
  MOVIE_ROLES(MOVIE_ROLE_ENUM)
#undef MOVIE_ROLE_ENUM
};
#include "story-types.h"
typedef struct {                                          // the movie, opened. Pointers go to where the bytes are, in flash or memory
  const uint32_t *base; uint32_t bytes;
  const uint32_t *scenes, *played; uint32_t scenes_many, played_many;   // records of 24 and 8 words, read by engine/show.c
  const uint32_t *cues; uint32_t cues_many;
  uint32_t packed;                                        // has squares
  uint32_t far;                                           // offset of the words of the section DOTS
  uint32_t parts_many, roles_many, ms, sfx, hit_kinds_many, songs_many;
  const uint32_t *hit_kinds, *title;
  const Art *arts; uint32_t arts_many;
  const Part *parts; const MovieRole *roles;
  const void *bank;                                       // a Song, or 0
} MovieView;
extern MovieView movie;
static inline const uint32_t *movie_words(uint32_t offset) { return (const uint32_t *)(const void *)((const uint8_t *)movie.base + offset); }
// The pictures and parts that the code draws by name. A movie leaves out those that it never shows; then nothing is drawn for them:
// a picture without frames, no parts, and joints that are all zero.
extern const Art movie_no_art;
extern const uint32_t movie_no_words[16];
#ifdef MOVIE_TRACK                                        // the PC host can tell which roles a show uses: host --roles
extern uint8_t movie_role_used[MOVIE_ROLE_COUNT];
#define ROLE_USED(role) (movie_role_used[role] = 1)
#else
#define ROLE_USED(role) ((void)0)
#endif
static inline const Art *movie_role_art(uint32_t role) { ROLE_USED(role); const MovieRole *r = &movie.roles[role]; return r->kind ? &movie.arts[r->index] : &movie_no_art; }
#define ART(name) movie_role_art(ROLE_##name)
typedef uint32_t ArtRef;
#define ART_REF(name) ROLE_##name
#define ART_AT(ref) movie_role_art(ref)
typedef uint32_t FoxPartRef, FoxWordsRef;               // role << 8 | first frame, 0 = none
#define FOX_PARTS(name) ((uint32_t)ROLE_##name << 8)
#define FOX_WORDS(name) ((uint32_t)ROLE_##name << 8)
#define FOX_NONE 0u
static inline const Part *movie_parts(uint32_t ref) {
  if (!ref) return 0;
  ROLE_USED(ref >> 8); const MovieRole *r = &movie.roles[ref >> 8]; return r->kind ? &movie.parts[r->index + (ref & 255u)] : 0;
}
static inline const uint32_t *movie_role_words(uint32_t ref) {
  if (!ref) return 0;
  ROLE_USED(ref >> 8); const MovieRole *r = &movie.roles[ref >> 8]; return r->kind ? movie_words(r->index) : movie_no_words;
}
// The dots of a picture that is far away (FOX_FAR_AT in studio/code/fox_art.h): word `word` of the section DOTS. On the chip they may lie behind
// the first MiB of the flash, where nothing can point at; they come from there in lines of 128 bytes, and the last ones stay in memory.
// how = 1: word `word` of the picture that movie_squares() was told about, which lies in packed squares; how = 2: of the section DOTS.
uint32_t movie_far(uint32_t how, uint32_t word);
// A picture in squares of 32 x 32 dots (studio/squares.mjs). table: a word for each, bytes << 20 | where its words begin in DOTS, 0 = nothing to see.
// Gives how many dots a row seems to have: a power of two, so that the place of a word tells its square. Unpacked squares stay in the room as well.
uint32_t movie_squares(const uint32_t *table, uint32_t w);
// More room for such lines, as long as nobody else wants it: whole words, also in instruction RAM. What is in it stays valid until the next call
// with another place; 0 takes the room back before something else is written there.
void movie_far_room(uint32_t *room, uint32_t words);
#if MOVIE_DOUBLE
#define MOVIE_LINE 264
uint32_t *movie_lines(void);                              // room for three rows of colors, or 0
const uint32_t *movie_far_dots(uint32_t how, uint32_t word, uint32_t *many);   // like movie_far(), but where they are, and how many of them
#endif
// The 256 colors of a palette as 0xRRGGBB. They lie at the end of that room, for the palette that was asked for last; 0 if there is no room.
const uint32_t *movie_colors(const uint32_t *palette);
#ifdef MOVIE_TRACK                                        // the PC host can count: which pictures were read how much, and what the chip would fetch
extern uint32_t *movie_seen_words, movie_far_lines, movie_unpacked, *movie_unpacked_words, movie_as_chip;
extern const uint32_t *movie_now;                         // the record of the picture that is drawn       // one number for every word of the movie (at the picture's record); lines that were fetched
// movie_unpacked_words: as movie_seen_words, squares that were unpacked. movie_as_chip: scene changes take the room that they take on the chip
#define MOVIE_SEEN(p) ((void)(movie_seen_words && ++movie_seen_words[(const uint32_t *)(const void *)(p) - movie.base]))
#endif
#define MOVIE_PALETTE(offset) ((offset) ? movie_words(offset) : 0)
#define ART_PAL(a) MOVIE_PALETTE((a)->palette)
#define PART_PAL(p) MOVIE_PALETTE((p)->palette)
#define PART_HER(p) MOVIE_PALETTE((p)->her)
#define PARTS_OF(ref) movie_parts(ref)
#define WORDS_OF(ref) movie_role_words(ref)
#define ART_DATA(a) movie_words((a)->data)
#define ART_BOXES(a) movie_words((a)->boxes)
#define PART_DATA(p) movie_words((p)->data)
#define THING_ART(t) (&movie.arts[(t)->art])
#define TEXT_OF(t) movie_words(t)
// The world, the beats and the story, set by movie_open(). The names are those of art.h and story.c.
extern uint32_t movie_world_w, movie_world_h, movie_things, movie_beats, movie_beat_step;
extern const uint32_t *world_cells, *world_path, *beat_ms, *letter_widths;
extern const Thing *world_things;
extern const uint32_t angle_map[];                        // tables of the firmware, not of the movie
#define WORLD_W ((int32_t)movie_world_w)            // whole numbers with a sign, as the constants of art.h were
#define WORLD_H ((int32_t)movie_world_h)
#define THINGS movie_things
#define BEATS movie_beats
#define BEAT_STEP ((int32_t)movie_beat_step)
// Opens a movie that lies in memory or mapped flash (aligned to 4 bytes) and points everything above at it. 0 if it can be played,
// otherwise one of these, and nothing has changed.
enum { MOVIE_OK, MOVIE_BAD_SIZE, MOVIE_BAD_MAGIC, MOVIE_BAD_VERSION, MOVIE_BAD_HEADER, MOVIE_BAD_CHECKSUM, MOVIE_BAD_DIRECTORY, MOVIE_BAD_SECTION,
  MOVIE_MISSING_SECTION, MOVIE_BAD_RECORD, MOVIE_BAD_ROLE, MOVIE_BAD_SONG, MOVIE_TOO_BIG, MOVIE_BAD_READ, MOVIE_ERRORS };
uint32_t movie_open(const uint32_t *words, uint32_t bytes);
// The same checks as movie_open(), for a movie that is not in memory (a file on LittleFS): it reads through src, 256 bytes at a
// time into scratch, binds nothing and changes nothing. reads (may be 0): how many times it called src. A failed read refuses
// the movie (MOVIE_BAD_READ). movie_fail_line: the line of engine/movie-validate.h whose rule refused the last movie, 0 if none.
#include "tlfs-source.h"
uint32_t movie_check_source(const TlfsSource *src, uint8_t scratch[TLFS_READ_CHUNK], uint32_t *reads);
extern uint32_t movie_fail_line;
void show_forget(void);                                   // engine/show.c
const char *movie_error(uint32_t code);
#endif
