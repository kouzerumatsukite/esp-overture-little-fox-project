# TLFS Movie playback format (draft v1)

**Namespace migration (29 December 2026 WITA):** TLFS stands for The Little Fox Show. TLFM replaces the old draft ESMV magic, TLFR replaces ESMR, and TLFL replaces ESLB. The payload schema is unchanged, but old draft binaries must be repacked from authoring inputs (no automatic binary migration). New Studio exports use `.tlfs.json`; old `.fox.json` files and unpacked `espmovie-unpacked` manifests remain readable. New manifests use `tlfs-unpacked`. Shared objects use `.tlfsobj` and are still raw bytes, without a TLFO header. The separate music formats remain unchanged.

Companion to the [roadmap](../ROADMAP.md) and [content loader](content-loader.md). Proposed wire contract for R1–R3, dated 29 December 2026 WITA. **Draft, not frozen.** Since R1 (29 December 2026) the exporter `studio/export-movie.mjs` writes it and `engine/movie.c` reads it; see [as built](#as-built-r1) below. Version 1 is assigned only when exporter, reader and independent fixtures agree; incompatible prototypes must not ship under the same version.

## Intent

`.fox.json` stays editable in TLFS Studio (including source artwork); `.esptm` remains the editable Macro Tracker song; `.esptb` is already the tracker playback format. `.tlfsmovie` will contain the complete hardware-ready movie, including assets and packed songs. One package prevents a new scene from being paired accidentally with an old art pack. It is neither an ELF nor a script or firmware update.

The initial target is a 128×48 **logical movie canvas** plus the 16-row scroller on a 128×64 SSD1306. The two TFT firmware profiles use that same logical luma movie and convert it to their own RGB565 output. Preserve the full-colour preview workflow but do not require high-resolution PNGs or a colour framebuffer on this ESP8266 player. Native full-colour sections are a future capability.

## Proposed container

Every numeric field is explicit, little-endian, 32-bit unless identified otherwise; signed fields are two's-complement. Four-byte aligned offsets are measured from file byte 0, not from the mapped CPU address. Use no serialized C pointers, implicit compiler padding, arbitrary target addresses or native struct dumps. Byte streams are packed into aligned words (last word zero-padded). On the chip extract bytes/halfwords from aligned loads, as existing sprite/song code does.

### 64-byte header (16 words)

| Word | Field | Meaning |
| ---: | --- | --- |
| 0 | magic | ASCII bytes `TLFM` (0x4d464c54 as little-endian word) |
| 1 | version | major in low 16 bits, minor in high 16 bits; draft 1.0 |
| 2 | header_bytes | 64 for v1.0 |
| 3 | file_bytes | entire package length including header and padding (multiple of 4) |
| 4 | dir_offset | offset to section directory |
| 5 | dir_count | number of entries |
| 6 | dir_stride | 24 bytes for v1.0 |
| 7 | required_features | required runtime capability bits. Bit 0: artwork in colour, see [movies in colour](#movies-in-colour-and-pictures-that-are-left-out). Bit 1: a section DOTS, see [far pictures](#far-pictures). Bit 2: pictures in packed squares, see [squares](#squares). All others zero; an unknown bit refuses the movie |
| 8 | optional_features | advisory capability bits; zero in draft v1.0 until the registry is defined |
| 9 | width | logical picture width, 128 in first player |
| 10 | height | logical picture height, 48 in first player |
| 11 | duration_ms | show duration, excluding startup/replay silence |
| 12 | beat_units | 256 subdivisions per beat for the legacy story clock |
| 13 | crc32 | CRC-32/ISO-HDLC of all file bytes with this word treated as zero |
| 14 | reserved | zero |
| 15 | reserved | zero |

CRC-32/ISO-HDLC: reflected polynomial 0xEDB88320, initial/final XOR 0xFFFFFFFF, input bytes in stored order, check value 0xCBF43926 for ASCII `123456789`. CRC detects accidental corruption; it is not authentication. Validation still examines actual structure. No offset may resolve to the header, directory or wrong section. The package may contain padding; require zero padding emitted by the canonical packer. Unknown major versions, incompatible minor/stride/header combinations, unsupported required feature bits, and bad lengths must be refused, not guessed.

### Directory entries (6 words each)

| Word | Field |
| ---: | --- |
| 0 | tag (four ASCII bytes, e.g. `ARTS`) |
| 1 | flags (bit 0 = required; remaining bits reserved zero for v1.0) |
| 2 | offset (aligned section start) |
| 3 | bytes (aligned section length) |
| 4 | count (top-level record count; 0 for raw streams) |
| 5 | crc32 (same algorithm, entire section as stored) |

Directory entries are unique by tag and sorted by increasing section offset; both directory and sections must be disjoint and within file bounds. Unknown optional tags can be skipped after bounds and integrity validation only if no known required record references them. Unknown required tags are errors. Counts have explicit per-section limits in the player capability profile; cap the directory count (proposed 32) before iterating. Use checked subtraction/multiplication or widened arithmetic: `off <= file_bytes && len <= file_bytes - off`, checked `count * stride`, no wrapped additions. Section offsets and lengths include the section's own header and padding.

Typed sections will begin with a fixed 4-word prefix: schema version, record stride in bytes, record count (matches directory), and file-relative record-table offset. Blob sections have count zero and their content is described by typed records. Variable subarrays are referenced with explicit offset and count/length. Each record layout and range rules below must be enumerated in a machine-readable schema + golden fixture before R2 closes.

### Section inventory

| Tag | Content / scope | Proposed requirement |
| --- | --- | --- |
| META | Display title, replay/default metadata, resource profile and declared voice limits | Required |
| ARTS | Sprite strip descriptors; explicit dimensions and frames; bounded box/row references | Required |
| PIXL | Shared luma/coverage bytes and packed-row directories | Required |
| PART | Separate body parts, joint/pivot information and frame arrays | When used |
| RIGS | Rig references, frame timing, feet, loop and collision/ground metadata | When used |
| MAPS | World dimensions, tiles, object placements, paths and ground columns | When used |
| SCEN | Scene/items, keys, camera, parallax, screen attachment, flash, opacity, triggers and args | Required |
| TIME | Timeline of scene occurrences, transitions, beat values and durations | Required |
| TEXT | Story, shouts, effects, packed text data, glyph/font references | When used |
| ROLE | Stable semantic asset roles for procedural layers/character poses, layer and hook IDs | When used |
| SONG | Validated embedded ESPTB containers and index, including SFX bank if present | Required for music playback |
| CUES | Audio-block song/SFX events, release and timing references | When used |

An absent optional section is permitted only when no required content uses it. A reference to missing content is an error. Define how a deliberately silent movie works before advertising it (e.g. an explicit silence capability and clock); v1 may require one valid song to retain audio-led synchronization.

### IDs and references

- Within a package, indexes into validated record arrays are zero-based; `0xFFFFFFFF` is the sole absent index sentinel. File-relative offset zero is the absent offset sentinel. Optional absence is allowed only where the schema says it is legal. No accidental `0` = absent asset when it is really the first asset.
- Asset identity comes from normalized names in the exporter and a deterministic mapping to IDs. Renaming or reordering different packages does not affect the firmware. Numeric package IDs are **not** a stable cross-package database key. Layers/hook/semantic role IDs are a separate published firmware registry and never depend on list ordering in `studio/layers.js`.
- Typed tables reference permitted sections only. Entries specify dimensions, count and span before any dereference. Use typed record indices for art, parts, scenes, song slots and role bindings; use validated relative offsets for packed data and variable arrays.
- The runtime may resolve an offset to a native pointer **after validation**. Keep large arrays in mapped flash; bind a small current-scene or art view once per draw, not once per source texel. No pointer fixups that require a full RAM copy, and no on-disk host pointer sizes. If a native acceleration cache is added later, it must be derivable from the validated portable package and independently versioned.

### Preserving existing data encodings

- Existing `Art`: w/h/frames, shared frame rectangles; rectangular or packed-row representation (top bit of a frame offset selects rows). Validate each crop, 16-bit row offset, 8-bit start/length, `row_count` and referenced span against the explicit data length. Reuse `overture/pack_rows.py`; preserve high-nibble alpha and low-nibble luma. Part pixels, joints, margins and mirrored transforms must be equivalent.
- Existing `FoxScene`, `FoxItem`, `FoxKey`, `FoxTrigger`, `FoxCue`, `FoxArt`, `Played` and `Fire`: write fixed-width field records; reference child arrays by count and offset. Preserve key positions in 1/256 pixel, scale 256 = 1×, key rotation 1/16 degree, opacity 0–255, camera and projection units, ease values and render order. Reject zero-key items, out-of-range trigger/rig/item links, cycles in parent/follow links if the runtime cannot handle them, and unbounded lengths/times. The existing demo caps active triggers at eight; enforce that until a measured revision raises it. Do not copy C bitfields/enums/pointers blindly.
- Existing `Say`, `Shout`, `Step`, `Heaven`, `Show`, `Effect` and story text: preserve beat ×256 times, actor/face/pose selection, text styles and the order of events. Text needs bounded length and glyph range, a valid terminator when using existing text readers, and word-aligned storage; title encoding and line breaks must agree with the current font.
- Beat table: keep the existing rounded beat timings and make its count and step data; enforce strictly increasing beat times to avoid zero denominators. Keep scene-local key/trigger timing in ms, story in beat units, and cue time in current audio-block units. Define audio-block duration using the actual player clock/rate (currently 10 ms nominal). No independent wall-clock animation drift. Preserve transitions when a scene is sought or the song changes.
- Existing `world_cells`, `world_path`, `world_things`, path/pose and ground-column arrays: carry explicit dimensions, counts, bounds and role references; replace WORLD_W/WORLD_H/THINGS macros in standalone code. Preserve parallax, camera following and ground behavior. Give every named expression a role where hardcoded code uses it.
- Preserve C algorithms for layers, filters, effects, sprite clipping and grey conversion. IDs refer to existing supported algorithms, never call addresses or arbitrary code. Keep `DEMO_NAME`, `DEMO_MS`, `SOUNDS_ROOM` and other movie-specific configuration out of the reusable binary. Fixed hardware capacities and driver parameters remain in firmware.

### ESPTB compatibility

Embed the actual little-endian ESPTB song bytes (versions 2/3 as supported by this runtime), including each song's own header and checksum. Keep an index of offset/length per song or bank. Reuse the Macro Tracker packer/validator from the pinned revision described in the [roadmap](../ROADMAP.md); verify Overture's vendored song core supports the selected version and bank semantics. Do not silently assume every future tracker version or voice count is compatible.

Map validated header fields/word offsets to the existing `Song` view; carry cue-to-song/macro IDs, order/phrase/curve/mixer limits and release info. Validate each embedded container's *own* lengths and structures, not merely the outer CRC. Bound voices to the audio engine's declared capacity (16 music voices currently; SFX capacity fixed and measured in the new build). Do not allow runtime allocations controlled by file counts. If the bank requires a restricted ESPTB representation, specify and test it at R3; don't invent a second song codec.

## Exporter and reader interfaces (planned)

Keep the authoring format and C backend unchanged until parity is established. A possible command-line workflow:

```sh
# Proposed command names, not available today:
node studio/export-movie.mjs overture/studio/overture.fox.json --out build/overture.tlfsmovie
node studio/inspect-movie.mjs build/overture.tlfsmovie
```

If Python is needed for artwork reduction, allow a host-only Python/Node exporter first, then use the same rules in browser TLFS Studio. No Xtensa build, C compiler, or JSON parser on the device is required to export/load a compatible movie. Reject missing assets, unsupported layer/effect, excessive RAM or slot usage at export; report the offending scene, record and bytes. Print section bytes, dedup savings, required features, logical target, song capabilities and total package size. Identical inputs must produce identical bytes, independent of output path, host endianness or wall clock. Store provenance outside the canonical package or make it explicit input.

An independent bounded C reader consumes a `read_at` interface for preflight (host memory, LittleFS source or already mapped cache), then exposes an immutable `MovieView` backed by mapped words. The same C validator and view must run on PC, WASM if practical, and target. Activate only a complete validated view; failed loading must leave the previous view valid or enter recovery. No filesystem file handles, untrusted pointers, or hot-path allocations during playback.

## Required fixtures before freezing v1

1. A tiny hand-built movie with two sprites, two keys, a cue, and exact header/directory/record field expectations; independently generate and parse it in JS/Python and C.
2. Canonical stock show and a second edited movie with different-size art and song; compare to legacy output at every logical frame and PCM sample. Exercise packed/rectangular rows, shared spans, transparent edges and all filtering modes.
3. An input corpus that corrupts each header/directory field, changes data and recomputes CRCs, truncates at section boundaries, introduces overlapping spans, huge counts, bogus indices, zero dimensions/duration, unsorted/out-of-range keys, unsupported IDs, invalid fonts/text, bad beat maps and nested bad ESPTB. Fuzz with ASan/UBSan and bounded execution time. Ensure no early unchecked dereference.
4. Forward-version and optional-section tests; unknown required features/tags must fail closed. Prove the same firmware plays two distinct compatible packs without recompilation.
5. Record schema revision, feature registry, units and exact error identifiers in this document when R2 finishes. An ABI-breaking change after release requires a new major version and a clear diagnostic; never reinterpret old bytes silently.

## As built (R1)

What `studio/export-movie.mjs` writes and `engine/movie.c` reads today. The header and directory are as above. Every typed section starts with the 4-word prefix (schema 1, stride, count, table offset = section start + 16), then its records, then the words its records point at. **An offset in a record points into the words of its own section**; references to records of another section are indexes. The same words are stored once per section. Strides are in bytes.

| Tag | Stride | Records | Their words |
| --- | ---: | --- | --- |
| META | 64 | 1: title offset, title length, show ms, sounds at once, bank song or 0xFFFFFFFF, hit kinds offset and count | title (ASCII, zero-terminated), kinds of the song's macros |
| ARTS | 24 | a picture: pixels offset, pixel bytes, boxes offset, w, h, frames | pixel bytes and boxes, as `art.c` (packed rows or rectangles) |
| PART | 20 | a frame of a fox part: pixels offset (0 if empty), x, y, w, h | w × h bytes |
| ROLE | 16 | indexed by the role number of `engine/movie-roles.h`: kind (1 picture, 2 parts, 3 words), index or offset, count | joints and shades |
| WRLD | 32 | 1: w, h, cells, cell bytes, things, things count, path, path words | cells, things (picture, x, y), path |
| TIME | 32 | 1: beats, beat step, beat table (16-bit, beats + 1), shows, shows count | beat table, shows (from, to, how, beats) |
| STRY | 64 | 1: letter widths, says, shouts, steps, heavens, effects (offset and count each) | the tables of `story-types.h`, texts as offsets of word-packed letters |
| SCEN | 96 | a scene of the TLFS Studio: w, h, zoom, ms, loops, follow up, follow, then offset and count of items, triggers, rigs, grounds, camera keys, cues, pictures, hooks, and its `FoxArt` | the tables of `fox_scene.h` and `fox_art.h` with `FOX_WIDE`, every field a word, pointers as offsets |
| PLAY | 32 | a scene of the story: scene, fires offset and count, again, ms, from, fit | fires (ms, trigger, `FoxArgs`) |
| SONG | 8 | a song: offset and words of an ESPTB container (versions 2 and 3); the bank of sounds is the last one | ESPTB |
| CUES | 12 | at, what, how, as `engine/sounds.h` | — |
| NAME | 8 | optional, for people: an offset **in the file** where a picture, scene or song begins, and its name; in the order of the file | names (printable ASCII, zero-terminated, at most 40 letters) |

The player keeps fixed room (`MOVIE_ITEMS` 48 things in a scene, 8 triggers, 16 rigs, 8 grounds and maps, 8 songs, 3 sounds at once) and the exporter refuses a movie that needs more. R1 checks the header, the checksums, the directory, every section prefix, the pictures, parts, roles, world, time, story tables and every song with the tracker's own ESPTB validator; the initial R1 scene checks were shallow; further checks are described below.


## Movies in colour, and pictures that are left out

**Required feature bit 0 (RGBA palettes).** ARTS and PART records are 28 bytes instead of 24 and 20:

| Tag | Stride | One more field at the end |
| --- | ---: | --- |
| ARTS | 28 | palette offset, 0 for a picture in greys (A4:luma4, as in a grey movie) |
| PART | 28 | palette offset, and the palette offset of CutieDot's colours. If that one is there, the pixels are w × h bytes for him and then w × h for her |

A palette is 256 RGBA8888 words (`0xAARRGGBB`), whatever the picture needs, and a pixel is one byte that chooses one of them. So no pixel can read outside the movie, and the checker does not need to look at them all. The colours of a scene (`FoxArt` palette) are up to 256 words of RGB565, with 1,024 bytes of the file behind their start. A player takes the movies of its own kind: a colour player refuses a movie without the bit, a grey one refuses it with the bit. `COLOR_ART=1 ST_PALETTE=3` makes this artwork, which is what `./build.sh` uses for the ST7735.

**Pictures that are left out.** A role record of four zeros means that the show never uses this picture, these parts or these words. The player then draws nothing for it. A story line that needs such a picture (a face, a letter, an effect) still refuses the movie. `host --roles FILE` writes the roles that a show has used, and `export-movie.mjs --roles FILE` packs only those, what the scenes place by name, and the things of the world if its tiles are seen. Older players refuse such a movie.

## Far pictures

The ESP8266 can look at the first MiB of its flash directly. Behind the player that leaves 782,336 bytes for a movie. What is bigger has a section `DOTS`: the last one in the file, flag *required*, no records, only the dots of scene pictures. Bit 1 of `required_features` says that it is there, so an older player refuses the movie instead of showing it wrongly.

- A picture of a scene (`FoxPic`) whose first word has the highest bit set lies in `DOTS`. The other 31 bits are the place of its first dot, counted from the first word of the section behind its prefix, in dots (one byte each, or half a byte with `halves`).
- All other sections must end within 782,336 bytes of the start of the file. The whole file may have 1,830,912 bytes. The movie is still one piece in the cache, from 0x041000 on; only its end may lie behind 0x100000.
- The player reads far dots with `movie_far()` (engine/movie.c) in lines of 128 bytes and keeps the last ones. While no scene changes into another one, the 24 KB picture of that change lends its memory (128 lines in colour, 32 in grey); otherwise there are four lines. In colour the end of that room also holds the 256 colors of the scene, ready to use.
- `movie.sh` chooses them: the PC plays the show and counts how often the words of every picture are read (`host --dots FILE`), and `export-movie.mjs --dots FILE` moves the pictures that are read least for their size, just as many as it must. A movie that fits stays byte for byte as it was. `FAR_REPORT=1` tells how many lines the chip would fetch.

Peek! with its close-ups: 1146 KB, 390 KB of them in `DOTS`. 504 of 3281 pictures fetch anything, 16 lines on average and 120 at most.

## Squares

Pictures of scenes in colour are cut into squares of 32 x 32 dots, and each square is packed for itself (`studio/squares.mjs`). Any dot can be reached by unpacking one square, so pictures can be turned and mirrored as before. [A race on emulated chips](../workshop/bench/README.md) decided for this way.

- Such a `FoxPic` has the second highest bit set in its first word, never together with the highest. The other bits are the place of a table in the words of its scene: one word for each square, from left to right and top to bottom. 0: nothing to see. Otherwise the upper 12 bits are its bytes (1024: not packed), and the lower 20 the place of its first word in `DOTS`.
- A packed square is a row of steps until 1024 dots are there. A step begins with a byte: bits 4-6 say how many new dots follow (7: a byte more to add), bits 0-3 how many old ones, less 3 (15: a byte more to add), bit 7 that they are near. After the new dots comes how far back the old ones are, less 1: one byte if near, else two. A byte to add that is 255 is followed by another one.
- The chip keeps unpacked squares in the memory of the scene change, 22 of them, with the 256 colors of the scene. During a change the old picture takes half of it, as RGB565, and 10 squares have room.
- Pictures that are drawn all the time would be unpacked again and again. `movie.sh` plays the show with the same room, counts that (`host --unpacks FILE`), and leaves those that cost the most as they are (`studio/quick-pictures.mjs`, `--keep FILE`), 20 KB at a time, until about two squares are unpacked for a picture. `SQUEEZE=1` leaves that out, `SQUARES=0` packs nothing.

Peek!: 1146 KB without squares, 727 KB with all pictures in squares, 806 KB with that mix, which runs as fast as without squares. In grey nothing is packed.

### Twice as fine, for the ILI9341

`DOUBLE=1 TFT=ili9341 ./movie.sh PROJECT` packs the pictures with two dots for each dot of the scene (`fine` = 2; `studio/own-art.py` takes what the project borrows from the Overture out of its big sheets). The ILI9341 player shows such a scene 256 x 96 dots big, one for each dot of the panel. Nothing else of the format changes.

- There is no room for such a picture. It is drawn in strips of 256 x 24, in the canvas that a small picture needs anyway, and a strip is sent while the next one is drawn. It is the idea of the Overture's own strips, but the studio's painter goes through the scene for each of them, so antialiasing, turned pictures and changes of scene work too.
- It is interlaced: two strips with the even rows, next time two with the odd rows. What stands still looks the same, what moves has teeth at its sides for a moment. `MOVIE_FIELDS=0 TFT=ili9341 ./movie.sh --player` makes the player that draws whole pictures, in four strips.
- `movie.sh` fills the room that is left: the busiest pictures keep their squares as they are (`export-movie.mjs --plain`), so the chip only has to fetch them.
- Pictures that are not turned go through `fox_soft_row_()` in `studio/code/fox_art.h`: rows become colors first, in three lines of 264 colors. They take the room of three squares, so 19 stay unpacked, or 7 during a change, where the old scene stays small.
- A scene that runs code (hooks), or has pictures of the engine or layers other than confetti, is shown the small way, each dot doubled. So are the seconds with big words of the story over them.

Peek! takes 1763 KB of 1788, and 1489 KB with all squares packed. In the emulator it runs at 18 to 37 pictures a second interlaced, 22 on average, and at 11 to 21 in whole pictures, 14 on average; the small one has about 29. The first start, which copies the movie, takes 71 seconds, later ones 12. As the strips go out while the rest is drawn, a quick move can show a small step between two strips.

## R2 continuation: nested validation

The loader rejects bad references before publishing the movie globals or binding a scene. It checks the entire nested scene graph, rather than trusting a valid CRC. The current renderer accepts only the 128 × 48 logical grayscale canvas, including on TFT: a nonzero local palette would select a 16-bit writer and is refused. All counted arrays must lie inside their owning section payload. Picture crops and packed row entries must stay inside their image data; map cells, rig frame ranges, placement picture indices, ground targets, item keys, camera targets, text ranges and trigger indices must resolve. The minimum frame/word counts in `engine/movie.c` preserve the firmware's fixed animation role indices.

Additional current-player limits: a scene or package is at most 3,600,000 ms; key positions are bounded to ±4096 dots (8 fractional bits), key scale and scene zoom to 1–4096 (256 = 1×), easing to 0–5, and camera keys to 255 (native count width). Ordinary story text is printable ASCII; large text uses nonzero glyph IDs bounded by the letter widths table. Strings require a terminator in their own section, within 256 bytes of text. Trigger percentages and depths are restricted to the renderer's conservative working range. These are preliminary compatibility constraints, not a final ABI freeze.

`workshop/test/movie-bounds.mjs` exercises 42 malformed packages whose CRCs have been recomputed and renders a positive second package containing rig, map, ground, text, picture and trigger content. Further arithmetic stress/fuzzing, independent golden fixtures, exporter-side diagnostics for all range rules and target measurements remain open. In particular, a successful validation is not a security guarantee for untrusted third-party movies.

## Unpacked development format (manifest v1)

The unpacked directory is an independently editable **development** representation, not the optimized runtime file. It preserves exactly the normalized inputs to the binary packer. It is intentionally larger than the binary; the runtime layout, 32-bit offsets, per-section deduplication and checksums are generated only when packing. No JSON parser or file-by-file drawing is added to the ESP8266 player.

```text
movie-dev/
  manifest.json
  art.json                 # schema, packed-row setting, letter widths, firmware tables
  assets/pictures/*.json   # one named picture/strip; pixels are hex, boxes and size explicit
  assets/parts/*.json      # one part with its frames
  assets/joints/*.json     # one joint/shade table
  world.json
  beats.json
  show.json
  scenes/*.json            # one normalized scene (keys, local art, camera, triggers)
  timeline.json            # ordered scene uses
  story/*.json             # dialogue, shouts, walk, heavens, effects, show timings
  sounds.json              # cue list and sound-room metadata
  music/meta.json
  music/songs/*.json        # one tracker song
  music/bank.json          # optional SFX bank
```

The manifest contains ordered relative file lists, format `tlfs-unpacked`, version 1. Keep the order of scene/song entries because timeline and cues reference their indices. The packer resolves named images/roles into binary indices. The export refuses nonempty output folders to protect edits, imports only manifest-listed JSON, and rejects invalid/duplicate paths and unsupported versions. It does not attempt to reconstruct full-color PNGs or the original visual Studio project from reduced assets. A changed source asset can be rebuilt independently and its normalized picture file replaced; repacking recomputes offsets and checksums. The unchanged folder must reproduce the original binary byte-for-byte.

```sh
node studio/export-movie.mjs build/overture --unpacked build/movie-dev
node studio/export-movie.mjs --from-unpacked build/movie-dev --out build/edited.tlfsmovie
```

A MOVIE=1 PC build can play a trusted external package using `host --movie FILE VIDEO SOUND PLANES [FROM TO]`, no C regeneration. R2 has not finished semantic validation; do not treat arbitrary external content as safe yet. R4–R7 will add the firmware and upload flow: separate file updates in LittleFS during development, and a packed binary for optimized deployment; resolve/stage before playback so the hot path stays mapped, not filesystem-bound.


## Cross-movie shared assets (R9)

The [shared library design](shared-assets.md) intentionally leaves the TLFM format unchanged. Host tools can externalize identical offset-free binary payloads into immutable SHA-256 objects and produce TLFR recipes or a compact TLFL archive. Selecting/extracting a movie recreates the exact standalone TLFM, including its original file-relative offsets and CRCs. These separately versioned source formats are not accepted by `movie_open()`; a bounded LittleFS resolver and cache activation path remain future device work.

### Issue #16 validation hardening (29 December 2026 WITA)

Current ESP8266 exporter profile rejects the reviewed count, text, duration and size mismatches, including the SFX bank's song slot, empty walk, 256-byte text limit and 65,535 keys (255 camera keys). The candidate 782,336-byte cache limit is checked before allocating the output package. Diagnostics identify the normalized record or scene. Both header feature masks must be zero in draft v1.0 pending an explicit registry; mapped reader also rejects the reviewed SCEN, PLAY, ROLE, META, TIME and STRY reserved words. Host regression cases recompute CRCs and test the canonical exported show. This does not yet implement every nested semantic check at export or through read_at, general padding checks, fuzzing, a stable registry, or physical hardware testing. Merged PR #18 passed CI.

30 December 2026 WITA, issue #16 follow-up: known section flags must match the required/optional table (unknown optional tags remain skippable). META title bytes must be printable ASCII up to the exact declared length, followed by NUL and zero bytes to the word boundary. Targeted exporter checks now mirror the reported nested text, key, scene, beat, walk and cue constraints; full shared semantic validation is still required. CI pending.
