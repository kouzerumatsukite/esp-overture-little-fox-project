# C1/C2 compiled-color prototype — 30 December 2026 WITA

Build the compiled Overture with `COLOR_ART=1 TFT=st7735 ./build.sh` or substitute `ili9341`. Both color TFT builds default to RGBA8888 palettes. Use `ST_PALETTE=0 COLOR_ART=1 TFT=st7735 ./build.sh` for the compact RGB565 palette variant. The converter downsamples Studio WebP art with premultiplied alpha and keeps the existing PNG coverage. In the compact variant each A4:index4 texel stores four bits of coverage and a four-bit palette index. Each 16-color palette costs 32 bytes, with an alternate palette for CutieDot where available. The converter lists missing or mismatched source art in color-assets.json. Dialogue retains its grayscale nibble format.

The renderer expands palette colors to RGB888 for lighting, filtering, blending and transitions. Each 128×48 canvas takes 24 KiB in aligned 0x00RRGGBB words. The previous scene uses another 24 KiB in instruction RAM. Finished pixels are converted to RGB565 for transfer. To leave room for the canvas and 12 KiB transfer buffer, the color build reads the PDM audio lookup table from mapped flash. Palette size still limits the source colors.

`PC=1 COLOR_ART=1 ./build.sh` produces build/color/overture/host. With PLANES=0 each frame contains 12,288 bytes of little-endian RGB565 followed by 256 bytes of scroller data. Default color binaries are in build/palette-rgba for ST7735 and build/double for ILI9341. The default OLED build retains its byte canvas.

## ST7735 display modes

Build with `COLOR_ART=1 TFT=st7735 ./build.sh`. The same firmware supports all four combinations of picture size and scan mode. After boot, hold FLASH for 0.8 seconds and release to enter USB control at 115200 8N1. Send single lowercase keys, then hold FLASH again to return to speaker playback.

| Control | Boot setting | Effect |
|---|---|---|
| `c` | `ST_CLASSIC=0` | Toggle the original progressive canvas and whole-picture transfer |
| `f` | `ST_FULLSCREEN=0` | Switch between the complete 128×48 scene and a 160×128 crop |
| `i` | `ST_INTERLACE=0` | Switch between progressive and alternating odd/even rows |
| `s` | Strips on | Compare direct eight-row rendering with the 128×48 canvas |
| `?` | | Report requested settings |

For a direct comparison, press `c` on the default strip build. Classic mode
renders the complete 128×48 RGB888 scene, packs a snapshot into the existing
12 KiB RGB565 buffer and sends it with 16 caption rows in one 128×64 window.
While the CPU draws the next picture, `tft_poll()` feeds that snapshot to SPI.
The HUD has its own window. Both renderers use the same current palette,
filter and dither settings. Build with `ST_CLASSIC=1` to start in classic mode.

Press `c` again to restore the previous size, scan mode and strip preference.
The `f`, `i` and `s` keys leave classic mode and toggle the corresponding saved
setting. With `s` alone, canvas rendering still uses the pipelined scanline
transfer. UART reports `classic=1` for the requested classic mode and counts
its submissions separately under `classic_frames`.

The small picture starts at (16,48). It updates 6,144 RGB565 pixels per progressive picture. Captions above it transfer only when changed, and the CPU monitor has its own window. Fullscreen draws 20,480 pixels per picture, with outlined captions at the bottom and the monitor at the top. Its camera shows 60×48 authored dots, so subjects near the edges can leave the frame. `ST_VIEW_X=0..68` sets the left edge at build time, centered at 34 by default. Titles and portraits use the full screen width. Both modes use the ST7735 artwork bank and palettes.

Interlace takes a fresh animation timestamp for each field. After an initial progressive refresh each eight-row buffer covers 16 panel rows. The renderer steps directly through even or odd coordinates and packs those rows consecutively. This takes three strip passes per compact field or eight per fullscreen field. That sends 3,072 or 10,240 picture pixels per update. A size, filter, scan or rendering change, or a restart, triggers another progressive refresh. Fast motion can show alternating row edges. The monitor counts complete pictures (two fields) and UART `updates/s` counts individual updates. A higher field rate can coincide with a lower complete-picture rate.

