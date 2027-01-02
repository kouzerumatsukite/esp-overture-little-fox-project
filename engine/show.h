// The scenes of the Fox studio in the show: which one plays when, and what its triggers are fired with. engine/show.c plays them.
// With MOVIE=0 the tables are C that studio/build.mjs made (studio.c); with MOVIE=1 they are in the movie.
#pragma once
#include "movie.h"
#define FOX_WIDE                                          // all tables in whole words, as the flash of the ESP8266 wants them
#define FOX_FLASH
#define FOX_POLL() demo_poll()
#define FOX_MAX_TRIGGERS 8
void demo_poll(void);
#if MOVIE                                                 // an item is used where it lies in the movie: fifteen words, `key` is an offset
typedef struct { uint32_t key; int32_t keys, what, on, trigger, depth, speed, start, letters, kind, repeats, leans, glides, glide, screen; } FoxItem;
#define FOX_KEYS(it) ((const FoxKey *)(const void *)movie_words((it)->key))
#define FOX_WORDS_OF(it) 0                                 // the words of a scene are said by the story
#endif
#include "fox_scene.h"
void demo_art(DemoPixel *px, const Art *a, const FoxSprite *q);
void demo_layer(DemoPixel *px, const FoxSprite *q);
const Art *show_art(int32_t what);                       // a picture of the scene that is drawn now
#if MOVIE_DOUBLE
extern int strip_big, strip_top, strip_step;

#endif
#define FOX_DEMO(px, q) do { if ((q)->kind == FOX_ART) demo_art(px, show_art((q)->what), q); else demo_layer(px, q); } while (0)
#if MOVIE
#define FOX_FAR(how, word) movie_far(how, word)
#define FOX_SQUARES(art, pic) (MOVIE_NOW(pic), movie_squares((art)->pixels + ((pic)->at & ~FOX_SQUARE_AT), (pic)->w))
#ifdef MOVIE_TRACK
#define MOVIE_NOW(pic) ((void)(movie_now = (const uint32_t *)(const void *)(pic)))
#else
#define MOVIE_NOW(pic) ((void)0)
#endif
#if COLOR_ART
#define FOX_PALETTE(palette) movie_colors((const uint32_t *)(const void *)(palette))
#define FOX_QUICK_ROWS MOVIE_DOUBLE
#define FOX_LINE MOVIE_LINE
#define FOX_ROOM() (strip_big ? movie_lines() : 0)         // a small picture stays dot for dot the same as in C
#define FOX_FAR_DOTS(how, word, many) movie_far_dots(how, word, many)
#endif
#ifdef MOVIE_TRACK
#define FOX_SEEN(art, pic) MOVIE_SEEN(pic)
#endif
#endif
#include "fox_art.h"
typedef struct { uint32_t at, trigger; FoxArgs with; } Fire;
#if !MOVIE
typedef struct { const FoxScene *scene; const FoxArt *art; const Art *const *arts; const Fire *fires; const int32_t *hooks; uint32_t many, again, ms; int32_t from, fit; } Played;   // again: with every turn of the scene. fit: stretched over so many beats * 256
extern const Played played[];
#endif
void studio_picture(DemoPixel *px, const Sync *s, int32_t b, uint32_t which);   // the scene `which` of the show, at beat b * 256
