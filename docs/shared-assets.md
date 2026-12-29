# R9 — Shared assets across movies

[Roadmap](../ROADMAP.md) · [TLFS Movie format](espmovie-format.md) · [LittleFS loader design](content-loader.md)

29 December 2026 WITA. **Host prototype implemented; device activation is not implemented.** The shared source is deliberately separate from the existing TLFM playback ABI.

## Three levels of reuse

1. Objects in one scene can reuse one picture or rig.
2. Scenes in a movie reuse the movie's stored art, parts, and songs.
3. Different movies reuse identical immutable binary payload blocks, regardless of their local names, indices, or placement in the final file.

A movie's roles and names remain local to that movie. The identity of a stored block is the SHA-256 of its exact packed bytes (including padding), not its filename or its offset. A changed block becomes a new object; older movies continue to refer to the old object. Editing Kouzy in one movie must not silently alter other movies. A future Studio asset library may offer an explicit “update these movies to this asset revision” operation.

The regular packer traces each unique `Section.put()` block that does not contain file-offset relocations. This naturally includes sprite pixels/row tables/boxes, rig parts and joint arrays, scene-local pixels and other offset-free arrays, fonts, world data and ESPTB payloads. The same block in another movie is shared even if its final offset changes. Relocated tables, small blocks, or content that actually differs remain movie-local. Some raw data contains movie-local numeric indices (for example, world thing references); it is shared only when the exact packed bytes agree. Large assets that differ by one pixel are different objects, not byte-delta patches. Deduplication operates on packed content; this does not replace the original editable PNG/rig/song/project sources.

## Storage forms

| Form | Purpose | Editable | Directly played by the current engine |
| --- | --- | --- | --- |
| Original project + unpacked v1 directory | Authoring / per-file changes | Yes | No |
| `.tlfsmovie` (TLFM) | Self-contained, portable binary | Re-export | Yes |
| Library directory (TLFR + SHA objects) | Incremental movie/object updates; shared binary source | Replace recipes through exporter | No |
| `.tlfslib` (TLFL) | Compact single-file multi-movie deployment source | Repack entire archive | No |

```text
library/
  movies/
    overture.tlfsref
    adventure.tlfsref
  objects/
    <sha256>.tlfsobj
    <sha256>.tlfsobj
    ...
```

The directory stores raw binary objects, not JSON or compressed whole movies. Each object file has an immutable 64-character lowercase SHA-256 filename plus `.tlfsobj`. In the current exporter, only unique raw spans of at least 1,024 bytes are externalized (host option `minBytes`, a multiple of four, at least 64). Smaller spans are kept in each recipe to avoid hundreds of tiny files on LittleFS. The threshold is a storage/overhead tradeoff, not part of the format's wire contract. Identical bytes can be shared between different categories: a block has no inherent role, and the final TLFM tables determine how it is used.

The single-file archive stores the same objects and recipes with a compact binary index, without repeating unchanged assets or incurring a separate LittleFS allocation per object. Exporting a new archive is a whole-file operation; use the directory form for targeted uploads during development.

### Host example

```sh
# Start from generated normalized inputs or export the editable folders.
node studio/export-movie.mjs build/overture --unpacked build/movie-dev

# Store the first film. Edit a copy of the development directory separately,
# then add it as another title; objects already present are reused.
node studio/movie-library.mjs add build/library overture build/movie-dev --unpacked
node studio/movie-library.mjs add build/library adventure build/adventure-dev --unpacked

# Explicitly replace only the adventure recipe after editing its files.
node studio/movie-library.mjs add build/library adventure build/adventure-dev --unpacked --replace

# Inspect logical size, actual shared bytes and orphaned objects.
node studio/movie-library.mjs inspect build/library

# Make an immutable compact archive, or recover a standalone movie.
node studio/movie-library.mjs pack build/library build/movies.tlfslib
node studio/movie-library.mjs inspect build/movies.tlfslib
node studio/movie-library.mjs extract build/movies.tlfslib adventure build/adventure.tlfsmovie
# Extraction accepts the directory too:
node studio/movie-library.mjs extract build/library overture build/overture-shared.tlfsmovie

# Existing MOVIE=1 PC player, unchanged.
build/overture/host --movie build/adventure.tlfsmovie video.raw sound.raw 0
```