The planner borrows the existing canvas, transfer and transition buffers. The original canvas path handles disabled strips, unsupported draws and oversized plans. It also handles direct RGBA scenes with unindexed night ground. Both transfer modes remain available in that path, which scales the finished canvas for fullscreen. The default palette host replay covered all 8,890 frames at each size without fallback, including native transitions and sampled AA and bilinear checks.

## ST7735 with an RGBA8888 palette

Run `ST_PALETTE=3 TFT=st7735 ./build.sh` for `build/palette-rgba/overture-demo-st7735.bin`. Each texel uses one byte to select a complete color and opacity pair. Each sheet shares up to 256 aligned 0xAARRGGBB entries across its frames. A sheet with transparent holes reserves index 0 for those holes. A fully opaque sheet can use all 256 entries for colors.

The converter preserves exact visible RGBA values when they fit. For larger sheets, it groups colors by their appearance on light and dark backgrounds and dithers between nearby entries. It keeps fully opaque pixels opaque. Different opacities of one color can occupy multiple slots. The firmware expands a single palette entry before lighting, filtering and blending. Serial `d` still controls only the final RGB565 dithering.

The tested image uses 945,092 bytes and fits in mapped flash. CI publishes it as `color-prototype-st7735`. The full four-byte-per-texel build remains available with `ST_RGBA=1`.

## ST7735 with two-bit alpha

Run `ST_PALETTE=2 TFT=st7735 ./build.sh` for `build/palette-a2/overture-demo-st7735.bin`. Each texel uses the top two bits for opacity and the bottom six for one of 64 RGB888 colors per sheet. Index zero is a usable color. Alpha expands to 0, 85, 170 or 255 before blending and filtering. The converter dithers intermediate coverage between adjacent levels on an 8×8 grid anchored to the frame. Exact levels stay uniform. The artwork also uses color dithering, independent of the final RGB565 toggle on serial `d`.

The tested 865,916-byte image fits in mapped flash. CI publishes this variant as `color-prototype-st7735-a2`. For the 255-color variant with binary transparency, use `ST_PALETTE=1`.

## ST7735 with one-byte palette indices

Run `ST_PALETTE=1 TFT=st7735 ./build.sh` for `build/palette/overture-demo-st7735.bin`. This standalone option enables compiled color. Each sheet shares up to 255 opaque RGB888 colors across frames. Index 0 always means transparent, so black can still be opaque. CutieDot variants use separate indices and palettes. Dialogue retains its monochrome encoding.

The converter uses an 8×8 ordered pattern to turn partial coverage into opaque pixels and holes. At half coverage, 32 of 64 pixels show the artwork. For sheets with more than 255 visible colors, it also dithers between nearby palette colors. Both patterns start at each frame's origin before cropping. This keeps identical frames stable. Soft edges can look stippled, especially at low resolution. The firmware still blends layers in RGB888 and converts the result to RGB565.

The artwork dithering is baked in. Serial `d` controls only the final RGB565 dithering. The tested 924,556-byte image fits in mapped flash with no external art bank. CI publishes this variant as `color-prototype-st7735-palette`.

## ST7735 with eight bits per channel

Run `ST_RGBA=1 TFT=st7735 ./build.sh` for `build/rgba/overture-demo-st7735.bin`. This option enables compiled color automatically. Each cropped sprite and background texel occupies one aligned 0xAARRGGBB word. The converter keeps the original small PNG alpha at eight bits and samples RGB from the Studio source with the usual fallback. Identical crops share storage. Dialogue keeps its original monochrome encoding. Both nearest and filtered sampling blend into the opaque RGB888 canvas.

The tested RGBA bank starts at 0x50000 and uses 2,592,640 bytes. The full image uses 2,920,320 bytes. Use a dedicated 4 MiB board and back up flash before writing at offset zero. The RGBA and ILI9341 double-resolution banks together exceed 4 MiB. Keep the compact ST7735 option for smaller images.

