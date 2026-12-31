# LittleFS content loader and mapped pack cache (design)

[Roadmap](../ROADMAP.md) · [TLFS Movie format](espmovie-format.md) · 29 December 2026 WITA

**Proposed, not implemented.** No addresses or commands on this page authorize erasing an existing device. A safe initial standalone firmware will have a recovery screen even without a movie. Keep the existing monolithic binary for users until the new flow is tested.

## Why not draw directly from LittleFS?

The ESP8266 running at 160 MHz has an 80 KiB DRAM region and ultimately only the first physical 1 MiB of flash mapped at 0x40200000 in the present no-SDK startup (`player/player.ld`, `player/boot.c`, `player/board.h`). Packed sprite rows, joints, scene words and the tracker player use aligned 32-bit loads from that window. LittleFS can distribute a file across noncontiguous CTZ blocks; a file handle is not an XIP pointer. The bare-metal flash ROM read/program routines also disable the cache and mask interrupts for the operation.

A historical local ELF had roughly 738 KiB of linked mapped text/data (including content), 75.5 KiB of BSS (77,328 bytes), and only a small remaining DRAM stack budget. These are **older build observations**, not measurements of the future standalone player. The nearest-mode SSD1306 peaks at 99.67% of the 29.952 ms frame budget in the earlier complete profile. An extra per-pixel filesystem lookup, whole-pack RAM preload, or flash operation during playback is therefore a poor default.

Use two distinct storage roles:

- **LittleFS:** authoritative movie content. Support a per-file unpacked development directory for targeted updates, and one portable packed binary for optimized deployment. Mount read-only for playback/activation.
- **Active pack:** one explicitly owned, contiguous, memory-mapped flash slot inside the first MiB. A verified exact copy of the portable package, with its own commit metadata. Artwork, scene records and songs can be read as mapped words without the filesystem in the rendering/audio hot path.

No live reads from filesystem, no entire movie in DRAM, no arbitrary executable payload. A large pack that doesn't fit is rejected with its required and available sizes. Streaming larger assets or moving the mapping window is a different experiment, not silently enabled.

## Candidate partition geometry

First target: verified **4 MiB ESP8266**, one active cache slot, dedicated standalone layout. Addresses are proposed half-open physical flash ranges, not CPU addresses. Sizes include the entire boot executable region. The existing linked movie occupies part of this candidate cache region, so **do not use this layout with the legacy binary**.

| Region | Start (inclusive) | End (exclusive) | Size |
| --- | ---: | ---: | ---: |
| Firmware/boot | 0x000000 | 0x040000 | 256 KiB |
| Active cache | 0x040000 | 0x100000 | 768 KiB |
| Reserved, no loader access | 0x100000 | 0x200000 | 1 MiB |
| LittleFS movies | 0x200000 | 0x3F8000 | 2,016 KiB |
| Tail reserve, never touched by loader | 0x3F8000 | 0x400000 | 32 KiB |

Illustrative only. `player.ld` maps executable flash from physical 0x10000 onward, so the proposed firmware reservation leaves 192 KiB of mapped code/RO tables plus the first 64 KiB for the image prelude. A 4 KiB cache metadata sector would leave at most 764 KiB (782,336 bytes) for the package in this example. R0/R3 must measure stripped standalone code (including loader/recovery, filters, audio, all supported layers) and the complete validated pack before fixing any boundary. Generate one authoritative geometry description for linker asserts, firmware guard constants, packaging, host uploader and test images. Fail a build if the image exceeds its reservation; fail activation if aligned package span exceeds its slot. Neither region may overlap any other partition. Explicitly reserve the entire slot, not merely “unused bytes after today's ELF.” No OTA assumption.

The LittleFS location matches the Minespclone adapter's documented 4 MiB default geometry; confirm actual board layout and block sizes against the image before use. Initially require the explicitly configured layout, a known JEDEC capacity, compatible filesystem geometry and a valid mount. Do not find an arbitrary blank region or infer permissions from file contents. No autoformat, no autoerase of LittleFS, no touching unknown or pre-existing partitions. For other flash sizes/layouts, reject or provide a separately verified configuration. A valid filesystem is not by itself proof that the raw cache can be written.

## Content deployment model

Recommended path: `/movies/overture.tlfsmovie`, selected by explicit loader configuration (or future verified selection UI). Multiple movies can coexist on LittleFS if there is capacity. Starting with one selected movie avoids a directory iterator or file-order policy on the critical path.

