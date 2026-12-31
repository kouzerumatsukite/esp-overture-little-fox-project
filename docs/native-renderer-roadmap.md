# TLFS native renderer roadmap (N0–N9)

30 December 2026 WITA. Proposal based on main `f5d7ef0`, with unmerged prototypes #27–#29. This track complements, not replaces, [the reusable movie-player roadmap](../ROADMAP.md). Native rendering is a capability of the runtime, not permission to change the flash layout or activate R5 writes.

## Destination and scope

- Genuine 320×240 ILI9341 RGB565 output, sampling higher-resolution source artwork at native pixel positions, not stretching a 128×48 rendered picture. Keep existing authored coordinates, choose viewport/camera mapping explicitly, and reserve a configurable dialogue region. Initial reference layout: fit the original 2:1 composite into the 4:3 panel without distorting actors; use remaining vertical space for authored extension/background or dialogue. Final layout needs visual approval.
- A scanline is the atomic compositing unit; batching is a transport optimization. ST7735 native 160×128 is a later profile of the same renderer; SSD1306 retains its grayscale bitplanes and coherent frame swaps. Do not require a native full-frame allocation.
- Audio is the master clock. Prepare immutable frame/field state once, render arbitrary y in painter order, and submit rows asynchronously. No filesystem access in rendering/audio loops. Avoid frame-global mutable state inside row replay.
- Retain all old builds and package semantics. No implicit reinterpretation of legacy luma as palette indices. Native capability and color asset schema must be negotiated explicitly.

## Memory and wire budgets

| Working storage | Bytes |
| --- | ---: |
| Native RGB565 frame | 153600 |
| Native RGB332 frame | 76800 |
| RGB565 scanline | 640 |
| Two RGB565 scanlines | 1280 |
| Eight-row RGB565 strip | 5120 |
| Existing TFT transfer store | 6144 |

Reuse existing render/transfer storage where feasible; the scanline sizes are not the entire renderer RAM budget. Include command lists, row cache, transition state, stack, IRAM, and audio in actual ELF/stack measurements. Bound allocations at load/prepare time; no unbounded per-row allocation.

At 40 MHz SPI, 320 RGB565 pixels cost 640 bytes / 128 us minimum; a 240-row frame costs 153600 bytes / 30.72 ms (32.55 fps theoretical). A 120-row field costs 76800 bytes / 15.36 ms (65.10 fields/s theoretical). A full woven image still takes two fields, at most 32.55 pairs/s. These are payload-only ceilings, not measured renderer performance. At 60 fields/s only about 1.31 ms per field remains for non-overlapped command, bus and software overhead. Measure before claiming 60 fields/s. 30 progressive or 50/60 fields/s are experimental targets, not commitments.

## Milestones and acceptance gates

| ID | Work | Exit gate | Status |
| --- | --- | --- | --- |
| N0 | True-color TFT output and reference | RGB332 compiled film with original color palette, RGB565 output; PC and both TFT smoke tests; legacy parity | Prototype #27/#28; color-specific CI on #28 passed; not merged |
| N1 | Native RGB565 line compositor and strip sink | 640 B line, clipping/scaling/alpha/mirror; every 320×240 test pixel through the actual TFT command stream; one-row and batched paths, guard canaries, arbitrary row order | Implemented #29; native-specific Build checks pending at planning time |
| N2 | Immutable frame preparation | Resolve audio snapshot, scene, triggers, camera, transforms, painter order once per picture; bounded command list and row intersection; deterministic replay under arbitrary scan order; no audio-clock reversal | Planned |
| N3 | Native artwork codec | Deterministic high-resolution row-decodable palette/alpha or RGB565 assets, premultiplied downsampling, sparse spans/row directories, alternate actor palettes; bounded aligned reads; size/quality comparison at 1×/2×/native; measured mapped-cache fit | Planned |
| N4 | Full progressive native show | Native geometry/layout, all layers, rigs/maps, fonts, effects, lighting, transitions and flashes; no fake upscale; host full-show reference and all audio unchanged; bounded transition memory | Planned |
| N5 | Interlaced field scheduler | Physical destination y parity, correct TFT row windows, field and pair accounting, coherent and temporal modes; no starvation; progressive fallback; measurable wire cost and image quality | Planned |
| N6 | Native sampling quality | Channel/coverage-aware bilinear and optional subpixel AA; transparent-edge tests; nearest remains baseline; compare quality and CPU/flash/stack | Planned |
| N7 | Adaptive cadence and optimization | Audio-led state selection; measured render/transfer cost, deadline and headroom; hysteresis and pair-safe mode switching; active row lists, span stepping, optional batching and dirty rows only after correctness | Planned |
| N8 | Portable color/native TLFM | Versioned required-feature bits, bounded palettes and row directories, high-resolution tiers/legacy fallback, same semantic checks mapped/streamed/exporter; cache fits, two shows with one unchanged firmware, no silent fallback to wrong colors | Planned; coordinate R2/R3/R6/R8/R9 |
| N9 | Studio and hardware validation | Native viewport and actual progressive/field preview; raw field/GRAM capture, optional weave/bob export, full show on pinned espemu and physical panels; visual review, profiling and documented defaults | Planned |

N2 can begin while N1 CI runs; N3 and N2 can proceed in parallel, then N4. N5 transport tests can be prototyped independently of N4; full-show interlace is gated on N4 correctness. N6/N7 optimize only against a correct native reference. N8 must use the shared checker and stable registry from R2/R3. Do not merge stacked prototype branches without checking their parent dependencies.

## Field modes (N5)