The ESP8266 maps the first MiB of flash at 0x40200000. The first 704 KiB of RGBA data (0x50000 through 0xfffff) therefore uses hardware-cached aligned loads. Each word at or above 0x100000 goes through a 512-byte software cache backed by SPIRead. The renderer checks the address per word so a single crop can span the boundary. The generator places frequently read scenery and sprites first. Changing the order requires rebuilding and flashing the matching image because the scene tables contain physical offsets.

## Output dithering

Compiled color TFTs enable 4×4 ordered Bayer dithering after blending and before RGB565 transfer. The matrix stays fixed on the output grid in native strip modes and on the 256×96 artwork grid in four-pass ILI9341 mode. Text and monitor output stay crisp. The PC reference capture retains direct rounding.

## Runtime controls

Build with `COLOR_ART=1 TFT=ili9341 ./build.sh` or substitute `st7735`. Both boot with speaker output and nearest sampling. After startup, hold FLASH for at least 0.8 seconds and release to select USB serial. Wait for the prompt on UART0 at 115200 8N1. Holding FLASH during reset selects the ROM bootloader instead. GPIO3 is shared with I2S, so the speaker goes silent in control mode. Use an isolated or series-resistor USB adapter and avoid driving GPIO3 while the speaker output is active. Disable terminal DTR/RTS auto-reset if needed.

| Key | Action |
|---|---|
| `a` | Toggle 2×2 artwork antialiasing |
| `b` | Toggle coverage-weighted bilinear artwork sampling |
| `d` | Toggle Bayer dithering independently of sampling |
| `n` | Restore nearest sampling and leave dithering unchanged |
| `s` | Toggle native strips on ST7735 and double ILI9341 |
| `c` | Toggle ST7735 classic canvas and whole-picture transfer |
| `f` | Toggle ST7735 fullscreen |
| `i` | Toggle interlace on ST7735 and double-art ILI9341 |
| `p` | Pause or resume the audio-led timeline |
| `r` | Restart and resume |
| `?` | Report the current settings |

No newline is needed. Playback commands apply at audio block boundaries. The status reports requested settings. Filter and dithering changes apply at the next picture, which may take several seconds at maximum quality. Hold and release FLASH again to return to the speaker and resume with the chosen filters. Reset restores the build defaults. CI exercises both real pin modes in espemu without lax UART routing.

## Pipelined scanline transfer

The native ST7735 and ILI9341 strip paths use two RGB565 line buffers in
spare instruction RAM. Together they take 640 bytes on ST7735 or 1,280 bytes
on ILI9341. All reads and writes use aligned 32-bit pixel pairs. The RGB888
strip, scene plan and effect maps keep their existing storage.

While the CPU converts the next row, `demo_poll()` feeds the previous one
to HSPI in 64-byte bursts. The last row of a strip can continue sending as
the next strip is drawn. This is cooperative polling. A producer that catches
up with the transfer keeps polling audio and SPI until the FIFO has accepted
the previous row. A field or picture completes only after the final burst
leaves the FIFO. No DMA channel or full-frame transfer buffer is required.

## Interlaced strip rendering

Both panels default to progressive output. Set `ILI_INTERLACE=1` or
`ST_INTERLACE=1` to request interlace at boot, or press `i` over serial.
The first update after a mode change refreshes the whole picture. Subsequent
fields sample alternating rows at fresh animation timestamps. A field sets
the column range once, then sends just the page address and RAM write
command for each subsequent row. Captions outside the ST picture have
their own window. UART reports individual updates per second. The on-screen
FPS counts complete pictures.

| Picture | Rows stored per strip | Panel rows covered | Passes per field |
|---|---:|---:|---:|
| ST 128×48 | 8 | 16 | 3 |
| ST 160×128 | 8 | 16 | 8 |
| ILI 320×120 | 8 | 16 | 8 |
| ILI 320×240 | 4 | 8 | 30 |

The 320×120 view packs four rows in its last field strip and updates
alternating caption and monitor rows too. The ILI four-pass compatibility
renderer always sends a progressive picture. Interlace resumes after a
full refresh when native strips return.

