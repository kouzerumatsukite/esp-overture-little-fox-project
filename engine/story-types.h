// The story as studio/story.js reads it. Times are beats * 256.
#pragma once
#ifdef LIVE                                               // in the studio: tables that change while you look
#define STORY_TABLE(type, name) extern const type *name; extern uint32_t name##_many
#else
#define STORY_TABLE(type, name) extern const type name[]; extern const uint32_t name##_many
#endif
typedef struct { int32_t beat, kind, x, y; } Effect;                    // kind = its first picture in art/effects.png
typedef struct { uint32_t from, to, who, face, pose, look, pages; const uint32_t *text; } Say;   // pages: 1 = one came before, 2 = one follows; pose 0 = none; look = style, | 256 for the big letters
typedef struct { uint32_t beat, x, how; } Step;                         // how: walk, trot, run, flee
typedef struct { int32_t from, to, what, x0, y0, x1, y1, zoom, light; } Heaven;
typedef struct { int32_t from, to, style, zoom, x, y; const uint32_t *text; } Shout;
typedef struct { int32_t from, to, how, beats; } Show;                  // a scene of the Fox studio, how it comes in, and for how long
STORY_TABLE(Effect, effect); STORY_TABLE(Say, story); STORY_TABLE(Step, walk); STORY_TABLE(Heaven, heaven); STORY_TABLE(Shout, shouts); STORY_TABLE(Show, shows);
#define EFFECTS effect_many
#define SAYS story_many
#define STEPS walk_many
#define HEAVENS heaven_many
#define SHOUTS shouts_many
#define SHOWS shows_many
enum {WALK, TROT, RUN, FLEE};
enum {STILL_TEXT, WAVE_TEXT, BOUNCE_TEXT, SHAKE_TEXT, TREMBLE_TEXT, DROP_TEXT, SLIDE_TEXT, FADE_TEXT, SINK_TEXT, POP_TEXT, MARQUEE_TEXT, FLOAT_TEXT};
enum {NOBODY, VOICE, KOUZY, CUTIEDOT, VIXEN, RABBIT, BADGER, DEER, OWL, SQUIRREL, RACCOON, MOUSE};
