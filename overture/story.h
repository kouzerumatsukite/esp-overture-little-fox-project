// What main.c has to know about this demo.
#if MOVIE
#include "movie.h"
#define DEMO_MS (movie.ms)
#else
#include "song.h"                                       // DEMO_NAME, and DEMO_MS: then it begins again
#endif
#define DEMO_LED(s) ((s).voice_since[14] < 60u)         // the timpani
#define SOUND_US 1300u                                  // a piece of sound takes less than this
