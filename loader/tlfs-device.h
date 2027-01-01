// The chip side of R4: a read-only look at the movie on LittleFS and the active-pack cache, at power-up.
// Built only into the probe firmware (loader/build-probe.sh) and the PC tests; nothing else links it.
//
// It checks the chip against the candidate layout of engine/tlfs-layout.h, probes the TLFC cache with
// engine/tlfs-cache.c, mounts the LittleFS partition read-only with the exact block size and count, preflights
// the selected .tlfsmovie with engine/tlfs-source.c, and compares the two byte for byte. The path may also be a
// movie folder (loader/tools/split-movie.mjs: head.tlfs and one file per section), which is checked as the movie
// it joins into, without joining it anywhere. It never searches for a partition, never writes to LittleFS and leaves
// nothing mounted. MOVIE_COPY=0 (as built by default): it writes nothing at all. MOVIE_COPY=1: a file that is not in the
// cache is checked completely (movie_check_source) and then copied there, once per start, with loader/stage-model.c.
#pragma once
#include <stdint.h>
#include "tlfs-layout.h"

#ifndef MOVIE_COPY
#define MOVIE_COPY 0
#endif
#ifndef TLFS_DEVICE_PATH
#define TLFS_DEVICE_PATH "/movies/overture.tlfsmovie"
#endif
#define TLFS_DEVICE_FS_BLOCK 4096u         // Minespclone's no-SDK LittleFS: 504 blocks of 4 KiB in 0x200000..0x3F8000
_Static_assert((TLFS_LAYOUT_FS_END - TLFS_LAYOUT_FS_START) % TLFS_DEVICE_FS_BLOCK == 0u, "whole LittleFS blocks");

enum {                                     // what is bound
  TLFS_NONE,                               // nothing: the firmware's own content, or a recovery screen later
  TLFS_READY,                              // the committed cache is a byte-for-byte copy of the file
  TLFS_CACHED_NO_SOURCE,                   // the file or the filesystem is gone; the valid cache stays bound
  TLFS_CACHED_SOURCE_BAD,                  // the file was refused; the valid cache stays bound
  TLFS_CACHED_NEW_WAITS,                   // a different valid file waits; this firmware does not copy (MOVIE_COPY=0)
  TLFS_COPIED,                             // MOVIE_COPY=1: the file was new; it is in the cache now, checked byte for byte
  TLFS_COPY_FAILED,                        // MOVIE_COPY=1: it could not be copied. The old movie is bound if it was not touched yet
};
enum {                                     // the chip and the layout
  TLFS_CHIP_OK, TLFS_CHIP_CAPACITY, TLFS_CHIP_IMAGE, TLFS_CHIP_WORK
};
enum {                                     // the selected file
  TLFS_FILE_NOT_LOOKED, TLFS_FILE_NO_FS, TLFS_FILE_MISSING, TLFS_FILE_FOLDER_SET, TLFS_FILE_SIZE, TLFS_FILE_IO,
  TLFS_FILE_HEADER, TLFS_FILE_DIRECTORY, TLFS_FILE_CHECKSUM, TLFS_FILE_VALID
};
// The cache keeps TlfsCacheResult (engine/tlfs-cache.h) + 1, so that 0 means not looked at.

typedef struct {
  const uint32_t *words;                   // the bound movie in mapped flash; 0 = none. movie_open() must still pass (R6)
  uint32_t bytes, checksum;                // its length and TLFM checksum
  uint32_t state, chip, file, cache;       // TLFS_* above; cache = TlfsCacheResult + 1
  uint32_t file_bytes;                     // the file's length (a folder: the movie it joins into), when there is one
  uint32_t parts, changed;                 // a folder: its files, and how many of them differ from the cache
  char refused[16];                        // a folder: the first file that does not belong or does not fit
  uint32_t flash_reads, flash_read_bytes, us;   // what the look cost
  uint32_t erased, written, copy;          // MOVIE_COPY=1: sectors and pages of the cache, and the TlfsStageResult
} TlfsDeviceView;

// Borrows `work` (word-aligned, at least tlfs_device_work_bytes()) only while it runs. Prints a short report on
// the serial line and returns view->state. `path` 0 means TLFS_DEVICE_PATH.
uint32_t tlfs_device_boot(const char *path, uint32_t *work, uint32_t bytes, TlfsDeviceView *view);
uint32_t tlfs_device_work_bytes(void);
#if MOVIE_COPY
void screen_loading(const char *title, const char *name, uint32_t part);   // engine/main.c: part of 256. title 0: make the screen dark again
#endif
const char *tlfs_device_why(uint32_t state);
const char *tlfs_device_chip_why(uint32_t chip);
const char *tlfs_device_file_why(uint32_t file);
const char *tlfs_device_cache_why(uint32_t cache);