## Double artwork on ILI9341

The compiled color build writes a 320×240 RGB565 frame. The scene occupies rows 80–199, preserving the authored aspect ratio. The rest of the display holds captions, status and margins.

In nearest mode the renderer freezes the timestamp, records visible draws once and samples the doubled textures directly at 320×120 panel pixel centers. It composites eight RGB888 rows at a time and applies Bayer dithering on the native grid during transfer. The existing 24 KiB canvas holds 10 KiB of pixels and up to 14 KiB of commands and extra effect maps. The old 12 KiB transfer buffer holds two byte maps for effects such as mist. Strips update top to bottom and the panel can show a partial refresh.

Press `s` over serial to compare against the previous renderer. The `strips` status indicates the preference. AA, bilinear filtering, curtain resampling, scene transitions and plans that exceed the buffers automatically use the original four passes before any strip is sent. That path renders four 128×48 sample planes at a single timestamp, interleaves them and fits 256×96 to the same picture region. Sampling and dithering positions differ between paths.

In an 8,890-frame host replay, 7,996 frames used strips and 894 used the fallback. In a 12-second ESP8266 emulator capture at 160 MHz, mean whole-frame time for timestamps 7.0–10.1 seconds decreased from 263 to 207 ms. These measurements cover the opening and do not predict physical panel speed.

The converter reads the original Studio WebP files again and downsamples them directly to twice the small dimensions. It derives independent crop bounds and RGBA8888 palettes for the 2× textures. Each of the 466 cropped frame entries uses one byte per texel. The four sample positions are stored consecutively for sequential reads. Alternate character parts have their own indices and palettes. The renderer uses 2× parts directly and retains standard textures for paths that sample at the original resolution. Dialogue, procedural effects and missing-source artwork such as curtains still use legacy detail. Transitions recompute both scenes per phase. The trade-off is substantial CPU cost. Use `ILI_DOUBLE=0` for the earlier single-plane color build in build/color.

**Flash warning.** The double image is for a dedicated 4 MiB device. Flashing at offset zero replaces any data in the image range, including overlapping filesystem or TLFS data. Back up existing flash first. This compiled build has no filesystem and cannot be combined with MOVIE=1. The build rejects images extending beyond 0x3f8000.

The 2× bank starts at 0x78000. Omitting unused low-resolution copies makes room for 544 KiB of frequently sampled scenery in the first mapped MiB. The packer keeps each crop on one side of the boundary so the renderer can use aligned mapped reads for a whole crop.

For external flash, the first visible draw of a crop up to 6 KiB loads all four planes into the 24 KiB transition buffer. Up to 24 crops can stay resident across draws and frames. The buffer wraps when full and invalidates overlapping crops. The stage effect and transitions discard those entries before overwriting the buffer. During transitions and for larger external crops, sampling falls back to four 128-byte read lines, one per source plane so adjacent pixels do not evict one another. The renderer polls audio between 256-byte loads.

The tested Xtensa build uses 2,573,056 bytes for the bank and 3,064,576 bytes for the complete image. That leaves 1,096,960 bytes before the last 32 KiB. A separate 561,580-byte OLED artwork copy would fit by size alone. The image does not embed an OLED player or select controllers at runtime.

## Recording the TFTs

The **Compiled true-color movie prototype** workflow applies a capture hook to its pinned espemu checkout only. It records the emulated panel at 30 samples per guest second, including repeated frames and partial transfers. Each MP4 includes mono 48 kHz AAC decoded from the same run’s I2S speaker stream. The capture preserves the delay before firmware starts the transmitter. This represents the digital speaker signal before amplification and physical speaker effects. Download the MP4 and UART trace from each color-prototype artifact. Pull requests capture 24 seconds. Select **full_show** on manual dispatch for 182 seconds. Video scaling uses nearest neighbors for inspection.