An existing recipe is never overwritten unless `--replace` is supplied. Existing objects are verified byte for byte and never overwritten. New object/recipe files are written to temporary files and published by an exclusive same-directory link (or explicit recipe rename); the recipe is published only after the complete output resolves correctly. The host directory is intended for a single writer, with regular files and no symlink entries. The source directory may retain unreferenced objects after replacements or interrupted exports. Inspection reports the orphan bytes; the compact archive omits unreachable objects without deleting them from the source. Garbage collection is intentionally not implemented. Host publication is not a tested power-cut transaction on a device.

## TLFR v1 — movie recipe

All integer fields are unsigned little-endian 32-bit words. Hashes are the 32 raw digest bytes (not ASCII). The complete file and every reconstructed run are word-aligned; there is no implicit padding between runs. This format describes concatenation of already finalized movie-relative bytes, **not a relocation table**. The compiled TLFM header/directory/section checksums are unchanged. No runtime addresses are stored in TLFR.

### Header (64 bytes)

| Byte offset | Field |
| ---: | --- |
| 0 | Magic `TLFR` (0x52464c54) |
| 4 | Version = 1 |
| 8 | Header size = 64 |
| 12 | Reconstructed TLFM byte count |
| 16 | Run count |
| 20 | Total recipe byte count |
| 24 | Whole recipe CRC-32/ISO-HDLC, this field counted as zero |
| 28 | Reserved = 0 |
| 32 | SHA-256 of the exact reconstructed TLFM (32 bytes) |

### Runs (in output order)

Each run begins with two words: type, output byte count. The body immediately follows.

| Type | Body size | Meaning |
| ---: | ---: | --- |
| 0 — inline | output byte count | Movie-local bytes, copied literally |
| 1 — object | 32 bytes | SHA-256 object ID; copy whole object of exactly the declared output length |

Output starts at byte 0. Each run appends bytes, so it is impossible to express overlapping or out-of-order destination offsets. Every run length is positive and divisible by four, and the run lengths must exactly sum to the declared TLFM size. The number of runs must exactly consume the recipe, with no trailing bytes. Unknown type/version/flags are rejected. The host reader checks CRC, run bounds and count **before** allocating the output or opening objects. Object length/hash, final movie length/hash and TLFM header/CRC are checked during resolution. The resulting movie still goes through the existing C semantic validator; correct hashes are not authentication or evidence that an untrusted movie is safe.

## TLFL v1 — single-file library archive

All integer fields are unsigned little-endian 32-bit words. Hashes are raw 32-byte digests. Layout is canonical:

```text
64-byte header
object index (sorted by raw digest; 40 bytes per entry)
movie index (sorted by ASCII ID; 72 bytes per entry)
all raw objects, in index order
all TLFR recipes, in index order
```

| Byte offset | Header field |
| ---: | --- |
| 0 | Magic `TLFL` (0x4c464c54) |
| 4 | Version = 1 |
| 8 | Header size = 64 |
| 12 | Total archive bytes |
| 16 | Object count (may be 0) |
| 20 | Movie count (at least 1) |
| 24 | Object index offset = 64 |
| 28 | Movie index offset = 64 + object count × 40 |
| 32 | Payload offset = movie index offset + movie count × 72 |
| 36 | Whole archive CRC-32/ISO-HDLC, this field counted as zero |
| 40–63 | Reserved = all zero |

Object record: SHA-256 (32 bytes), archive-relative byte offset (4), byte length (4). Movie record: ASCII ID (64 bytes, zero-padded if shorter; exactly 64 need not terminate), archive-relative byte offset (4), byte length (4). IDs use `[a-z0-9][a-z0-9_-]{0,63}`. Each payload span is positive, word-aligned, and must immediately follow the previous span; no aliases, overlaps, holes or trailing bytes. IDs and digests are strictly increasing, so duplicates are invalid. A future bounded-memory device reader can binary-search these fixed-size indexes rather than loading the whole index into RAM.

