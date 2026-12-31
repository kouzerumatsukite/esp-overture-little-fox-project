// The scenes of the Fox studio in the show: which one plays when, and what its triggers are fired with. engine/show.c plays them.
// With MOVIE=0 the tables are C that studio/build.mjs made (studio.c); with MOVIE=1 they are in the movie.
#pragma once
#include "movie.h"
#define FOX_WIDE                                          // all tables in whole words, as the flash of the ESP8266 wants them
#define FOX_FLASH
#define FOX_POLL() demo_poll()
#define FOX_MAX_TRIGGERS 8
void demo_poll(void);
#include "fox_scene.h"
void demo_art(DemoPixel *px, const Art *a, const FoxSprite *q);
void demo_layer(DemoPixel *px, const FoxSprite *q);
const Art *show_art(int32_t what);                       // a picture of the scene that is drawn now
#define FOX_DEMO(px, q) do { if ((q)->kind == FOX_ART) demo_art(px, show_art((q)->what), q); else demo_layer(px, q); } while (0)
#include "fox_art.h"
typedef struct { uint32_t at, trigger; FoxArgs with; } Fire;
#if !MOVIE
typedef struct { const FoxScene *scene; const FoxArt *art; const Art *const *arts; const Fire *fires; const int32_t *hooks; uint32_t many, again, ms; int32_t from, fit; } Played;   // again: with every turn of the scene. fit: stretched over so many beats * 256
extern const Played played[];
#endif
void studio_picture(DemoPixel *px, const Sync *s, int32_t b, uint32_t which);   // the scene `which` of the show, at beat b * 256
