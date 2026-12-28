// From the ESP32 Macro Tracker (MIT), esp8266/src/esptb.h at 5f189b650c52f3bdb3439735efddc416096087ad, unchanged.
#pragma once
#include <stdint.h>
typedef int (*SongWordReader)(void*,uint32_t,uint32_t*);
int esptb_valid(SongWordReader,void*,uint32_t);
