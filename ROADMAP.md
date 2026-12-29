# Overture — reusable movie player roadmap

**Planning baseline:** 29 December 2026 (WITA, UTC+08:00) · main [`7344f07`](https://github.com/kouzerumatsukite/esp-overture-little-fox-project/commit/7344f07262e00087f22d61c1178f318b72dba16a)

**Status:** proposal, not a shipped file loader. Keep the existing build and playable demo working until the following milestones pass.

## Destination

Fox Studio exports an editable project as today, or a compact `.espmovie` playback package. The device has a reusable, bare-metal player firmware. A new movie can replace the scene, art, animation, dialogue, maps, cameras, music and sound effects **without compiling or reflashing the executable**. The same movie is usable by all three supported displays. New rendering algorithms still require firmware changes.

```mermaid
flowchart TD
    A[Fox Studio / .fox.json] --> B[Host packer]
    M[Macro Tracker / .esptm] --> B
    B --> C[.espmovie]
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

## Current situation

| Component | Today | Destination |
| --- | --- | --- |
| Artwork, joints, tiles and world | `overture/gen.py` writes `art.c/h` | Typed packed records and payload in the movie |
| Scene, story and timeline | `studio/build.mjs` writes `studio.c`, `story.c`, `layers.h`, `cues.c/h` | Scene records, keys, cameras, triggers, story and cue tables; one compiled runtime |
| Music and sound bank | `music/song-of-show.mjs`, `song-to-c.mjs` generate C and build-dependent constants | Validated ESPTB data and song/cue metadata |
| Display and effects | C in `engine/`, `player/`, `overture/scenes.c` | Keep algorithms in firmware; expose their supported parameters through movie data |
| Preview | Fox Studio C/WASM live engine and full-colour art | Same movie semantics and package reader for chip preview; full-colour editing remains separate |
| Deployment | Build and flash one all-in-one image | Flash player once; update the movie separately |

Not everything is data yet: several Overture-specific C layers, walking paths, art roles, hook argument conventions, beat timing and fonts are currently linked into the show. Runtime-loaded movies must preserve their semantics first, then gradually make them reusable. Do not substitute missing expressions or alter the movie merely to make packing easier.

## Milestones

| ID | Work | Exit gate | State |
| --- | --- | --- | --- |
| R0 | Freeze reproducible baseline and inventory | Current main, project/song hashes, image/ELF size, RAM/IRAM/stack, video/audio hashes and complete CPU traces on each panel recorded with tool revisions | [x] simulated (29 Dec 2026); filter variants and board runs open |
| R1 | Separate the runtime from generated data | Export deterministic binary data from one normalized project; compile the legacy and embedded-pack paths with the same sources; prove host parity | [ ] |
| R2 | Define and validate the portable movie ABI | Versioned, bounded offset-based tables, stable IDs, required features, independent JS/Python exporter and C reader; corrupt inputs cannot escape a section or crash playback | [ ] |
| R3 | Make show content truly replaceable | Move art/rigs/maps/word-packed text, world sizes/path, timeline, beats, scenes, camera/trigger flags, songs, bank and cues into the pack; no build-generated movie constants left in standalone build | [ ] |
| R4 | Bring up read-only LittleFS and the active-pack loader | Reuse tracker mount/reader and Minespclone flash primitives; explicit partition layout, validated placement, working cold boot from a preprovisioned pack; no erase/write by default | [ ] |
| R5 | Implement safe content activation | Dedicated, opted-in managed cache; validate source before erase, verify copied bytes, commit last, recover after interrupted updates; no touch outside approved regions | [ ] |
| R6 | Prove standalone device playback | Boot one unchanged firmware per display profile with two distinct movie packages, including new artwork and music; host/emulator parity and physical board tests; no filesystem work in frame/audio loops | [ ] |
| R7 | Fox Studio export and board workflow | Export playback package without Xtensa toolchain, show compatibility/size issues, documented LittleFS uploader, preview and select/reload while stopped; USB integration only after safe upload tests | [ ] |
| R8 | Generalize the demo engine | Reusable effect/layer registry, configurable story behavior and optional full-colour pack path; add new demo examples and capabilities without changing old packages | [ ] |

```mermaid
flowchart LR
    R0 --> R1 --> R2 --> R3 --> R4 --> R5 --> R6 --> R7 --> R8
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
- Use the approved latest Fox Studio project as the golden movie; compare PCM and logical frames before panel transfer, not only screenshots. Record font, expression, timing, movement, transition and camera checks.

### R1–R3 — data separation and semantics

1. Refactor `gen.py`, `studio/build.mjs` and song utilities to produce normalized, deterministic content before any C emission. Preserve the existing C backend for comparison. Do not parse generated C or depend on ELF addresses as a permanent package format.
2. Move generated playback functions (e.g. `studio_picture`) into ordinary runtime C. Add a shared `MovieView`/typed accessors for legacy-embedded and mapped-binary content. Keep the hot pixel/sample paths reading contiguous aligned flash.
3. Replace positional asset name assumptions in `scenes.c`, `draw.h` and procedural layers with validated semantic roles; convert world extents, beat counts/step, duration and title to movie fields. Preserve row-pack sharing, clipping, rig joints, actor poses, screen attachment, parallax, flash/opacity and all story/cue semantics.
4. Define one stable registry for existing C layers and hooks (IDs and arguments); reject unsupported required IDs at export/load rather than silently rendering the wrong thing. Overture's special layers can remain in firmware for v1; making general-purpose replacements is R8.
5. Replace the generated song array and cue bank pointers with validated ESPTB-backed song views. Allocate a fixed, measured runtime sound-effect voice budget instead of compiling it from the movie; reject movies needing more. Keep audio-led synchronization and reset behavior.
6. Golden tests: compiled vs packed host render and sound for the complete stock show. Export two projects with changed asset counts/lengths, world/story and song; they must use exactly the same standalone player binary.

### R4–R7 — deployment and regression gates

- No writes from automatic mount/discovery, no autoformat, no guessing partitions; explicitly provision a safe layout. See [loader design](docs/content-loader.md).
- Boot, select and stage only before audio/display deadlines start or after a defined safe stop. A valid unchanged package must not erase/program flash again.
- Keep the normal `./build.sh` all-in-one build and published ready-to-flash binary during migration; add an opt-in standalone build. The eventual documented player + movie release must be independently versioned.
- CI: golden image/audio comparison, malformed package/fuzz tests, power-cut and partition guard simulations, size/stack checks, all three target builds and complete espemu profiles. Real SSD1306, ST7735 and ILI9341 sign-off must be distinguished from simulated tests.
- R6 regression target: no new over-budget SSD1306 frames on the nearest baseline, no new audio underruns or OLED plane timing violations, no material ILI/ST regression. Investigate any repeatable increase beyond 1 percentage point in p95/total frame budget or >2% drop in throughput; these thresholds are planning targets, not measured results. Report absolute worst frames and missed-budget counts even when percentiles pass. Optional filters get their own budgets.
- R7 introduce `Export → Movie for the chip`, independent package inspect/verify, then device upload. No per-edit C build. Only write to the named movie path on supported, verified storage; external flashing must preserve unrelated content. A reboot or explicit stopped reload selects the new movie; seamless hot swapping is not a v1 promise.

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
