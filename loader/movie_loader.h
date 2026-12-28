// Read-only movie loader, R4 prototype (loader/README.md). Built only with MOVIE_LOADER=1; off by default.
//
// At power-up, before sound and pictures start, it checks the flash layout, reads the active-pack cache
// and the selected file on the LittleFS partition, and binds the cache as a mapped view when it is a valid,
// committed copy. It never erases or programs flash, never formats, never searches for partitions, and
// leaves nothing mounted: playback afterwards does no filesystem or flash work.
#pragma once
#include <stdint.h>
#include "layout.h"

#ifndef MOVIE_LAYOUT
#define MOVIE_LAYOUT 2u                    // layout.h; 2 = the trial layout that leaves today's image alone
#endif
#ifndef MOVIE_PATH
#define MOVIE_PATH "/movies/overture.espmovie"
#endif

enum {                                     // what is bound
  MOVIE_NONE,                              // nothing: the firmware's own show, or a recovery screen later
  MOVIE_READY,                             // the cache is a byte-for-byte copy of the selected file
  MOVIE_CACHED_NO_SOURCE,                  // the file is gone or unreadable; the valid cache plays
  MOVIE_CACHED_SOURCE_BAD,                 // the file is damaged or unsupported; the valid cache stays and plays
  MOVIE_CACHED_NEW_WAITS,                  // a different valid file waits; copying it in is R5, not enabled
};
enum {                                     // the selected file
  SOURCE_NOT_LOOKED, SOURCE_NO_FS, SOURCE_MISSING, SOURCE_SIZE, SOURCE_UNSUPPORTED, SOURCE_DAMAGED, SOURCE_VALID
};
enum {                                     // the cache slot
  CACHE_NOT_LOOKED, CACHE_EMPTY, CACHE_HEADER, CACHE_OTHER_LAYOUT, CACHE_OTHER_PATH, CACHE_UNCOMMITTED, CACHE_SIZE,
  CACHE_UNSUPPORTED, CACHE_DAMAGED, CACHE_VALID
};

typedef struct {
  const uint32_t *pack;                    // the bound pack in mapped flash, whole words; 0 = none
  uint32_t bytes, kind;                    // its length and PACK_KIND_* (pack_cache.h)
  uint32_t state, source, cache, layout;   // MOVIE_*, SOURCE_*, CACHE_*, LAYOUT_* (layout.h)
  uint32_t source_bytes;                   // the file's length, when there is one
  uint32_t flash_read_bytes, mapped_read_bytes, us;   // what the look cost; nothing is ever written
} MovieView;

// Borrows `work` (word-aligned, at least movie_work_bytes()) only while it runs; it belongs to the
// caller again afterwards. Fills `view` and prints a short report on the serial line. Returns view->state.
uint32_t movie_boot(uint32_t *work, uint32_t bytes, MovieView *view);
// The same with a layout and path of one's own, for the PC tests.
uint32_t movie_boot_with(const MovieLayout *layout, const char *path, uint32_t *work, uint32_t bytes, MovieView *view);
uint32_t movie_work_bytes(void);
const char *movie_state_why(uint32_t state);
const char *movie_source_why(uint32_t source);
const char *movie_cache_why(uint32_t cache);
