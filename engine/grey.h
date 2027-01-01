// Real greys on a one-bit SSD1306: the panel shows two to four pictures one after another, each half as bright as the one before.
#pragma once
#include "quant.h"
extern uint32_t grey_bits, grey_plane_us, grey_shown, grey_sent, grey_late;   // planes per picture, time per plane; pictures and planes so far, late plane releases
#if MOVIE_COPY
void grey_loading(const char *title, const char *name, uint32_t part);   // before the show: a title, a bar (part of 256) and a name
#endif
uint32_t grey_start(void);                              // finds the panel: OLED_NONE, OLED_SPI, or OLED_GPIO, which is too slow for greys
void grey_set(uint32_t bits);
void grey_poll(void);                                   // never waits
uint32_t grey_present_us(void);                         // estimated time until next picture release
uint32_t grey_pause(void);                              // so many microseconds are free for something else
Planes *grey_next(void);                                // room for the next picture, or 0
void grey_commit(void);
