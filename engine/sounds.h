// What happens in the sound at a certain moment: another song begins, or a sound out of a bank of macros is played beside it.
#pragma once
#include "player.h"
#define CUE_SONG 0x10000u
#define CUE_ON 0x20000u
#define CUE_HUSH 0x40000u
#define CUE_PAUSE 0x80000u
typedef struct { uint32_t at, what, how; } Cue;         // at: number of the block of 10 ms. what: a macro of the bank, or CUE_SONG | a song,
                                                        // or CUE_ON | the macro that goes on when the one before is over: its release,
                                                        // or CUE_HUSH | how loud the song is from now on, 0 to 256; how: in so many blocks it gets there,
                                                        // or CUE_PAUSE | 1: the song stands still, | 0: it goes on from there
                                                        // how: pitch, or the macro before | volume (0 to 15) << 8 | how many blocks it takes << 16
#ifdef LIVE
extern const Cue *cues; extern uint32_t cues_many;      // the page mixes the sounds in by itself, see studio/live.js
#define SOUNDS_ROOM 0
#elif MOVIE
#include "movie.h"
#define SOUNDS_ROOM 3                                  // maximum runtime SFX voices
#define SOUNDS_ACTIVE movie.sfx
#define cues ((const Cue *)(const void *)movie.cues)   // in the movie, three words each as here
#define cues_many movie.cues_many
#define bank ((const Song *)movie.bank)
const Song *show_song(uint32_t i); // active header, valid until the next song selection
#else
#include "cues.h"                                       // SOUNDS_ROOM: so many sounds at once, 0 if the show has none. A 4th takes the place of the one that is over first
extern const Cue cues[]; extern const uint32_t cues_many; extern const Song *const bank;
static inline const Song *show_song(uint32_t i) { return &songs[i]; }
#endif
#ifndef SOUNDS_ACTIVE
#define SOUNDS_ACTIVE SOUNDS_ROOM
#endif
void cues_start(uint32_t rate_num, uint32_t rate_den, uint32_t volume);
extern uint32_t song_rests;                             // the song stands still now: do not render it, its part of the mix is 0
int32_t cues_block(uint32_t block);                     // before a block is rendered. Returns the number of the song that begins now, or -1
void sounds_add(int32_t mix[SIDES][AUDIO_BLOCK], uint32_t count);   // after the song has been rendered: hushes it, and adds the sounds