- **Progressive:** render y=0..239 from one snapshot. One contiguous CASET/PASET/RAMWR window; batches of 1..8 consecutive rows permitted.
- **Coherent weave:** render parity 0 then parity 1 from the same frozen snapshot; pair becomes complete after both fields flush. Half the work per field, but no doubled unique animation cadence. Initial correctness reference.
- **Temporal interlace:** render alternating parity using a fresh audio-aligned snapshot for each field. More frequent motion updates, but the panel holds opposite-parity lines from the preceding time. Moving edges can comb; horizontal details may shimmer. Opt-in after tests.
- **Adaptive:** decide progressive vs interlace, or field cadence, with hysteresis using measured CPU/render/transfer/audio headroom. Complete or explicitly invalidate a pair before changing mode; start with progressive full refresh after mode changes/seeks. Do not silently skip one parity indefinitely.

ILI9341 GRAM retains the untouched rows; this is software partial-update interlacing, not changing the LCD's hardware scan mode. A single contiguous window cannot skip every second row. For field writes, retain the full column window where safe, set a one-row PASET and RAMWR for each actual destination row, and send its 640 bytes. Verify controller address behavior and timing in espemu and on real glass; do not assume special row-stride support. Noncontiguous writes cannot use the existing sequential strip contract unchanged. For example 120 rows × (5-byte PASET + 1-byte RAMWR) = 720 command/data bytes if CASET is retained, excluding GPIO/DC changes, busy waits, controller overhead and optional repeated CASET. Measure them. Avoid rewriting skipped rows merely to preserve contiguous transfer.

Suggested API separates begin-frame(snapshot, mode), begin-field(parity, snapshot), submit-row(y, aligned_pairs), end-field(), and end-pair()/progressive-complete accounting. Reject out-of-range, wrong parity, duplicate/nonmonotonic row submissions; wait for final transaction before counting. Partial field on cancellation is not a completed picture. Use a full progressive refresh on recovery. The compositor is independent of the panel scheduler.

```text
prepare immutable scene state (audio-derived timestamp)
choose parity / progressive row set
for y in selected physical rows:
    clear one RGB565 line
    draw intersecting layers in painter order
    apply row-local effects and dialogue
    submit row while servicing audio and SPI
finish final transfer
update completed-row/field/pair/frame counters
```

## Frame preparation, effects and transitions

Use bounded immutable draw commands with bounding boxes, row spans and stable ordering. Start with a linear intersection test, then add active-layer lists or y start/end buckets only if profiling shows benefit. For each row, evaluate scale/mirror/rotation and texture sampling in source coordinates. Freeze procedural seeds, animation state, scene timing and camera before rendering, so reverse or shuffled row order gives identical progressive pixels. Transform actual native coordinates, not previous low-resolution framebuffer values. Clip all source and destination bounds.

Old and fresh scene caches in the legacy compositor are whole-picture buffers. For native transitions, replay two frozen scene command lists into two lines and blend/wipe; transitions that sample another y must explicitly resolve that source row, with a bounded row cache or recomputation. Never rely on previously emitted GRAM lines as readable scratch. Start with fade/wipe/dissolve, add complex theatre/warp and other transitions only with reference tests. Global flashes need a deliberate pair-safe/progressive policy; interlaced flash mismatch is a visual defect, not a free speedup.

## Quality and safety gates

- Reference comparisons: native progressive row vs host reference; coherent interlace woven pair equals progressive bit-for-bit at the same frozen time. Temporal fields compared against their own timestamp reference on selected rows; opposite rows unchanged. No artificial parity-time equality requirement.
- Synthetic patterns: distinct corners/rows and RGB primaries, 1-pixel horizontal lines, translucent moving fox, mirrored sprites, clipped art, rapid camera/scene cuts, white flash, zero-alpha texels, malformed directories and palettes. Test odd/even first fields, startup, seek, pause, missed deadlines, cancellation, mode change, and frame/field counters.
- Full-show traces: actual submitted and fully flushed pictures/s, fields/s, completed pairs/s, field age and parity gap, per-row/render/prepare time, bus busy versus CPU service/wait, command overhead, p95/p99/peak, missed budgets, audio underruns, timestamp reversals, memory/stack and flash usage. Keep the historical 29.952 ms metric for comparison but add true progressive/field budget references. Do not confuse field rate with full-picture rate or sum overlapping CPU and bus time.
- Regression: preserve legacy grayscale image/PCM hashes and defaults, zero newly introduced audio gaps, no new display artifacts on old paths. No assumed native performance numbers; use measured values. No hardware tear-free guarantee without scan/TE synchronization and physical testing.
- Preview actual persistent GRAM state as the default interlace view, optional bob or weave for diagnostic/export use; mark coherent/temporal and field timestamp in exports. Native art visual quality requires Kouzy's review.
- Cache layout remains the approved R4 candidate (782336 B active movie maximum), not an automatic expansion to fit new assets. If native assets do not fit, test palette/row compression, multiple asset tiers and later bounded streaming design; fail explicit compatibility checks. Do not introduce playback FS reads, unsafe flash writes or silent low-resolution substitution.

## Immediate next change

N2: implement a bounded immutable frame-command representation and row replay reference on the host, then connect a small actual TLFS scene (not just a synthetic gradient) to the native sink. In parallel, N5 transport-only parity test with a synthetic asymmetric image, verifying untouched rows and exact 120-row field writes. Use existing #29 one-row APIs for progressive output; keep interlace separate until destination row addressing is proven. No change to current shipping defaults.

Related PRs: [#27 color sink](https://github.com/kouzerumatsukite/esp-overture-little-fox-project/pull/27), [#28 compiled color prototype](https://github.com/kouzerumatsukite/esp-overture-little-fox-project/pull/28), [#29 native line foundation](https://github.com/kouzerumatsukite/esp-overture-little-fox-project/pull/29). This document is a plan, not confirmation that any unmerged code has shipped.