The TFT monitor defaults on for compiled color. Set `TFT_MONITOR=0` to hide it or `TFT_MONITOR=1` to enable it on a standard TFT build. The display needs eight logical rows of free top margin. About every 2.75 seconds, FPS reports submitted pictures per second, DRAW counts rendering CPU cycles excluding nested sound and panel work, and TFT counts polling, copying, blocked submission and monitor service as a percentage of elapsed cycles. These are elapsed CPU shares, including waits. They do not measure SPI utilization. UART also reports sound and gaps. Heavy filtering can reduce playback to a few frames per second. The monitor is part of the firmware, so it also appears in captures.

## Experimental native full-panel ILI9341 camera

Build with `COLOR_ART=1 ILI_FULLSCREEN=1 TFT=ili9341 ./build.sh` (separate
`build/fullscreen/` output). This renders 320×240 at the panel-pixel centers,
with a single GRAM window and consecutive four-row RGB strips in progressive mode. The two 4-row
strips reuse the former eight-row scratch region; the separate transition plan
borrows the existing aligned-word transition arena, and the external sprite
cache is disabled while that arena is borrowed. No full-panel framebuffer is
allocated. The initial camera is a 5:1 aspect-preserving cover of the 128×48
OLED-authored scene, not a vertical stretch. It sees 64×48 authored pixels;
`ILI_VIEW_X=0..64` shifts this viewport, default 32. This is a **reframing
prototype**, not newly directed 4:3 artwork or a promise that every element of a
wide shot survives the crop. Screen-space logo, titles, portraits and the overlaid
caption retain their designed proportions and width. Original 2× indexed
textures are sampled directly; there is no 256×96 composited frame to enlarge.

Curtains reproject the scene's recorded commands and sample both curtain sheets
at panel coordinates. Transitions replay two scene plans, then merge at the
strip pixel positions; procedural masks retain their authored grid. Native
bilinear and AA sample texture footprints, not a completed framebuffer. The
legacy compatibility path is still available for unsupported future plans or
when switched off with serial `s`; it fills the same cover viewport. Normal
full-screen playback reports cumulative `native=` and `fallback=` counts over
UART. The full-show host test requires all 8,890 frames to have a valid native
plan and all 76,800 pixels to be initialized, plus sampled filter checks. The
full-screen build is opt-in and independently testable. The art bank begins at
0x80000, leaving room for the additional renderer code (the old double build
retains 0x78000). It uses the same format and flash-overlap precautions. Do **not** flash
it over an existing LittleFS library; real-board validation is still required.

### Compact progressive fast path

On compiled ST7735, native compact progressive strips use the 512 spare
words after two 128×8 RGB888 compositor strips in the existing 2,560-word
arena as a single 128×8 wire-order RGB565 submission. The preceding strip
is drained before reusing that packed area, but the next compositor may
repaint both RGB888 strips while the transfer is live. This keeps one GRAM
window and avoids synchronizing at every row. Fullscreen, canvas fallback,
and alternating fields retain the two-line pipeline. No extra static RAM
or additional framebuffer is required.

The 1× compositor also uses exact Q16 coordinates where a source dimension
is unscaled, resolves cropped/mirrored sprite spans once per row, hoists
living-character row and tail displacement out of the per-pixel sampler,
and applies unscaled procedural masks directly. Filtered and fullscreen
sampling retain the general path. The compact and fullscreen full-show
sanitized checksums match the pre-change renderer (8,890 frames and 54
filter checks each, with sampled parity comparisons). The TFT bus test
also checks nonuniform RGB565 pixels, both dither modes, and source reuse.

Build-time opt-outs: `ST_BATCH_STRIPS=0` and `ST_FAST_SPANS=0` isolate the
changes. On the same locally compiled c81368c baseline and ESPemu 160 MHz,
scene time 2.026–11.940s, 15s guest run, default palette, nearest/dither on:

