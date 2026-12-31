# TLFM registry: stable numeric IDs and compatibility
30 December 2026 WITA — host-first proposal for issue #16 (R3). Based on main f5d7ef0. This patch does **not** change the TLFM wire format, the semantic validator, or enable flash writes.

## What is actually unstable

- 41 procedural layers: Studio used the array index of `DEMO_LAYERS` in generated C enums, the package's FOX_LAYER `what`, and live-preview calls. Moving an entry changes the meaning of old packages even though their CRC is valid. The same problem exists for the hook registry (currently one hook).
- 121 nonzero asset roles **already** have explicit IDs in `engine/movie-roles.h` and `studio/movie-roles.mjs`; role 0 is absent. The prior test compared the two current lists, but did not prevent both from being renumbered together. Role kind, semantic frame order, minimum frame/count, and the WORDS payload interpretation matter too.
- `sparkle` reads its `kind` argument from `value[0]`. Previously the custom argument order came from JSON object insertion order. Adding another custom argument ahead of kind could change the visible effect without changing the hook ID.
- Other ABI-dependent numbers (actors, faces/poses, sky/effects, ways, transitions and the fixed story/scene record schema) are also versioned semantics. They are not arbitrary layer IDs. The existing v1 validator uses CONCERT_LAYER and SPARKLE_HOOK as range ceilings; do not append layers/hooks without revisiting those limits. Future sparse IDs require membership checks, not just max-ID checks.

## Compatible first step (this patch)

Freeze the draft v1.0 assignments in `workshop/test/movie-abi-v1.json`. Explicit `abi` numbers in Studio are equal to the old indexes. Generate C enums with explicit values in ascending numeric order; use the same numeric lookup for C packing, package packing and live preview. Keep the UI order as a presentation choice. Known hook-specific fields take their declared slots even if missing; generic triggers keep their original custom-argument ordering. The existing CI role test now guards the frozen layer, hook and role mappings against coincident renumbering.

V1.0 serialized bytes remain unchanged for the canonical show; no new runtime lookup, RAM table or per-frame work. No new supported IDs, tombstone acceptance or pack fingerprint has been implemented here. Keep this first step independent from the shared read_at validator.

## Proposed wire-level gate (next, coordinate with R2/R5)

For the first formal format release, allocate a **new supported format revision** (major/minor as agreed by both readers) and a **required** ABID section with a fixed schema and 32-byte SHA-256 registry digest. Reserve a named required-feature bit if the format uses feature bits. Do not repurpose v1.0 reserved words or teach old readers to ignore the section. Old readers must reject the new revision/required feature/required tag. The digest identifies the canonical registry contract, not its actual code or an authentication signature.

Define canonical, deterministic serialization, independent of JS/UI ordering, display labels, art bytes or build timestamps. Include explicit layer IDs, versioned layer argument semantics, hook IDs and argument slot/types, role ID/name/kind/minimum/count and frame/joint ordering contracts, and the other runtime numeric enum semantics above. Use an explicit semantic revision when implementation meaning changes even if the name and number stay unchanged. Generate the same expected digest for exporter, host and firmware. Store eight words in flash; on device compare the 32 bytes during bounded validation (no SHA computation, no extra allocation or per-frame work needed). Both mapped and streaming views reject an unknown/incompatible registry before binding, and the R5 semantic gate must reject it **before** erasing the old cache. CRC correctness never establishes registry compatibility.

Start with exact fingerprint match. Append-only compat is possible later only with an explicit, tested profile compatibility table and validation of actually referenced IDs/role requirements. Never assign a retired ID to a new meaning, never silently change argument slots, and never allow old firmware to guess. Maintain reserved/tombstone IDs in the registry. V1.0 draft has no fingerprint, so it cannot distinguish an old differently ordered build: migrate by repacking editable TLFS JSON with the new exporter. If temporary v1.0 reading is retained, limit it to a documented trusted migration profile; it must not be accepted as authorization to activate arbitrary external content. No in-place binary migration that guesses numeric meanings.

### Wire gate acceptance tests

- Old frozen v1.0 canonical pack remains byte-identical after UI list reorder; unknown, duplicate, reassigned or removed IDs fail build tests.
- New revision with correct ABID accepted through both mapped and bounded read_at readers, including folder-backed sources.
- Unknown digest, wrong ABID length/flags/count, missing or duplicated ABID, stale registry but freshly recomputed outer/section CRCs, unknown referenced ID and retired ID all rejected. Introduce deliberately reordered same-kind role mapping as a regression fixture.
- Read failures during ABID access reject and preserve old cache metadata. No staging/writes in the absence of validated source semantics. No new render hot-path checks.
- Existing renderer frame/sample hashes remain unchanged. Test host and physical-device contracts separately; full-show emulation is not physical flash validation.