- Author and preserve the editable `.fox.json` and `.esptm`.
- Export a single canonical playback package (includes art, timeline and music). Run the compatibility/size checker for the selected player profile.
- Provision the standalone player and cache layout **once**, after backing up existing data and checking actual board geometry. Initially use an offline uploader that targets the verified partition; document and test preservation of other files. A whole filesystem image replacement destroys existing files in that partition; never prescribe it as a routine movie-only update.
- Replace the selected movie in LittleFS; use write-to-temporary + verify + rename where the uploader supports safe file replacement. Reboot or select **Apply/reload while stopped**. If unchanged, reuse the active cache without flash writes.
- The firmware verifies the new pack, activates it safely, binds the new content, resets timeline/audio state, then starts playback. The same firmware executable is kept across those edits.

For development, `studio/export-movie.mjs --unpacked DIR` produces separate normalized files and a manifest; `--from-unpacked DIR` repacks them on the host. The desired device development workflow uploads only the changed file(s), verifies a coherent manifest and stages a fresh optimized active pack before playback. How to stage that folder without a large JSON parser or repacker on the ESP8266 remains R4–R7 design work (a host-assisted staging protocol or compact per-file binary representation are candidates). Do not advertise direct folder loading until that works. The production binary path always stays optimized and contiguous.

R9 also introduces a content-addressed shared binary source: an TLFR recipe plus immutable SHA-256 objects in a directory, or a compact multi-movie TLFL archive. The host prototype can reconstruct the exact selected TLFM. See [shared assets and the separate wire formats](shared-assets.md). The future device resolver must treat recipes/objects as a bounded, read-only source byte stream, validate the entire selected TLFM before invalidating a committed cache, and stage the same contiguous image. Archive index/recipe hashes and object lengths must be checked without allocating the entire library or resolved movie. No direct shared-object rendering or filesystem access during playback; the full resolved movie must still fit the active slot. Neither device library loading nor automatic garbage collection is implemented.

A USB file manager inside the player is later R7 work; an initial external uploader is enough to achieve no-recompile iteration. The ESP8266 player itself mounts the source read-only. A stopped reload must drain/stop audio DMA and display activity, reset queues and quiesce all interrupts that need flash before stage/erase; until target testing proves this safe, support cold-boot activation only.

## Activation transaction

### State and metadata

One metadata sector, a sector-aligned data start immediately after it. The cache header is a separate format from TLFS Movie: cache magic/version, package length, package checksum, loader layout ID, header checksum and a fixed-position commit word. Define exact record/marker/checksum layout in R4 before implementing R5. Metadata only describes the fixed reserved slot; it must never be interpreted as arbitrary flash addresses. Erased or partially programmed marker is invalid; only the exact final marker plus all validation gates accepts the cache. No dependence on an atomic 4 KiB sector write.

```mermaid
flowchart TD
    A[Cold boot or safe stop] --> B[Check configured geometry and existing cache]
    B --> C[Mount LittleFS read-only]
    C --> D[Read and validate selected package]
    D -->|missing or invalid| E[Valid cache or recovery]
    D -->|valid| F{Byte-identical committed cache?}
    F -->|yes| G[Bind cached movie]
    F -->|no| H{Authorized cache and fits?}
    H -->|no| E
    H -->|yes| I[Invalidate cache metadata first]
    I --> J[Erase only owned touched sectors]
    J --> K[Stream copy and verify]
    K --> L[Write commit word last]
    L --> G
    G --> M[Unmount / release loader buffers]
    M --> N[Reset and start audio and display]
```

1. Before any mutation, verify actual capacity, partition bounds, sector-aligned cache boundaries, linker image end, and firmware/layout compatibility. Check every erase/read/program operation separately (overflow-safe). Mount read-only and validate the whole selected source, including nested songs and resource budgets. Keep source handle/read snapshot stable through copy; no concurrent uploader during activation.
2. Check existing cache metadata, length, checksum and structure before use. If source and committed cache are the same length and verified byte-identical (compare in bounded chunks, not CRC alone), reuse it without writes. This may still perform a full read on cold boot; measure startup cost.
3. If source is missing, corrupt, unsupported or too large, or writes are not enabled, leave a valid old cache alone and report why. If there is no valid cache, show a small built-in recovery screen/serial diagnostic. Never attempt to play partial content. Missing source can use a validated cached movie; display that fact clearly.
4. If a different source is valid and the slot is explicitly provisioned/authorized for managed updates, invalidate old metadata **before changing any package sector**: erase its metadata sector and verify the commit word is erased. Then erase only the touched package sectors within the cache, not the entire chip or source filesystem. Preserve padding with 0xFF where outside the declared file; use aligned, bounded writes.
5. Stream source in small aligned chunks from LittleFS to the designated cache. Use the tracker approach of bounded caches and Minespclone sector-erase reference; verify each write/readback. Abort safely on any I/O failure. Do not follow the source's directory offsets until validated; do not let package metadata choose target addresses. Log activity and allow watchdog service only via known safe IRAM/ROM code when cache unavailable.
6. Re-read the whole destination, verify byte equality against source and validate final package structure/CRC in place. Write cache metadata with the validity marker left erased, verify it, then program the exact commit word as the final operation. If this fails, do not use the cache. Revalidate the committed cache on next boot; reject partial headers, marker or content. The filesystem source was never changed by staging.
7. Bind an immutable mapped `MovieView` at the fixed data start (mapped address 0x40200000 + physical offset), then unmount FS and release/reuse loader workspace. Reset state for the movie: clock, beats, row history, scene transitions, trigger state, audio players/queues, effects and cue cursor. Start deadlines only after activation completes.

