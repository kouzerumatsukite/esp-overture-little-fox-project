# Read-only movie loader (R4 prototype)

[Roadmap](../ROADMAP.md) · [loader design](../docs/content-loader.md) · [ESPMovie format](../docs/espmovie-format.md)

**Off by default, read only, not tried on a real board.** A normal `./build.sh` does not contain any of this. `MOVIE_LOADER=1 ./build.sh` adds a loader that runs once at power-up, before sound and pictures start, and then gets out of the way. It never erases, programs or formats flash, never searches for a partition, and leaves nothing mounted, so playback does no filesystem or flash work. The show itself is still the built-in one: playing a pack needs the movie format (R1 to R3) and comes with R6. Copying a new file into the cache is R5.

## What it does at power-up

1. Checks the chosen layout against the chip before reading any flash: the exact JEDEC size, every boundary on a 4 KiB sector, firmware below the cache, the cache inside the mapped first MiB and below LittleFS, and the program image ending before the cache. Anything else, including an unknown flash size, is refused.
2. Reads the cache slot's header through the mapped window and accepts it only when every field, its CRC and the exact commit word are right, and the pack it describes passes its CRC and its own structural check.
3. Mounts the layout's LittleFS partition read-only with the exact block size and block count. Another geometry (for example the Arduino core's 8 KiB blocks) does not mount; nothing is formatted.
4. Reads the selected file (`/movies/overture.espmovie`, or `-DMOVIE_PATH=...`) once, comparing it word for word with the cache. A file that differs is validated structure by structure.
5. Binds the cache as a mapped view and reports one of: exact copy, cached with the file gone, cached with the file refused, cached while a different valid file waits, or nothing bound.

Until the ESPMovie reader exists (R2), the only pack it accepts is an ESPTB tracker song, as the roadmap suggests for R4. An ESPMovie file is recognised and refused as "needs R2".

## Layouts

Physical flash offsets, `[start, end)`, from [layout.h](layout.h). Both are for a 4 MiB chip and use the LittleFS place and 4 KiB blocks of Minespclone's no-SDK adapter.

| | Firmware | Cache slot | Never touched | LittleFS | Never touched |
| --- | --- | --- | --- | --- | --- |
| 1, standalone (design doc) | 0x000000–0x040000 | 0x040000–0x100000 | 0x100000–0x200000 | 0x200000–0x3F8000 | 0x3F8000–0x400000 |
| 2, R4 trial (default) | 0x000000–0x0E0000 | 0x0E0000–0x100000 | 0x100000–0x200000 | 0x200000–0x3F8000 | 0x3F8000–0x400000 |

Layout 1 is the candidate from the design document; today's 800 KB all-in-one image is far too big for it, and `MOVIE_LOADER=1 MOVIE_LAYOUT=1 ./build.sh` fails at link time on purpose. Layout 2 exists only so this prototype can run next to today's image: its 124 KiB of pack room holds tracker songs, not a whole movie. Neither layout is a promise about real boards yet.

## The cache slot

The header format is defined in [pack_cache.h](pack_cache.h): 16 words in the slot's first sector (magic, version, layout, offsets, pack length, pack CRC-32, kind, path CRC, header CRC), with a fixed commit word written last. The pack starts on the next sector. R4 only reads it; the PC tool below writes it into files. It is the target for the R5 writer.

## Trying it on the PC

```sh
node loader/test/loader.mjs
```

needs only node and gcc. It makes ESPTB files from the show's own music with the tracker's packer (`music/song-data.mjs`), builds pre-provisioned 4 MiB flash images with `loader/tools/provision.c`, and checks 53 cases: cold boot on both layouts, blank and empty chips, deleted files, damaged songs whose checksum was recomputed, ESPMovie and junk files, wrong LittleFS geometry, lost superblocks, uncommitted or partly committed caches, header and length errors, caches for another layout or path, wrong flash sizes, an image that reaches into the cache, and too little work memory. In every case the test fails if the loader changes a byte of the chip image, reads flash outside the LittleFS partition, or looks outside the cache slot. The test links no flash write or erase function at all.

`provision` writes files only, never to a board:

```sh
gcc -O2 -Iloader loader/tools/provision.c loader/layout.c loader/esptb.c loader/littlefs/lfs.c loader/littlefs/lfs_util.c -o provision
./provision --layout 2 --file song.esptb --out trial --firmware build/overture-demo.bin
```

gives `trial-littlefs.bin` (for 0x200000), `trial-cache.bin` (for 0x0E0000) and, with `--firmware`, `trial-flash.bin`, a whole 4 MiB image for an emulator. Do not flash these to a board you care about: they replace whatever is in those regions, and the layout has not been checked on real hardware.

CI ([movie-loader.yml](../.github/workflows/movie-loader.yml)) runs the PC test, builds all three screens with `MOVIE_LOADER=1`, checks that a default build has no loader and that the loader's LittleFS has no write functions, and boots four provisioned images in espemu, checking that the emulator saw no flash write and the show went on.

## Memory and time

It borrows the 6 KiB picture buffer (`px` in `engine/main.c`) for its state, under 1 KiB, before the first picture exists, and adds only a small view record to RAM. On the PC a ready 51 KB song is read about 155 KB in total (the cache twice through the mapped window, the file once). A file that differs from the cache is validated through a 64-byte window, which costs much more LittleFS reading (about 1 MB for that song); R5 should validate after copying instead. No timing on a real ESP8266 has been measured.

## Where the code comes from

- `littlefs/` is [LittleFS](https://github.com/littlefs-project/littlefs) 2.9.3, unchanged, under the BSD 3-Clause License ([littlefs/LICENSE.md](littlefs/LICENSE.md)), copied from the ESP32 Macro Tracker at commit [`5f189b6`](https://github.com/kouzerumatsukite/esp32-macro-tracker/tree/5f189b650c52f3bdb3439735efddc416096087ad/esp8266/src/littlefs). It is built with `LFS_READONLY` on the chip and in the loader's test.
- `esptb.c` and `esptb.h` are the tracker's ESPTB validator from the same commit, unchanged (MIT).
- `movie_loader.c` is adapted from the tracker's `esp8266/src/files.c` at that commit (MIT): the bounded read-only mount with 64-byte caches, the partition-bounded block reader, the 64-byte source reader for validation, and the chunked compare against a mapped copy. Changed: one explicit partition and exact block geometry instead of fixed candidates and superblock-reported sizes, one selected path instead of a folder walk, no scratch copy at all, and a committed cache header instead of reading songs back by their own headers.
- The partition place and block size follow Minespclone's [no-SDK FS adapter](https://github.com/kouzerumatsukite/Minespclone/blob/7264fb488ef5002a429f6754a594415af1a46e71/platforms/nosdk8266/shim/FS.h) (MIT). No code was copied from it: Overture's `player/boot.c` already has the IRAM read routine and the JEDEC capacity check, and its erase, program and format-on-mount paths are deliberately left out.
