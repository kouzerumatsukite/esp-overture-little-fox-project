# Overture — reusable movie player roadmap

For *Peek!*, [replay scenes and track polish](https://kouzerumatsukite.github.io/esp-overture-little-fox-project/roadmap/) or use the [Markdown checklist](docs/peek-polish.md).

**Namespace:** TLFS — The Little Fox Show. The draft playback and shared-library formats now use TLFM/TLFR/TLFL magic and TLFS extensions; existing authoring inputs remain compatible.

**Planning baseline:** 29 December 2026 (WITA, UTC+08:00) · main [`7344f07`](https://github.com/kouzerumatsukite/esp-overture-little-fox-project/commit/7344f07262e00087f22d61c1178f318b72dba16a)

**Status:** proposal, not a shipped file loader. Keep the existing build and playable demo working until the following milestones pass.

## Destination

TLFS Studio exports an editable project as today, or a compact `.tlfsmovie` playback package. The device has a reusable, bare-metal player firmware. A new movie can replace the scene, art, animation, dialogue, maps, cameras, music and sound effects **without compiling or reflashing the executable**. The same movie is usable by all three supported displays. New rendering algorithms still require firmware changes.

```mermaid
flowchart TD
    A[TLFS Studio / .fox.json] --> B[Host packer]
    M[Macro Tracker / .esptm] --> B
    B --> C[.tlfsmovie]
    C --> D[LittleFS /movies]
    D --> E[Validate while stopped]
    E --> F[Reserved mapped active pack]
    F --> G[Reusable ESP8266 player]
    G --> H[SSD1306]
    G --> I[ST7735]
    G --> J[ILI9341]
    E --> K[Last valid cache or recovery screen]
```

- [Playback format design](docs/espmovie-format.md) — file structure, stable references, capabilities, exporter and validation.
- [LittleFS loader and flash layout](docs/content-loader.md) — bounded storage, staging, recovery, safety, RAM and test plan.
- [Native color scanline renderer roadmap (N0–N9)](docs/native-renderer-roadmap.md) — native ILI9341, progressive/interlaced fields, bounded RGB565 composition, and display cadence; parallel to R0–R9.

## Current situation

| Component | Today | Destination |
| --- | --- | --- |
| Artwork, joints, tiles and world | `overture/gen.py` writes `art.c/h` | Typed packed records and payload in the movie |
| Scene, story and timeline | `studio/build.mjs` writes `studio.c`, `story.c`, `layers.h`, `cues.c/h` | Scene records, keys, cameras, triggers, story and cue tables; one compiled runtime |
| Music and sound bank | `music/song-of-show.mjs`, `song-to-c.mjs` generate C and build-dependent constants | Validated ESPTB data and song/cue metadata |
| Display and effects | C in `engine/`, `player/`, `overture/scenes.c` | Keep algorithms in firmware; expose their supported parameters through movie data |
| Preview | TLFS Studio C/WASM live engine and full-colour art | Same movie semantics and package reader for chip preview; full-colour editing remains separate |
| Deployment | Build and flash one all-in-one image | Flash player once; update the movie separately |

Not everything is data yet: several Overture-specific C layers, walking paths, art roles, hook argument conventions, beat timing and fonts are currently linked into the show. Runtime-loaded movies must preserve their semantics first, then gradually make them reusable. Do not substitute missing expressions or alter the movie merely to make packing easier.

## Milestones

| ID | Work | Exit gate | State |
| --- | --- | --- | --- |
| R0 | Freeze reproducible baseline and inventory | Current main, project/song hashes, image/ELF size, RAM/IRAM/stack, video/audio hashes and complete CPU traces on each panel recorded with tool revisions | [x] simulated (29 Dec 2026); filter variants and board runs open |
| R1 | Separate the runtime from generated data | Export deterministic binary data from one normalized project; compile the legacy and embedded-pack paths with the same sources; prove host parity | [x] host and chip builds, see [R1 result](#r1-result) |
| R2 | Define and validate the portable movie ABI | Versioned, bounded offset-based tables, stable IDs, required features, independent JS/Python exporter and C reader; corrupt inputs cannot escape a section or crash playback | [ ] |
| R3 | Make show content truly replaceable | Move art/rigs/maps/word-packed text, world sizes/path, timeline, beats, scenes, camera/trigger flags, songs, bank and cues into the pack; no build-generated movie constants left in standalone build | [ ] |
| R4 | Bring up read-only LittleFS and the active-pack loader | Reuse tracker mount/reader and Minespclone flash primitives; explicit partition layout, validated placement, working cold boot from a preprovisioned pack; no erase/write by default | [~] host preflight, read-only device and integrated emulator boot; physical validation open |
| R5 | Implement safe content activation | Dedicated, opted-in managed cache; validate source before erase, verify copied bytes, commit last, recover after interrupted updates; no touch outside approved regions | [~] host and espemu, opt-in with `MOVIE_COPY=1`; real boards open |
| R6 | Prove standalone device playback | Boot one unchanged firmware per display profile with two distinct movie packages, including new artwork and music; host/emulator parity and physical board tests; no filesystem work in frame/audio loops | [ ] |
| R7 | TLFS Studio export and board workflow | Export playback package without Xtensa toolchain, show compatibility/size issues, documented LittleFS uploader, preview and select/reload while stopped; USB integration only after safe upload tests | [ ] |
| R8 | Generalize the demo engine | Reusable effect/layer registry, configurable story behavior and optional full-colour pack path; add new demo examples and capabilities without changing old packages | [ ] |
| R9 | Shared asset libraries across movies | Immutable content-addressed binary objects, movie recipes, compact library archives, bounded source resolution into the same active cache, Studio revision/asset sharing and measured storage savings | [ ] |

```mermaid
flowchart LR
    R0 --> R1 --> R2 --> R3 --> R4 --> R5 --> R6 --> R7 --> R8
    R2 --> R9a[ R9 host sharing ]
    R9a --> R9b[ R9 device + Studio ]
    R6 --> R9b
```

R1–R3 can iterate together on the host without touching a board. R4 may prototype the read-only FS using tracker fixtures in parallel with that data work; it must not become an enabled device update path until R3 and the R4 constraints hold. Do not start the automatic erase path before the partition and failure tests pass.

### R0 — measure before changing

Historical nearest-neighbor espemu full-show profile (approximately 177.5 seconds, 160 MHz; budget 29.952 ms / 33.39 fps). Reproduce this at the baseline revision and archive fresh machine-readable traces rather than assuming these numbers are still current.

| Screen | Mean frame-budget use | Peak | Frames over 100% | Submitted pictures/s |
| --- | ---: | ---: | ---: | ---: |
| SSD1306 | 67.77% | 99.67% | 0 / 5,926 | ~33.39 |
| ST7735 | 44.75% | 89.34% | 0 / 13,168 | 74.19 |
| ILI9341 | 90.19% | 118.38% | 349 / 6,552 | 36.91 |

The OLED has almost no worst-frame headroom. TFT values include display service/blocking relative to the same reference budget, not an assertion that every panel runs at exactly 33.39 fps. The ILI9341 already exceeds that budget at some points; a new loader must not make those worse. Existing TFT timing is tinted luma, not a benchmark of full-colour artwork. Capture timestamp reversals rather than dropping frames. See `workshop/test/frame-profile.py` and the [workshop notes](workshop/README.md).

#### Measured R0 baseline (simulated)

Measured 29 December 2026, 07:49 WITA, on main [`c9ba85a`](https://github.com/kouzerumatsukite/esp-overture-little-fox-project/commit/c9ba85a5e68e3865d7c025419e70be77fd798ba5). Its code is the same as `7344f07`; only documents changed since. Nearest sampling, default build (250% volume, 8 shades on the OLED profile). Everything below comes from espemu and the PC build. **No physical board has run this baseline yet.**

The numbers, the tool revisions and every frame of the first show are in [`workshop/baseline/r0/`](workshop/baseline/README.md). `.github/workflows/baseline.yml` measures them again.

| Screen | Frames | Mean | p95 | p99 | Peak (at) | Over 100% | Pictures/s | Slowest loop |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| SSD1306 | 5,926 | 67.81% | 78.51% | 84.53% | 99.66% (27.6 s) | 0 | 33.39 | 21.88 ms |
| ST7735 | 13,167 | 44.75% | 55.81% | 65.13% | 88.91% (111.9 s) | 0 | 74.18 | 26.65 ms |
| ILI9341 | 6,548 | 90.24% | 100.36% | 107.26% | 118.05% (65.0 s) | 365 | 36.89 | 35.38 ms |

The ILI9341 trace also has 1,494 scene timestamp reversals (max 130 ms), kept as measured.

| Shipped image | Image | Code | Asset | Song | Timeline | Generated code | IRAM free | DRAM free | Mapped flash free | Deepest stack |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| SSD1306 | 812,212 B | 78,209 B | 561,580 B | 62,282 B | 31,848 B | 12,600 B | 5,188 B | 4,544 B | 233,472 B | 2,160 B |
| ST7735 | 809,272 B | 75,271 B | 561,580 B | 62,282 B | 31,848 B | 12,604 B | 6,172 B | 5,656 B | 237,568 B | 2,096 B |
| ILI9341 | 809,372 B | 75,358 B | 561,580 B | 62,282 B | 31,848 B | 12,604 B | 6,172 B | 5,656 B | 237,568 B | 2,080 B |

- Composition is the mapped flash code section (`.irom0.text`) split by input object: asset = `art.o`, song = `songs.o` and `cues.o`, timeline = data of `story.o` and `studio.o`, generated code = code that those generators emit (e.g. `studio_picture`). About 668 KB of the image is movie data today; moving it out would leave roughly 880 KiB of the 1 MiB mapped window for a movie slot (estimate only).
- DRAM free is the room between `.bss` and the ROM's data; nothing writes there today. The stack starts at 0x3FFFFFF0 and uses at most 2,160 B, leaving about 6 KB above the ROM data. Loader scratch: none yet (`TRACKER_SCRATCH_START` is 0).
- Whole-show SHA-256 from the PC build (logical frames before the panel, 8,890 frames; PCM 8,533,920 samples at 100% volume): sound `f4c70b56…`, 4 shades `4fe50c16…`, 8 shades `4adc654a…`, 16 shades `9aa02d0d…`, with per-second hashes in `baseline.json`. Project `overture.fox.json` `859964ee…`, song `song.json` `8c9e732f…`.
- Tools: xtensa-lx106-elf-gcc 10.3.0 (esp-quick-toolchain 3.2.0), esptool 5.7.0, Node 22.23.5, Python 3.12.3, numpy 2.6.0, OpenCV 5.1.0.95, cairocffi 1.7.1, espemu `dfd88cf`, host gcc 13.3.0, ubuntu-24.04 runner.
- Still open in R0: the bilinear, 2×2 AA and TFT-filter variants (run **R0 baseline** with a sampling choice once the workflow is on main), the font/expression/timing/movement/transition/camera checks, and SSD1306, ST7735 and ILI9341 runs on real boards.

- Add machine-readable composition (code vs asset/song/timeline sections), peak stack, loader scratch and mapped-slot capacity to the build report.
- Keep nearest, bilinear, 2×2 AA and TFT filtering results separate; nearest remains the initial regression reference. Keep defaults including 250% volume.
- Use the approved latest TLFS Studio project as the golden movie; compare PCM and logical frames before panel transfer, not only screenshots. Record font, expression, timing, movement, transition and camera checks.

### R1–R3 — data separation and semantics

1. Refactor `gen.py`, `studio/build.mjs` and song utilities to produce normalized, deterministic content before any C emission. Preserve the existing C backend for comparison. Do not parse generated C or depend on ELF addresses as a permanent package format.
2. Move generated playback functions (e.g. `studio_picture`) into ordinary runtime C. Add a shared `MovieView`/typed accessors for legacy-embedded and mapped-binary content. Keep the hot pixel/sample paths reading contiguous aligned flash.
3. Replace positional asset name assumptions in `scenes.c`, `draw.h` and procedural layers with validated semantic roles; convert world extents, beat counts/step, duration and title to movie fields. Preserve row-pack sharing, clipping, rig joints, actor poses, screen attachment, parallax, flash/opacity and all story/cue semantics.
4. Define one stable registry for existing C layers and hooks (IDs and arguments); reject unsupported required IDs at export/load rather than silently rendering the wrong thing. Overture's special layers can remain in firmware for v1; making general-purpose replacements is R8.
5. Replace the generated song array and cue bank pointers with validated ESPTB-backed song views. Allocate a fixed, measured runtime sound-effect voice budget instead of compiling it from the movie; reject movies needing more. Keep audio-led synchronization and reset behavior.
6. Development folder: independently replace individual normalized asset, scene, story, or song files; use a versioned manifest and deterministic repacking. The packed binary is the optimized delivery form; support incremental folder uploads in the future LittleFS workflow.
7. Golden tests: compiled vs packed host render and sound for the complete stock show. Export two projects with changed asset counts/lengths, world/story and song; they must use exactly the same standalone player binary.

### R1 result

29 December 2026, 07:40 WITA, [pull request 11](https://github.com/kouzerumatsukite/esp-overture-little-fox-project/pull/11). **Host and simulated only; nothing has run on a board.**

- `overture/gen.py`, `studio/build.mjs` (with `studio/pack.js`) and `music/song-of-show.mjs` first make plain content, `build/overture/movie/{art,show,music}.json`, then the same C as before from it. `art.c`, `art.h`, `studio.c`'s scene tables, `story.c`, `cues.c` and the exported C of every scene in `overture/studio` and `studio/projects` are byte for byte what they were.
- `studio/export-movie.mjs` packs that content and the songs (as ESPTB) into `build/overture/overture.tlfsmovie` (657.9 KB for the stock show). The same inputs give the same bytes; no C is read.
- `studio_picture()` is runtime code now (`engine/show.c`). `engine/movie.h` is the one view of the content for both paths: `MOVIE=0` reads the generated C, `MOVIE=1` the package through `engine/movie.c`, which checks it first. `overture/scenes.c` is the same source for both; the pictures it draws by name are roles (`engine/movie-roles.h`). With `MOVIE=0`, `scenes.o` compiles to the same machine code as before, and the studio's WebAssembly is unchanged.
- `workshop/test/movie-parity.sh` (CI, PC job): the full show, 8,890 logical frames (picture and scroller), the 3-bit planes and 8,533,920 samples are identical from C and from the package, nearest and `BILINEAR=1 AA=2`, built with ASan and UBSan. CI also builds `MOVIE=1` firmware for all three screens; it has not been flashed.
- At the initial R1 checkpoint, title/duration, SFX room and renderer constants remained build-generated; scene records had only shallow bounds checks. See the continuations below.

### R1 continuation — unpacked development and memory budget

- Export a manifest-based development folder and repack it without regeneration of C or other assets. The normalized folder round trip is checked in CI. The PC player accepts an external trusted binary to preview an edit without rebuilding.
- Bound scene cache moved into word-only spare IRAM; only one active music header and the SFX bank header are retained. MOVIE=1 now reserves a fixed three-voice SFX pool and chooses active voices from the package; the PC host uses package duration. This targets the initial MOVIE=1 chip link failures (DRAM/stack reservation); actual chip CI and profile are required before marking target playback passed.
- The directory bounds check and initial scene-cache capacity checks were hardened; full nested validation, remaining runtime constants, LittleFS activation and direct folder updates remain R2–R7.

### R2 continuation — checked scene references and runtime metadata

- The mapped reader now checks every nested scene array before publishing the movie view: key counts and ordering, renderer canvas and palette compatibility, rig steps and placements, picture pixel spans, map indices and ground columns, text letter ends, camera targets, triggers and their fires. It also checks cropped/packed art row spans, minimum role frame/word counts, story string termination and glyph indices, beat ordering, walk path bounds and sound cue indices.
- The same PC binary opens a second fixture with a different title and a rig, map, ground-follow, picture, text and trigger, using the regular packer. The regression suite mutates both packages, recalculates CRCs, and demands rejection of 42 invalid files. This is not yet the independent encoder/golden fixture or fuzz campaign required to close R2.
- Firmware now reads the movie title and playback duration from META, with no generated song header in the MOVIE=1 path. SFX capacity is a fixed engine limit, with active voices selected by the package. The layer/hook numbers and generated engine tables still need an independent standalone build check (R3).
- New bounds are conservative schema-1 renderer limits; verify against external Studio projects before freezing the format. No LittleFS writes, partition changes, or board sign-off in this step.

### R9 continuation — movies sharing a binary asset library

29 December 2026 WITA: implemented the host prototype in `studio/movie-library.mjs` ([design and wire formats](docs/shared-assets.md)). No TLFM ABI change, no new per-frame CPU cost because the existing player opens the same reconstructed bytes.

- [x] Trace offset-free packed payload blocks and key them by SHA-256, independent of the raw object's movie-local offset/name. Preserve standalone and individually editable development exports.
- [x] Store immutable shared objects and per-movie binary recipes (TLFR); replace a single recipe explicitly, keep old movies intact, verify every reconstructed byte.
- [x] Export a deterministic compact library archive (TLFL) with a fixed-size sorted index, avoiding one filesystem allocation per object. Extract any movie as the original standalone TLFM.
- [x] Host test: two related but distinct movies (title, camera, sprite pixel and artwork ordering changed) share 74 of 75 original objects; 1,347,492 standalone bytes become 764,856 compact library bytes, including its index (43.24% saved). File sizes are local normalized-input measurements, not LittleFS allocation or chip cache measurements.
- [ ] Implement the bounded read-only library source resolver and validate a selected movie before any R5 cache mutation. Measure scratch, hashes, read time, allocated filesystem bytes and actual cache writes. The active cache still holds a complete one-movie image; no direct rendering from LittleFS.
- [ ] TLFS Studio asset revision/selection UI, incremental upload and explicit revision propagation, safe reachability/GC and physical-board multi-movie tests.

### R4–R7 — deployment and regression gates

- No writes from automatic mount/discovery, no autoformat, no guessing partitions; explicitly provision a safe layout. See [loader design](docs/content-loader.md).
- Boot, select and stage only before audio/display deadlines start or after a defined safe stop. A valid unchanged package must not erase/program flash again.
- Keep the normal `./build.sh` all-in-one build and published ready-to-flash binary during migration; add an opt-in standalone build. The eventual documented player + movie release must be independently versioned.
- CI: golden image/audio comparison, malformed package/fuzz tests, power-cut and partition guard simulations, size/stack checks, all three target builds and complete espemu profiles. Real SSD1306, ST7735 and ILI9341 sign-off must be distinguished from simulated tests.
- R6 regression target: no new over-budget SSD1306 frames on the nearest baseline, no new audio underruns or OLED plane timing violations, no material ILI/ST regression. Investigate any repeatable increase beyond 1 percentage point in p95/total frame budget or >2% drop in throughput; these thresholds are planning targets, not measured results. Report absolute worst frames and missed-budget counts even when percentiles pass. Optional filters get their own budgets.
- R7 introduce `Export → Movie for the chip`, unpacked development folder export / individual file updates, independent package inspect/verify, then device upload. No per-edit C build. Only write to the named movie path on supported, verified storage; external flashing must preserve unrelated content. A reboot or explicit stopped reload selects the new movie; seamless hot swapping is not a v1 promise.

## What edits need a firmware rebuild?

| Change | After R6 |
| --- | --- |
| Dialogue, timing, beat map, title, cameras and transitions | No |
| Sprite sheets, rig keys, tails, tile maps, world paths and animations | No |
| Existing layers/effects and their supported parameters | No |
| Songs, SFX and synchronization cues within player limits | No |
| Display look/filter/driver options | Driver or build configuration changes may require a rebuild; runtime settings are a later extension |
| New effect/hook algorithms, codecs, unsupported features, or new hardware driver | Yes |

## Reuse, rather than rewrite

- [Minespclone no-SDK filesystem adapter](https://github.com/kouzerumatsukite/Minespclone/blob/7264fb488ef5002a429f6754a594415af1a46e71/platforms/nosdk8266/shim/FS.h) — reference for aligned SPI read/program/sector erase and a known 4 MiB filesystem layout. Reuse only the low-level primitives and licensing; do not inherit autoformat behavior.
- [ESP32 Macro Tracker ESPTB on LittleFS](https://github.com/kouzerumatsukite/esp32-macro-tracker/blob/5f189b650c52f3bdb3439735efddc416096087ad/docs/songs-on-littlefs.md), [loader](https://github.com/kouzerumatsukite/esp32-macro-tracker/blob/5f189b650c52f3bdb3439735efddc416096087ad/esp8266/src/files.c), [validator](https://github.com/kouzerumatsukite/esp32-macro-tracker/blob/5f189b650c52f3bdb3439735efddc416096087ad/esp8266/src/esptb.c) — reference for partition checks, partial reads, structural validation, mapped playback, scratch guards, test fixtures and song ABI. Its ESP8266 loader does not erase scratch automatically; managed activation is new work here.
- Keep the MIT and LittleFS notices for any imported code. Pin upstream revisions and record adaptations.

## Explicitly deferred

True full-colour TFT playback, ESP32/SD card backends, arbitrary live scripts from packages, over-the-air updates, editing a playback binary, and uninterrupted hot-swapping of content are not v1 requirements. Measure and choose any larger/streamed pack design separately if the mapped-window limit is reached.

Update this file as each milestone passes, with WITA date/time, commit/PR, test results and known hardware gaps. Until then the roadmap is a proposal rather than a claim of working support.

### Colour movies, slim movies and a player that takes a new folder (1 January 2027 WITA)

- **Colour (C1–C2 of [color-movie.md](docs/color-movie.md), with RGBA palettes instead of the proposed RGB332):** required feature bit 0. The ST7735 strip renderer now runs from a movie, too. Host: Peek! and the Overture, grey and colour, from C and from a movie, are the same picture for picture and sample for sample.
- **Slim movies:** a movie leaves out the pictures of the engine that its show never uses. Peek! in colour: 919,968 bytes to 300,252; the Overture 799,932 to 745,116, of 782,336.
- **R5 on the chip, opt-in (`MOVIE_COPY=1`):** `loader/tlfs-device.c` runs `loader/stage-model.c` with ROM erase and program calls that `player/boot.c` limits to the cache slot. The complete checker (`movie_check_source`) reads the folder before anything is erased. Sectors that already hold the right bytes stay. Host: every cut point for a new movie and for a one-byte edit. espemu: empty chip, unchanged start, another show in the folder, one word of the story changed (12 KB rewritten), and power lost in the middle of a copy.
- **`./movie.sh`** makes the folder, and the player with `--player`: 242 KB for the ST7735 in colour, 212 KB for the SSD1306. The default builds do not change; the grey ones are byte for byte the same.
- **Loading screen:** a title, a bar and the name of the piece that is being loaded, on the TFT and the OLED. The names come from an optional section `NAME`.
- Open: real boards, ILI9341 with double artwork, choosing between several shows, one file per picture, and the export in TLFS Studio.

### R4 host preflight foundation (29 December 2026 WITA)

- `engine/tlfs-source.c` reads through an exact, bounded `read_at` callback (at most 256 bytes per call), checks header/directory, known section prefixes and counts, duplicate tags, required sections, and section plus whole-file CRCs. It requires an immutable source snapshot, uses caller-provided scratch, and publishes summary data only on success. It has no filesystem or flash-write dependency.
- `engine/tlfs-layout.h` records the provisional 4 MiB candidate geometry and a host-side capacity guard. It is **not** a provisioned partition table or proof of flash ownership. Legacy firmware must never use the cache reservation.
- Host CI exercises the actual canonical exported movie plus short-read/I/O, corrupt header/checksum, length and capacity rejection. Nested semantic validation through `read_at`, physical image/linker measurement, LittleFS mount, metadata format, device boot and activation are still open. Preflight success does not authorize an erase or playback; full `movie_open()` semantics must be checked before mutation.

### R4 cache metadata reference (29 December 2026 WITA)

The host reference defines **TLFC v1**: 64 little-endian bytes at the fixed metadata-sector start. Words at offsets 0/4/8/12 are magic `TLFC`, version 1, header length 64 and candidate layout ID 1; 16/20 hold movie byte length and the TLFM whole-file CRC (with its checksum field zeroed). Offset 24 is CRC-32/ISO-HDLC over bytes 0–59 with bytes 24–27 zeroed. Bytes 28–59 must be zero. Offset 60 is an exact `CMIT` marker (`0x54494d43`), excluded from header CRC; erased `0xffffffff` and all other markers are invalid. The rest of the metadata sector is unused. The movie starts at fixed physical `0x041000`; no offsets in metadata are used as addresses. The candidate geometry still requires a separately provisioned standalone image and verified ownership.

`engine/tlfs-cache.c` checks geometry, marker, metadata and complete TLFM envelope/CRCs through bounded reads; `tlfs_source_equal()` compares exact bytes (two 256-byte buffers), not checksum equality. CI tests a synthetic flash image containing the actual exported movie, erased/uncommitted and incomplete markers, header byte corruption, wrong movie CRC, corrupt payload, I/O and geometry failures. These are read-only host primitives, not a power-cut-safe writer, full semantic source validator, device mount or authorization to activate anything. Before playback the existing mapped `movie_open()` must still succeed; before any erase full source semantics must be validated. Actual power interruption, erase order, write verification and device integration remain open.

### R4 preprovisioned cache boot experiment (29 December 2026 WITA)

`MOVIE=1 CACHE_MOVIE=1 ./build.sh` builds a separate `build/tlfs-player.bin` (TFT suffix for other panels), with no embedded `movie_pack.c`. The candidate linker region ends at the firmware boundary from `tlfs-layout.h`; the final packaged firmware is also size-checked. The existing build still generates host content/tables; this is not yet a source-independent standalone build. Cold boot checks JEDEC capacity and the mapped firmware end, probes the fixed TLFC slot using aligned mapped-word reads, then calls full `movie_open()` on the TLFM before starting audio/display. A rejected cache prints a UART diagnostic and stops, with no fallback and no writes. Default legacy and embedded builds are unchanged.

`workshop/test/tlfs-cache-image.c` is a host-only fixture constructor for a new erased emulator image, combining the small firmware and validated envelope at the fixed cache addresses. It refuses an existing output file; it is not a board uploader or a replacement for backing up real flash. CI builds all three cache variants and attempts OLED emulator boot with valid, erased and corrupt metadata/content. Short emulator CI passed (PR #14); startup cost, JEDEC behavior on physical hardware, standalone generator removal, LittleFS mount, source semantic validation and safe writes remain open. Do not flash an experimental full image over existing data.

### R4 chip side, read only (29 December 2026 WITA)

`loader/tlfs-device.c` mounts LittleFS read-only on the chip (0x200000 to 0x3F8000, exactly 504 blocks of 4 KiB, no format), preflights the selected `.tlfsmovie`, probes the TLFC cache, compares both byte for byte and binds the cached movie at its mapped address. `loader/probe.c` is a separate small firmware that runs it at power-up, because the all-in-one demo is far larger than the candidate 256 KiB firmware region. `loader/tools/provision.c` makes pre-provisioned chip images on the PC (files only). Host tests: 41 cases with small movies, plus the exported show in CI; every case also fails on any changed chip byte or a read outside the partition and the cache slot. espemu: the probe cold-boots six provisioned chips, including the exported show, with no flash write seen. Not tried on a real board. Open: `movie_open()` on the bound movie before playback, the standalone player (R6), and the folder question for the chip. PR [15](https://github.com/kouzerumatsukite/esp-overture-little-fox-project/pull/15).

PR #14 repaired cache boot: push CI 52524842377 passed all 15 jobs; OLED player 198,948 bytes, movie 673,732 bytes, 33 fps and zero reported audio gaps in the short emulator run. Valid/erased/corrupt flash images unchanged. JEDEC cache-off helper kept in IRAM with noinline. Combined loader/player integration and physical tests remain open.

### R4 movie folders on the chip, read only (29 December 2026 WITA)

The user asked for both packed and unpacked movies on the chip. A chip movie folder is `head.tlfs` (header and section directory) plus one file per section, made from the packed movie by `loader/tools/split-movie.mjs` and joined back byte for byte. `loader/tlfs-device.c` checks that the folder holds exactly the listed files and lengths, then runs the TLFS preflight and the byte-for-byte cache comparison on the joined movie without joining it, and counts the files that differ. Changing one section means uploading that file and `head.tlfs` (last); a half-uploaded folder fails the CRCs and is refused. The PC unpacked format of `export-movie.mjs --unpacked` is unchanged. Host: 12 folder cases; espemu: the exported show as a folder. Checked against main after PRs 14 and 18: both feature masks must be zero (issue 16), now refused for packed files and folders alike (6 more host cases, 59 in all), and CI provisions PR 14's cache boot player with the show kept as a folder in LittleFS, finds the firmware, cache header and movie byte for byte the same as PR 14's fixture tool writes, and boots it in espemu. Not tried on a real board; staging a changed folder into the cache is R5. PR [17](https://github.com/kouzerumatsukite/esp-overture-little-fox-project/pull/17).

### Issue #16 validation hardening (29 December 2026 WITA)

Current ESP8266 exporter profile rejects the reviewed count, text, duration and size mismatches, including the SFX bank's song slot, empty walk, 256-byte text limit and 65,535 keys (255 camera keys). The candidate 782,336-byte cache limit is checked before allocating the output package. Diagnostics identify the normalized record or scene. Both header feature masks must be zero in draft v1.0 pending an explicit registry; mapped reader also rejects the reviewed SCEN, PLAY, ROLE, META, TIME and STRY reserved words. Host regression cases recompute CRCs and test the canonical exported show. This does not yet implement every nested semantic check at export or through read_at, general padding checks, fuzzing, a stable registry, or physical hardware testing. Merged PR #18 passed CI.

### Integrated read-only playback experiment (29 December 2026 WITA)

With the optional integrated loader, `MOVIE=1 CACHE_MOVIE=1 FS_MOVIE=1 ./build.sh` produces `tlfs-fs-player[screen suffix].bin`. The preflight reader mounts the selected packed file or binary-section folder, compares with the committed cache and unmounts; the player validates the mapped cache with full `movie_open()` before starting audio/display. A changed source waits; a valid old cache may play if the source is absent or invalid. No valid cache means UART recovery only. The loader borrows the existing 6,144-byte logical pixel buffer before playback and clears it afterwards, avoiding a new permanent bulk allocation. LittleFS is built read-only/no malloc, with size optimization. Candidate firmware image/linker bounds remain unchanged. CI adds all three panels and OLED packed/folder/changed/missing/no-cache boots, tests unchanged flash and audio gaps. PR #19 original CI passed the read-only boot cases on all three display targets (run 52549265470). After PR #17 merged, both sets of CI jobs are retained; the integrated tests now require positive picture throughput and add an envelope-valid but semantically invalid cache rejection. Merged PR #19 passed all four workflows. Physical hardware, long-run parity, measured memory/boot cost, full streaming semantic validation and R5 writes are still open.

### R5 host-only activation transaction (30 December 2026 WITA)

`loader/stage-model.c` implements the transaction against synchronous simulated NOR callbacks, independently of LittleFS and of the renderer: explicit write authorization and geometry, envelope preflight, mandatory full-semantic-validation callback, zero-write exact cache reuse, verified metadata-sector invalidation, touched-sector erase, page-bounded copy/readback, full destination comparison/preflight, verified uncommitted metadata and final commit marker. The source is required to be immutable and independent of the cache. Abort on first failure; no automatic retries or writes are linked into firmware. Host sanitizer test: 41 erase/program points × 3 interruption positions, 401 flash and 203 source read failures, maximum-size 782,336-byte transfer (192 sector erases, 3,058 program calls), failed semantic gate, zero-write reuse, silent incomplete operations and recovery from each simulated cut. CI also copies the actual exported TLFM through the model. The harness's semantic callback is a test double, not the engine validator; bounded full semantic source validation, a verified flash-write adapter, hardware ownership/quiescence and real power-cut tests are still required before authorizing staging on ESP8266. A failed transaction cannot promise the old cache survives after metadata invalidation (single slot).

### Issue #16 second review follow-up (30 December 2026 WITA)

- Full-duration integrated-player emulator run on each panel (short fallback/rejection runs retained); require UART playback near the movie end, positive throughput, zero reported audio gaps, and unchanged flash. CI pending; no full-run performance parity claim.
- Mapped reader and bounded preflight enforce known section required flags; mapped META title enforces exact ASCII length and zero final-word padding. New host regression tests. Exporter checks the review's demonstrated text, camera, item, scene, beat, walk and cue mismatches; these targeted checks do not substitute for a shared complete validator.
- R5 remains host-only. The next critical gate is a shared offset-based validator using exact bounded read_at, not a second independently maintained rule set. Separate validation from binding native pointers, retain mapped fast playback accessors, reuse ESPTB's existing read callback. For actual post-program verification use uncached SPI readback and explicitly restore/invalidate the mapped cache before binding. Require fault injection and host mapped/streamed acceptance parity before enabling writes. Registry, accepted-mutation fuzz, device notification of waiting movie, hardware measurements and full playback parity remain open.

### Shared movie checker, PC first (30 December 2026 WITA)

- `engine/movie-validate.h` is now the one checker for both ways of reading a movie. Every rule reads by file offset through `rd()`, either from the words in memory (`movie_open()`, which then binds its pointers as before) or through a bounded `TlfsSource` reader of at most 256 bytes at a time (`movie_check_source()`, new, binds nothing). ESPTB songs go through the tracker's own read callback with a bounded subview. A read outside the file or a failed read is sticky and refuses the movie as `MOVIE_BAD_READ`; it never counts as zeros. `movie_fail_line` names the rule that refused a movie.
- `host --check FILE [--fail-read N]` prints both verdicts. `workshop/test/movie-check.mjs` (in `movie-parity.sh`) checks the stock movie and the nested fixture both ways, a seeded corpus of 800 CRC-correct mutations (same verdict and same rule both ways; 40 accepted ones are played under ASan/UBSan), and failed reads spread over the whole check. `movie-bounds.mjs` also requires the same verdict when read in pieces. Locally, 3,000 further mutations gave the same verdict from the old reader, the new mapped path and the new streamed path; the full show still matches C frame for frame and sample for sample.
- Reading the stock show in pieces takes about 11,000 reads of 256 bytes (two CRC passes plus the checks). PC only: not yet wired into `loader/tlfs-device.c` or `loader/stage-model.c`, and chip size and boot-time cost are measured in CI only. Next: use it as the R5 semantic gate on the host model, then the exporter (for example through the existing WASM build).
