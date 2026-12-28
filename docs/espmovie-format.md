# ESPMovie playback format (draft v1)

Companion to the [roadmap](../ROADMAP.md) and [content loader](content-loader.md). Proposed wire contract for R1–R3, dated 29 December 2026 WITA. **Not implemented or frozen yet.** Version 1 is assigned only when exporter, reader and independent fixtures agree; incompatible prototypes must not ship under the same version.

## Intent

`.fox.json` stays editable in Fox Studio (including source artwork); `.esptm` remains the editable Macro Tracker song; `.esptb` is already the tracker playback format. `.espmovie` will contain the complete hardware-ready movie, including assets and packed songs. One package prevents a new scene from being paired accidentally with an old art pack. It is neither an ELF nor a script or firmware update.

The initial target is a 128×48 **logical movie canvas** plus the 16-row scroller on a 128×64 SSD1306. The two TFT firmware profiles use that same logical luma movie and convert it to their own RGB565 output. Preserve the full-colour preview workflow but do not require high-resolution PNGs or a colour framebuffer on this ESP8266 player. Native full-colour sections are a future capability.

## Proposed container

Every numeric field is explicit, little-endian, 32-bit unless identified otherwise; signed fields are two's-complement. Four-byte aligned offsets are measured from file byte 0, not from the mapped CPU address. Use no serialized C pointers, implicit compiler padding, arbitrary target addresses or native struct dumps. Byte streams are packed into aligned words (last word zero-padded). On the chip extract bytes/halfwords from aligned loads, as existing sprite/song code does.

### 64-byte header (16 words)

| Word | Field | Meaning |
| ---: | --- | --- |
| 0 | magic | ASCII bytes `ESMV` (0x564d5345 as little-endian word) |
| 1 | version | major in low 16 bits, minor in high 16 bits; draft 1.0 |
| 2 | header_bytes | 64 for v1.0 |
| 3 | file_bytes | entire package length including header and padding (multiple of 4) |
| 4 | dir_offset | offset to section directory |
| 5 | dir_count | number of entries |
| 6 | dir_stride | 24 bytes for v1.0 |
| 7 | required_features | required runtime capability bits; initially zero until registry is defined |
| 8 | optional_features | advisory capability bits |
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
node studio/export-movie.mjs overture/studio/overture.fox.json --out build/overture.espmovie
node studio/inspect-movie.mjs build/overture.espmovie
```

If Python is needed for artwork reduction, allow a host-only Python/Node exporter first, then use the same rules in browser Fox Studio. No Xtensa build, C compiler, or JSON parser on the device is required to export/load a compatible movie. Reject missing assets, unsupported layer/effect, excessive RAM or slot usage at export; report the offending scene, record and bytes. Print section bytes, dedup savings, required features, logical target, song capabilities and total package size. Identical inputs must produce identical bytes, independent of output path, host endianness or wall clock. Store provenance outside the canonical package or make it explicit input.

An independent bounded C reader consumes a `read_at` interface for preflight (host memory, LittleFS source or already mapped cache), then exposes an immutable `MovieView` backed by mapped words. The same C validator and view must run on PC, WASM if practical, and target. Activate only a complete validated view; failed loading must leave the previous view valid or enter recovery. No filesystem file handles, untrusted pointers, or hot-path allocations during playback.

## Required fixtures before freezing v1

1. A tiny hand-built movie with two sprites, two keys, a cue, and exact header/directory/record field expectations; independently generate and parse it in JS/Python and C.
2. Canonical stock show and a second edited movie with different-size art and song; compare to legacy output at every logical frame and PCM sample. Exercise packed/rectangular rows, shared spans, transparent edges and all filtering modes.
3. An input corpus that corrupts each header/directory field, changes data and recomputes CRCs, truncates at section boundaries, introduces overlapping spans, huge counts, bogus indices, zero dimensions/duration, unsorted/out-of-range keys, unsupported IDs, invalid fonts/text, bad beat maps and nested bad ESPTB. Fuzz with ASan/UBSan and bounded execution time. Ensure no early unchecked dereference.
4. Forward-version and optional-section tests; unknown required features/tags must fail closed. Prove the same firmware plays two distinct compatible packs without recompilation.
5. Record schema revision, feature registry, units and exact error identifiers in this document when R2 finishes. An ABI-breaking change after release requires a new major version and a clear diagnostic; never reinterpret old bytes silently.
