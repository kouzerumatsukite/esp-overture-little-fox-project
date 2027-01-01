# R4 on the chip: read-only LittleFS and the active-pack cache

[Roadmap](../ROADMAP.md) · [loader design](../docs/content-loader.md) · [TLFS format](../docs/espmovie-format.md)

**Read only, opt-in, not tried on a real board.** The loader is not linked into the default ready-to-flash demo; the experimental integrated player explicitly enables it with `FS_MOVIE=1`. It adds the chip side that R4 still lacked on top of the host pieces already on main (`engine/tlfs-layout.h`, `engine/tlfs-source.c`, `engine/tlfs-cache.c` and the TLFC cache header): a read-only LittleFS mount, the boot-time look, a small probe firmware that runs it, a PC tool that makes pre-provisioned flash images, and tests. It never erases, programs or formats flash, never searches for a partition, and leaves nothing mounted.

## What `tlfs_device_boot()` does

1. Checks the chip before reading any flash: JEDEC size exactly 4 MiB, and the program image ending at or before 0x040000, as `tlfs_layout_candidate_fits()` asks. Today's 800 KB all-in-one demo does not fit, which is why the probe is its own firmware.
2. Probes the TLFC cache with `tlfs_cache_probe()`, reading only the cache slot, 0x040000 to 0x200000 at most. What lies behind 0x100000 can only be dots of [far pictures](../docs/espmovie-format.md#far-pictures).
3. Mounts LittleFS at 0x200000 to 0x3F8000 read-only with exactly 504 blocks of 4 KiB (Minespclone's no-SDK geometry). Another geometry, such as the Arduino core's 8 KiB blocks, does not mount; nothing is formatted.
4. Preflights `/movies/overture.tlfsmovie` (or `-DTLFS_DEVICE_PATH=...`) with `tlfs_source_probe()` and compares it with the cached movie byte for byte with `tlfs_source_equal()`.
5. Binds the cached movie at its mapped address (0x40241000) and reports one of: exact copy, cache kept because the file is gone, cache kept because the file was refused, cache kept while a different valid file waits (copying it in is R5), or nothing bound.

Before anything plays, `movie_open()` must still accept the bound movie. The integrated player below implements this gate; standalone build independence and full parity remain R6 work.

## Taking a new movie (`MOVIE_COPY=1`)

By default all of this only looks. The player that `./movie.sh --player` builds has `MOVIE_COPY=1`: a valid movie at `/show` that is not in the cache is checked completely and copied in with `stage-model.c`, once per start. `player/boot.c` erases and programs only inside the cache slot, whatever it is asked for. Not tried on a real board.

## Packed or as a folder

The path can hold the movie in two ways:

- **Packed:** one `.tlfsmovie` file.
- **As a folder:** `head.tlfs` (the 64-byte header and the section directory, with every section's length and CRC) and one file per section, `META.tlfs`, `ARTS.tlfs` and so on. `node loader/tools/split-movie.mjs MOVIE DIR` makes it from a packed movie, and `--join DIR OUT` puts it back together byte for byte.

A change to one section then means uploading that section's file and the small `head.tlfs`, not the whole movie. Upload the section files first and `head.tlfs` last. Until the new head is there, the sections do not match its CRCs, so the chip refuses the folder instead of mixing old and new parts. Files starting with a dot are taken as uploads in progress and left out.

The chip reads `head.tlfs`, checks that the folder holds exactly the files it lists with exactly their lengths (nothing missing, nothing extra, no folder inside), and then runs the same TLFS checks and byte-for-byte cache comparison on the movie the files join into, without joining them anywhere. The report says how many files differ from the cache. Copying a changed folder into the cache is R5, like copying a changed file.

This is a chip format, made from the packed movie. The unpacked folder of `studio/export-movie.mjs --unpacked` stays the PC editing format: edit there, repack, and split for the chip. A section holds all items of its kind, so one changed picture still means a new `ARTS.tlfs`; finer pieces would need the movie format to change.

## Try it on the PC

```sh
node loader/test/device.mjs
TLFS_MOVIE=build/overture/overture.tlfsmovie node loader/test/device.mjs   # after PC=1 MOVIE=1 ./build.sh
```

needs only node and gcc for the first line. It makes small movies that pass the TLFS preflight, builds whole 4 MiB chip images with `loader/tools/provision.c`, and checks 59 cases (four more with the exported show): cold boot, blank and empty chips, deleted files, a folder at the path, damaged, junk, empty, odd-length and oversized files, damaged or uncommitted caches, a commit marker cut off half way, header, layout, length and checksum errors, 8 KiB LittleFS blocks, lost superblocks, wrong flash sizes, an image that reaches into the cache and too little work memory, and for movie folders: an exact copy, one section changed, no cache yet, an upload in progress, a new section with an old head, a missing section, a missing or junk head, an unlisted file, a folder inside, a section of the wrong length, and either feature mask set (both must be zero in draft v1.0). In every case the test fails if a byte of the chip image changes or if flash is read outside the LittleFS partition and the cache slot. The test links no flash write or erase function at all.

## The probe firmware and pre-provisioned chips

```sh
loader/build-probe.sh                      # build/tlfs-probe.bin, about 40 KB; needs the ESP8266 toolchain as ./build.sh does
gcc -O2 -Iengine -Iloader loader/tools/provision.c engine/tlfs-source.c engine/tlfs-cache.c loader/littlefs/lfs.c loader/littlefs/lfs_util.c -o provision
./provision --file build/overture/overture.tlfsmovie --firmware build/tlfs-probe.bin --out chip
```

`chip-flash.bin` is a whole 4 MiB chip for an emulator; `chip-littlefs.bin` belongs at 0x200000 and `chip-cache.bin` at 0x040000. The tool writes files only. Do not flash these to a board you care about: they replace whatever is in those regions, and this layout has not been checked on real hardware.

CI ([tlfs-device.yml](../.github/workflows/tlfs-device.yml)) runs both PC tests, builds the probe and checks that its LittleFS has no write functions and that the code that turns the flash cache off sits in IRAM, then boots eight provisioned chips in espemu with the exported show, two of them with the movie as a folder, and checks that the emulator saw no flash write.

## Memory

The loader's state is under 2 KiB, borrowed from the caller only while it looks (the probe gives it 4 KiB). It reads through 256-byte aligned chunks, as the TLFS checks ask.

## Where the code comes from

- `littlefs/` is [LittleFS](https://github.com/littlefs-project/littlefs) 2.9.3, unchanged, under the BSD 3-Clause License ([littlefs/LICENSE.md](littlefs/LICENSE.md)), copied from the ESP32 Macro Tracker at commit [`5f189b6`](https://github.com/kouzerumatsukite/esp32-macro-tracker/tree/5f189b650c52f3bdb3439735efddc416096087ad/esp8266/src/littlefs). The chip and the loader's test build it with `LFS_READONLY`.
- The LittleFS part of `tlfs-device.c` is adapted from the tracker's `esp8266/src/files.c` at that commit (MIT): the bounded read-only mount with 64-byte caches and the partition-bounded block reader. Changed: one explicit partition and exact block geometry instead of fixed candidates and superblock-reported sizes, one selected file instead of a song search, no scratch copy, and the TLFS checks in place of the ESPTB ones.
- The partition place and block size follow Minespclone's [no-SDK FS adapter](https://github.com/kouzerumatsukite/Minespclone/blob/7264fb488ef5002a429f6754a594415af1a46e71/platforms/nosdk8266/shim/FS.h) (MIT). No code was copied from it: `player/boot.c` already has the IRAM read routine and the JEDEC check, and its erase, program and format-on-mount paths are left out on purpose.
- `player/boot.c` changed in one place: `flash_jedec_id()` is now `noinline`. It turns the flash cache off, and GCC had folded it into `flash_capacity()`, which runs from flash, so it crashed the first time anything asked for the chip's size (seen in espemu). No earlier build called it.

### Integrated read-only playback experiment (29 December 2026 WITA)

With the optional integrated loader, `MOVIE=1 CACHE_MOVIE=1 FS_MOVIE=1 ./build.sh` produces `tlfs-fs-player[screen suffix].bin`. The preflight reader mounts the selected packed file or binary-section folder, compares with the committed cache and unmounts; the player validates the mapped cache with full `movie_open()` before starting audio/display. A changed source waits; a valid old cache may play if the source is absent or invalid. No valid cache means UART recovery only. The loader borrows the existing 6,144-byte logical pixel buffer before playback and clears it afterwards, avoiding a new permanent bulk allocation. LittleFS is built read-only/no malloc, with size optimization. Candidate firmware image/linker bounds remain unchanged. CI adds all three panels and OLED packed/folder/changed/missing/no-cache boots, tests unchanged flash and audio gaps. PR #19 original CI passed the read-only boot cases on all three display targets (run 52549265470). After PR #17 merged, both sets of CI jobs are retained; the integrated tests now require positive picture throughput and add an envelope-valid but semantically invalid cache rejection. Updated CI pending. Physical hardware, long-run parity, measured memory/boot cost, full streaming semantic validation and R5 writes are still open.

### Reusing the read-only ready fixture in CI

The three integrated-player panels use the same provisional LittleFS geometry
and movie. Build their shared ready cache and filesystem **once**, using the
existing host provisioner, then compose emulator images with the individual
firmware. The preparation step checks the complete provisioner image against
the layout header; the consumer verifies both partition digests, the expected
movie digest and firmware bounds before writing its own 4 MiB image. These
commands only create files, and do not authorize flashing real devices.

```sh
# Using the exported .tlfsmovie and the host provision tool from above:
python loader/tools/shared-fixture.py prepare --provision ./provision \
  --movie build/overture/overture.tlfsmovie --out shared-ready
# Share the shared-ready directory as a CI artifact; no image needs reformatting.
python loader/tools/shared-fixture.py compose --fixture shared-ready \
  --movie build/overture/overture.tlfsmovie --firmware build/tlfs-fs-player.bin \
  --out ready-flash.bin
# Optional host regression against provision.c using three distinct firmware sizes.
python loader/test/shared-fixture-check.py --provision ./provision \
  --movie build/overture/overture.tlfsmovie
```

The existing malformed/fallback tests still produce their own deliberately
different fixtures. An image composed with the shared ready fixture is
byte-identical to the old provisioner output for the same movie and firmware.