| Mode | Draw ms | Audio ms | TFT ms | Total ms | Updates/s |
|---|---:|---:|---:|---:|---:|
| Classic baseline | 23.439 | 6.005 | 6.056 | 35.515 | 28.157 |
| Native baseline | 26.343 | 7.077 | 8.309 | 41.745 | 23.955 |
| Batch only | 26.586 | 6.784 | 6.499 | 39.885 | 25.072 |
| Fast spans only | 23.116 | 6.540 | 8.282 | 37.951 | 26.350 |
| Both | 23.060 | 6.255 | 6.594 | 35.921 | 27.839 |
| Native baseline alternating | 16.881 | 4.541 | 4.937 | 26.374 | 37.917 |
| Both alternating | 15.176 | 4.322 | 4.900 | 24.411 | 40.966 |

These are mean measured frame or field intervals, not physical panel
measurements. Normal playback reported zero audio gaps and zero native
fallbacks. Both builds retained 76,768 bytes BSS and 25,472 bytes spare
IRAM (local GCC12.2 build); combined firmware adds about 2.8 KiB code.

### Bayer RAM and experimental PDM word cache

`BAYER_RAM=1` (default) uses four initialized aligned 32-bit DRAM bias
rows (16 bytes). This avoids mapped-flash L8UI exceptions per PANEL
pixel. `PDM_HOT_CACHE=1` enables the optional 32-entry, 256-byte
DRAM word lookup cache, which produced identical bits over 1,966,080
host encoded samples but was slightly slower, so defaults to zero.
`HOT_AUDIO_POLL=1`/2 are optional code-placement selectors (audio-next
only/both poll functions); ST benchmarks here use level 0.

Matched 3–18 s and 135–144 s scene windows, 160 MHz ESPemu, 146 seconds
each, optimized compact native progressive build:

| Variant | Opening FPS | Everyone FPS |
|---|---:|---:|
| Original packed-strip/fast-span build | 25.845 | 38.144 |
| Bayer rows in RAM | 27.925 | 43.482 |
| Bayer + PDM cache | 27.674 | 43.168 |

Bayer default: +8.0% opening and +14.0% ensemble throughput with
unchanged BSS and IRAM usage, 16 extra initialized DRAM bytes.
All runs report zero gaps and native fallback. Host Bayer 16 rank /
12,288 channel quantization and TFT bus checks passed.


## Extended canvas: integer 2× staging

Build `COLOR_ART=1 ILI_EXTENDED=1 TFT=ili9341 ./build.sh` to create a separate
`build/extended/` image and CI target. The screen is 320×240; the centered,
original 128×48 logical stage becomes **256×96** at exact 2× density, located
at (32,72). The authored 2× textures are sampled one texel per output pixel
when an individual asset is at unity scale. Existing authored zoom/animation
remains intentional asset-level motion, not a rescale of the finished scene.
The logical camera extends to x=-16…143 and y=-36…83. Art outside the former
stage can be visible, and repeating landscape layers extend their horizontal
range. Sky extensions fade edge texels into a matching sky-color field,
ground uses native reflected lower texture rows, and the opening's procedural
hill and mist are evaluated directly over the larger coordinate domain.
These are first-pass scenery extensions, not newly painted 4:3 artwork.
The original stage position is unchanged and captions remain an exact 2× HUD.

This uses the same bounded four-row strip/transition plan model as fullscreen;
there is no 320×240 framebuffer or post-render upscale. The old cover camera
and original builds remain available. Compatibility mode draws only the
centered exact 2× stage on black, without stretching. The full-show host
verification and separate CI target are also run on this configuration.
`workshop/test/extended-preview.c` can render the native host view at 25 FPS
with the compiled soundtrack, independently from real firmware frame timing.
The same dedicated 4 MiB flash safety precautions apply.

### Real 256×96 stage and two-field mode

`COLOR_ART=1 ILI_STAGE=1 TFT=ili9341 ./build.sh` builds into
`build/stage/`; add `INTERLACE=1` for `build/stage-interlace/`.
This is distinct from cover, extended and legacy builds. It renders at exact
2× in a 256×96 stage (panel x32–287, y72–167), with black margins cleared
at startup, an independently updated caption and optional monitor. Only
changed caption rows are sent.