**Single-slot tradeoff:** once old metadata has been erased, the previous cache cannot be promised as fallback. If power is cut then, startup retries from the intact authoritative LittleFS movie (if valid/available and writes authorized) or enters recovery. Before erasing, an invalid incoming file must never invalidate the old cache. A/B rollback retaining both prior and new cache is a separate capacity/layout investigation; don't pretend two full-sized copies fit in the first MiB. Repeated failures must not trigger an unbounded wear loop; one attempt per cold boot, no retry until explicit reboot/reload, with diagnostic and an opt-out recovery path.

## Porting strategy

| Existing implementation | Reuse / change |
| --- | --- |
| Macro Tracker `esp8266/src/files.c` | Port bounded read-only LittleFS mount + static buffers, source reader/cache and cache comparison/validation workflow. Replace song-specific staging with movie package staging. Tracker auto scratch writes are disabled by default, and its optional scratch is blank-only/no erase. Preserve those safe defaults until new managed layout explicitly opts in. |
| Macro Tracker `esp8266/src/esptb.c` | Validate embedded ESPTB within bounded subviews; pin supported song versions/macros/voices. |
| Minespclone `platforms/nosdk8266/shim/FS.h` and low-level bare-metal flash primitives | Reference sector erase/program/read; no C++ filesystem shim necessary in Overture. Don't inherit formatting-on-mount or generic write access. |
| Overture `player/boot.c` and `player/player.ld` | Existing IRAM cache-disable/enable and JEDEC helpers. Add verified, restricted erase wrapper, typed partition guard, dedicated linker boundaries, and exact map/size checks. Test cache restoration and interrupt state, IRAM/ROM-only call graph and write verification. |
| Overture `engine/main.c`, `overture/scenes.c`, `studio/code/` | Activation before sound/greys, mapped movie views, immutable playback with no FS calls, reusable reset entry point, same time semantics on host and chip. |

Upstream links pinned in the [roadmap](../ROADMAP.md). Keep upstream copyright/license notices alongside vendored LittleFS and copied implementation.

## RAM, timing and wear budgets

- Static DRAM is already tight. Calculate loader state + FS state + read/program/lookup caches + validation workspace + largest stack at compile/profile time. Reuse tracker-style small buffers (start with 64/256-byte aligned chunk/caches where LittleFS geometry permits); choose actual sizes after target review. Reclaim boot-only work memory using explicitly lifetime-disjoint workspace with proper alignment, not unsafe aliasing of live audio/display state. IRAM spare storage is word-access-only on ESP8266; do not place byte-accessed LittleFS state there blindly.
- Preserve the linker constraint of at least 4 KiB stack space; measure worst stack usage in boot, validation and rendering. Include the fixed SFX voice pool, validator and IRAM flash routines in all budgets. Use stack canaries in test builds; fail if overflow/margin is inadequate.
- Count boot/staging/validation/readback milliseconds, bytes read/written, sectors erased, retries and reused-cache boots. These are **not** frame time. Measure them on real boards before claiming a fast reload. No erase/program or ROM cache-off flash operations while playback is running.
- For first safe activation rewrite touched sectors only on changed verified content. Later use chunk/section reuse or sector-diff if it can preserve commit and power-cut guarantees (R7+); do not automatically erase on every reboot or every Studio edit. Size/CRC equality is not alone proof of identical bytes for the skip path.
- Record firmware and active-pack size, free mapped bytes, worst stack, DRAM/IRAM, full CPU trace, p95/peak and missed-budget frame counts on each display. The current grayscale renderer and sound sync remain the v1 regression baseline. Original-colour TFT is a new resource profile, not implied by this change.

## Tests and release blockers