An archive shares only reachable objects; it does not include orphaned objects or change the source library. It is deterministic for an identical set of recipes/objects, regardless of import order or directory enumeration order. The host implementation limits files to 64 MiB and run/object/movie counts to 65,536; smaller target capacity limits must be measured and enforced before device activation. These are not promises that an ESP8266 can map or allocate that much.

## Measured host prototype (two related movies)

Using the existing normalized Overture build, the test created another movie with a different title, a changed camera key, rearranged local artwork indices, an additional alias under a different name, and one changed pixel in a large artwork block. The song data was reused unchanged.

| Storage | Bytes | KiB |
| --- | ---: | ---: |
| Overture standalone | 673,732 | 657.9 |
| Adventure standalone | 673,760 | 658.0 |
| Two standalone files | 1,347,492 | 1,315.9 |
| Shared directory (75 + 1 unique objects, 2 recipes) | 761,608 | 743.8 |
| Compact TLFL archive (including 3,248-byte index/header) | 764,856 | 746.9 |

The second movie reused 74 of the first movie's 75 objects (593,156 bytes) and added one 9,100-byte object plus a 75,144-byte recipe. The compact archive saved 582,636 bytes (43.24%) vs the two standalone binaries. These are file payload sizes using the local generated data, not measured LittleFS allocation, flash wear or runtime memory. Movies with unrelated artwork/music will save much less; one movie alone is slightly larger because of recipe/index overhead. The active playback slot still needs room for **one full resolved TLFM**, in addition to storage for the authoritative library.

## ESP8266 integration (future R4/R5/R9)

```mermaid
flowchart TD
    A[Unpacked authoring] --> B[Immutable shared objects and TLFR recipes]
    B --> C[TLFL compact deployment archive]
    A --> D[Standalone TLFM]
    B --> E[Select movie while stopped]
    C --> E
    D --> E
    E --> F[Verify source with bounded reader]
    F --> G[Stage exact selected TLFM in owned mapped cache]
    G --> H[Existing movie_open and renderer]
```

- Keep the [existing partition and commit rules](content-loader.md). The current no-SDK ESP8266 only has a fixed first-MiB mapped window: storing an object somewhere in LittleFS does **not** make it a render pointer. No direct TLFR/TLFL access in the frame/audio path. Do not split the renderer into per-asset file reads.
- For the compact archive, read header/index in bounded chunks; for a directory, locate objects by their digest-derived filename. Validate sizes, IDs, checksums, object digests and final TLFM structure with a bounded source reader, then stream the selected movie into the contiguous cache with safe commit-last activation. The pre-erase semantic validation / source reader is still R4/R5 work, not implemented by the host-only prototype.
- No whole-library or whole-movie RAM preload. Hashing and filesystem operations occur only before the playback deadlines start, using a bounded buffer. Compare the selected reconstructed bytes to an existing valid active cache and skip writes if unchanged.
- Separate library-source storage savings from the mapped cache limit. Direct shared mapped asset pools, compression/delta patches and changed-sector-only cache writes are possible future optimizations, not required for v1.
- Provide an uploader that sends missing objects and a new/updated recipe last (not in-place mutation of shared objects). A compact archive is instead replaced as one verified file. Deletion and garbage collection need reachable-object checks and a separate explicit transaction. No automatic erase or formatting.

## Gates

- Host: both original and modified projects reconstruct byte for byte; renamed/local-index changes do not defeat raw sharing; old recipes remain unchanged after an isolated edit. Compact archives are deterministic, no duplicate object storage. Corrupt, missing, mis-sized or symlink objects; malformed recipes and archive indexes; bad CRC/hashes; and accidental overwrites are rejected.
- Device: a bounded read-only source resolver, independent format fixtures, corruption/power-cut tests, one unchanged standalone firmware, two movies selected from the same library, actual LittleFS allocation/flash writes/peak scratch/time measured on ESP8266. Existing full-show PCM/logical framebuffer/plane parity and CPU budgets remain release gates.
- Studio: discover reusable assets by stable digest/revision, choose an existing asset or fork a new revision, show affected movies and storage savings, export portable vs shared vs unpacked, explicitly resolve dependency updates and removal.
