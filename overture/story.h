// What main.c has to know about this demo.
#include "song.h"                                       // DEMO_NAME, and DEMO_MS: then it begins again
#define DEMO_LED(s) ((s).voice_since[14] < 60u)         // the timpani
#define SOUND_US 1300u                                  // a piece of sound takes less than this