Progressive mode writes the stage in twelve 256×8 strips through one
address window (49,152 RGB565 bytes, 9.83 ms ideal wire time at 40 MHz).
Interlace assembles six 256×8 packed strips for one temporal field:
each strip spans sixteen physical rows, with either even or odd scanlines.
The other parity remains in panel GRAM. Columns are set once per field,
then one page window per selected row (24,576 bytes, 4.92 ms ideal wire
time plus commands). Dither and texture sampling use physical row coordinates.
Each field takes a fresh audio timestamp; moving scenes can show combing.
The UART `fields/s` rate is temporal updates/s, not complete frames/s;
two fields make a full spatial refresh. Real speedup depends on planning,
audio, flash and SPI overhead. No new full framebuffer is allocated.
Compatibility mode uses the same viewport and field parity.

Dedicated 4 MiB demo images only: the external artwork bank overlaps the
proposed LittleFS region, so back up the board before flashing.

## ILI9341 packed wire rows and indexed span fast paths (local experiment)

Both optimizations are independently switchable: `ILI_BATCH_STRIPS=0`
restores the synchronous RGB565 transfer, and `ILI_FAST_SPANS=0` restores
the original rasterizer. Defaults are 1 in double-art ILI builds.

* The 256x96 stage uses 2,048 RGB888 compositor words, 256 transition
  scratch words and the last 256 words of the existing 2,560-word arena
  as two alternating 256-pixel RGB565 wire rows. The compositor can
  reuse output and transition scratch while the pending row drains.
  Each field still writes only its 48 physical rows with the original
  column/page windows. Non-stage 320-wide modes use two 640-byte
  word-aligned IRAM wire rows (1,280 additional bytes). No new framebuffer.
* RGB565 rounding uses exact division by 255 with the same Bayer rank,
  without a per-channel division helper. Palette spans precompute the
  row, phase, crop and animated lean; exact 2x spans clip once. Uncached
  external detail indices retain the same four flash cache lanes and
  original 2x phase. Scaled ordinary cached spans retain their prior
  row path. Masks in exact 2x views apply to both original panel pixels;
  bilinear and AA keep their original sampling.
* Host transport tests cover original 320x120, full 320x240, extended,
  stage, dither on/off, native/fallback and field parity. Reusing the
  RGB888 arena immediately after submission does not change queued
  pixels. Synthetic texel checks include mapped and uncached crops,
  mirrored phases and transitions. Exact divide identity checked for
  all 65,535 unsigned numerators below 65,535.

ESPemu LX106 at 160 MHz, same GCC 12.2.0 local build, 20-second
runs, scene timestamps in [3,000, 18,000] ms. Rates are reciprocal of
mean measured update duration, not monitor's rounded instantaneous
rate. Field updates are temporal alternating rows, not full pictures.

| Mode | Old updates/s | New updates/s | Draw ms old/new | TFT ms old/new |
|---|---:|---:|---:|---:|
| Stage progressive (256x96) | 6.566 | 7.614 | 94.52 / 84.65 | 28.85 / 21.43 |
| Stage interlace (256x48 per field) | 11.707 | 13.567 | 52.82 / 47.58 | 15.92 / 11.72 |
| Extended canvas (320x240) | 2.104 | 2.327 | 278.29 / 268.51 | 104.70 / 78.81 |
| Native cover (320x240) | 2.269 | 2.588 | 255.62 / 238.06 | 103.05 / 77.41 |

All runs completed with zero reported audio gaps and native fallback.
For each of stage, extended and native cover, both baseline and
optimized host ASan/UBSan runs replayed 8,890 frames plus 54 filtered
checks, matching checksums `75f54d22`, `553041a8`, `a1948330`
respectively. Both stage field parities also match their frozen frame.
Stage BSS +8 bytes, IRAM code +140 bytes; stage transfer arena unchanged.
Full-width modes consume the additional 1,280 IRAM bytes described
above. External art bank size unchanged (3,098,112-byte image);
physical board timing remains untested.

## Hot RAM, bounded raw reads and audio polling

The CPU counter experiment showed that the Bayer rank byte loads could
trigger exceptions for practically every displayed pixel; in the ensemble
scene, cached execution was also repeatedly evicted by external art reads.