| Test | Acceptance |
| --- | --- |
| Partition guards | Simulated 1/2/4 MiB and unknown capacities, aligned/unaligned starts/ends, wraparound, image/slot overlap, bad block geometry, bad linker symbols; fail closed; sentinels outside owned cache/source never change. |
| Read-only stage | Mount/probe valid, empty, wrong-geometry and corrupt LittleFS images without formatting or any source writes. Invalid/legacy firmware configuration must never enable cache erase. |
| New/changed pack | Valid source loads into owned blank cache; changed source upgrades on explicit managed layout; unchanged source performs **zero erase/program**. Two projects with different assets, timeline and songs produce same player binary. |
| Bad input | Corrupt source, recomputed CRC with invalid records, truncated package, unsupported version or oversized package must fail before erasing old valid cache. Damaged cache never plays. |
| Power cut / write failure | Simulate before/after metadata erase, each data-sector erase, copy/write/readback, header write, and final commit. Include cache-off error/restoration and partial programming. After restart only validated new pack, intact pre-update cache where still valid, retry from original source, or recovery; no partially valid playback. Source/firmware/tail unchanged. |
| Host parity | Same logical video/audio for legacy and packaged builds of the stock show; newer content preserves camera, flash, trigger, dialogue, forms and transitions. Test seek and replay. |
| Emulator | espemu run with actual flash images, serial loader diagnostics, no filesystem/flash write service during playback, complete `workshop/test/frame-profile.py` for SSD1306, ST7735, ILI9341; retain every telemetry record. Track audio gaps, plane lateness and profile regressions. |
| Real hardware | Dedicated backed-up test board first; verify JEDEC/partition/cache behavior, content-only upload, power-cycle during stage, sound/grey timing, TFT transfer, and recovery on actual SSD1306 and both TFT variants. Record each board's result separately. |

First public release of the standalone workflow requires R0–R7 gates, documented recovery and explicit geometry, source preservation, firmware hash equality across movie changes, and verified target flash write behavior. A host or emulator pass is necessary but not physical-board confirmation. Do not overwrite the classic ready-to-flash demo as part of a docs-only change.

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

### R5 transaction model (30 December 2026 WITA)

`loader/stage-model.h` / `loader/stage-model.c` are **host-only** implementations of the above order. They require explicit caller authorization, verified physical firmware end, exact 4 MiB geometry, disjoint immutable source and an independent full semantic-validation callback. The source can be any bounded `TlfsSource`: packed file, section folder or a future shared-library resolver. The target supplies synchronous exact read, sector erase and aligned program callbacks; no real hardware callbacks or LittleFS writes are included. 512 bytes of caller-owned aligned scratch hold source and readback. Erases are verified throughout each touched sector, program chunks are at most 256 bytes and never cross a 256-byte page, and the final four-byte marker is the last mutation. A failed callback may have partially or fully completed an operation; a new cold-boot cache probe determines what is actually committed.

Build/run the host harness (uses ASan/UBSan):

```sh
mkdir -p build
gcc -std=c11 -Wall -Wextra -Werror -O2 -g -fsanitize=address,undefined -fno-sanitize-recover=all -Iengine -Iloader engine/tlfs-source.c engine/tlfs-cache.c loader/stage-model.c loader/test/stage-model.c -o build/tlfs-stage-test
build/tlfs-stage-test
# Optional larger transfer test, after PC=1 MOVIE=1 ./build.sh:
build/tlfs-stage-test build/overture/overture.tlfsmovie
```

The harness uses a **test double** for semantic validation (exact known-fixture recognition) and a NOR model enforcing 1→0 program, sector alignment, page boundaries and cache-only addresses. It exercises cuts before/halfway/after every simulated erase/program, all source and flash read failures along a successful small transfer, a maximum-slot transfer and oversize refusal, retry after power recovery, gate refusal, silent incomplete mutations and unchanged-cache reuse. The optional real-movie test measures byte-copy operations; it does not establish source semantic correctness. The synthetic NOR model does not enumerate every possible analog flash failure pattern or establish actual hardware timing. Do not compile this into a writing firmware until the streaming semantic validator and the real adapter/partition ownership gates are implemented.

### R5 semantic gate and flash coherence (30 December 2026 WITA)

Issue #16 second review: the host staging callback is a test double, not full semantic validation. Do not enable the write adapter until the actual reader's nested validation is separated from mapped pointer binding and exposed via bounded offset reads (including ESPTB subviews). Verify acceptance/rejection parity and injected source I/O failures before the first erase. For physical readback after erase/program, use uncached SPI reads rather than mapped flash; ensure cache restoration/invalidation and confirm mapped bytes before playback. This is a design gate, not implemented hardware support.

### Shared checker for mapped and streamed movies (30 December 2026 WITA)

`movie_check_source(src, scratch, &reads)` runs exactly the checks of `movie_open()` through a bounded `TlfsSource` (256 bytes of caller scratch, no allocation, nothing bound). This is the semantic check that the R5 gate needs before the first erase. Both paths share `engine/movie-validate.h`; `host --check` and `workshop/test/movie-check.mjs` require the same verdict and the same refusing rule from both, and refuse any failed read. Host only so far; the device adapter, R5 wiring and timing on the chip are still open.