* `BAYER_RAM=1` (default): four initialized 32-bit rows in DRAM, 16 bytes
  total. Extraction is a word load and shift, not an L8UI from PROGMEM.
  All 16 ranks and 12,288 channel quantization cases match the reference.
* `ART_BATCH_READ=1` (default): the read-only IRAM wrapper transfers up to
  1 KiB of indexed artwork in a single cache-off interval, in aligned
  ROM reads of at most 256 bytes. An aligned DRAM scratch block is copied
  with 32-bit stores into the IRAM destination. Restore cache and interrupt
  state even on error, before polling audio. The actual emulator chip
  fixture verifies guard words, all sizes 4–1024, invalid bounds/lengths,
  a ROM read error followed by successful mapped execution, and no writes.
* `ART_CACHE_BYTES=256` is the stage default; 128 and 512 are comparison
  options. Four 256-byte cache phase lines reuse IRAM (1 KiB); the old
  four 128-byte DRAM lines are released. 512-byte lines consume almost
  all IRAM and are not the default. Full-width ILI modes keep 128-byte lines.
* `HOT_AUDIO_POLL=1` is the 256-byte stage default: place
  `audio_next_buffer` in IRAM. Level 0 leaves it in flash; level 2 also
  places `demo_poll` in IRAM. Level 2 leaves zero IRAM headroom for the
  256-byte stage build, so remains an explicitly experimental option.
  With the default stage configuration, 768 bytes of IRAM remain and
  approximately 4,924 bytes remain above BSS for the stack.
* `PDM_HOT_CACHE=1` is a 32-entry, 256-byte direct-mapped DRAM word cache
  of the existing mapped PDM lookup table. Default is **off**: both ST
  and ILI comparisons show added lookup cost and no useful overall gain.
  Host differential test checks 1,966,080 encoded samples exactly.

ESPemu 160MHz, same GCC 12.2 non-debug builds, scene windows 3–18 s
and 135–144 s, 146 simulated seconds per compared mode. Field updates
are not full pictures; all variants report zero audio gaps and native
fallback. These are modeled timings, not physical-board results.
The ROM model times aligned 256-byte reads but not all smaller requests,
so larger cache line timing comparisons should be rechecked on silicon.

| ILI stage variant | Opening fields/s | Everyone fields/s | Everyone instruction refills/field |
|---|---:|---:|---:|
| Baseline | 13.567 | 11.109 | 12,486 |
| Bayer RAM only | 14.215 | 11.725 | 12,640 |
| Bulk preload, 128 B | 14.195 | 13.932 | 8,855 |
| Bulk preload, 256 B | 13.929 | 13.302 | 6,962 |
| Bulk preload, 512 B | 14.153 | 13.422 | 6,133 |
| 256 B + PDM cache | 13.830 | 13.332 | 6,945 |
| 256 B + audio-next IRAM (default) | 14.146 | 14.413 | 5,925 |
| 256 B + both poll functions in IRAM | 14.258 | 14.750 | 5,116 |

The conservative stage default reduces ensemble instruction+data refill
counts per field by about 49% while improving field rate by 29.7%.
It frees 512 B of DRAM phase-cache storage and spends 16 B on the
Bayer rows. Static BSS 76,928 B, data 68 B, IRAM text 6,144 B and
spare section 25,856 B. Full-width extended ILI firmware compiles and
passes a 20-second emulator smoke test. Host ASan/UBSan full-show
checksums remain exact: stage `75f54d22` with both 256/512-byte lines,
extended `553041a8`, native cover `a1948330` (8,890 +54 checks each).

### Integrated renderer selection

The ST renderer and optimized ILI renderer are selected at compile time; shared arithmetic and drawing helpers remain common. ST commands stay unchanged. The ILI stage/extended modes use the optimized transport and `INTERLACE=1` for stage fields. For the earlier runtime `i` toggle on the standard/cover ILI renderer, set `ILI_LEGACY_FIELDS=1` (also implied by `ILI_INTERLACE=1`). Stage and extended modes cannot use the legacy transport.
