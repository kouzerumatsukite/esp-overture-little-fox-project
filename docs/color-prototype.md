# C1/C2 compiled-color prototype — 30 December 2026 WITA

This branch builds a real color version of the compiled Overture using `COLOR_ART=1 TFT=st7735 ./build.sh` (or ili9341). ST7735 uses a 128×48 RGB332 canvas. The ILI9341 build uses four sample planes as described below. Original Studio WebP color is downsampled premultiplied, while existing PNG alpha and dimensions are kept; deterministic A4:index4 palettes add 32 bytes per asset group (alternate palette where available for CutieDot). Missing or dimension-mismatched high-res art explicitly falls back and is listed in color-assets.json. Dialogue art retains its grayscale nibble semantics. Scalar effects and transitions operate channel-wise; generic Studio packed scenes use their existing color palette path with RGB332 composition. Color film lighting is a first approximation, not pixel-exact Studio full art. Quantization at every composition step may cause banding, and the 16-color asset palette and RGB332 canvas are intentional initial quality constraints.

`PC=1 COLOR_ART=1 ./build.sh` produces build/color/overture/host; PLANES=0 writes 6144 RGB332 bytes plus 256 dialogue bytes per frame. Device binaries are in build/color for ST7735 and build/double for ILI9341. The default build is untouched.

## Runtime controls

Build with `COLOR_ART=1 TFT=ili9341 ./build.sh` or substitute `st7735`. Both boot with speaker output and nearest sampling. After startup, hold FLASH for at least 0.8 seconds and release to select USB serial. Wait for the prompt on UART0 at 115200 8N1. Holding FLASH during reset selects the ROM bootloader instead. GPIO3 is shared with I2S, so the speaker goes silent in control mode. Use an isolated or series-resistor USB adapter and avoid driving GPIO3 while the speaker output is active. Disable terminal DTR/RTS auto-reset if needed.

| Key | Action |
|---|---|
| `a` | Toggle 2×2 artwork antialiasing |
| `b` | Toggle coverage-weighted bilinear artwork sampling |
| `n` | Restore nearest sampling |
| `p` | Pause or resume the audio-led timeline |
| `r` | Restart and resume |
| `?` | Report the current settings |

No newline is needed. Changes apply between frames, which may take several seconds at maximum quality. Hold and release FLASH again to return to the speaker and resume with the chosen filters. Reset restores the build defaults. CI exercises both real pin modes in espemu without lax UART routing.

## Double artwork on ILI9341

The compiled color build writes a 320×240 RGB565 panel window. Each frozen timestamp is rendered four times at different sample centers into 128×48 RGB332 planes. This produces a 256×96 scene, fitted to 320×120 to retain the authored 2:1 aspect ratio. Text, status and margins use the remaining rows. The 458 cropped frame entries use original Studio sources at twice the small dimensions, with shared palettes and four-bit storage for opaque crops. Dialogue, procedural effects and missing-source artwork such as curtains still use legacy detail. Transitions recompute both scenes per phase. The trade-off is substantial CPU cost. Use `ILI_DOUBLE=0` for the earlier single-plane color build in build/color.

**Flash warning.** The double image is for a dedicated 4 MiB device. Flashing at offset zero replaces any data in the image range, including overlapping filesystem or TLFS data. Back up existing flash first. This compiled build has no filesystem and cannot be combined with MOVIE=1. Code and standard artwork occupy the first mapped MiB. The 2× bank starts at 0x100000, with a 512-byte aligned read cache. The build rejects images extending beyond 0x3f8000.

On the tested Xtensa build the bank used 2,399,104 bytes and the complete image used 3,447,680 bytes. The OLED build's linked art.o contribution (sum of mapped sections in demo.map) was 561,580 bytes. Adding that as a conservative separate payload leaves 152,276 bytes before the last 32 KiB. This estimates storage only. The image does not embed an OLED player or select controllers at runtime.

## Recording the TFTs

The **Compiled true-color movie prototype** workflow applies a capture hook to its pinned espemu checkout only. It records the emulated panel at 30 samples per guest second, including repeated frames and partial transfers. Download the silent MP4 and UART trace from each color-prototype artifact. Pull requests capture 24 seconds. Select **full_show** on manual dispatch for 182 seconds. Video scaling uses nearest neighbors for inspection.

The TFT monitor defaults on for compiled color. Set `TFT_MONITOR=0` to hide it or `TFT_MONITOR=1` to enable it on a standard TFT build. The display needs eight logical rows of free top margin. About every 2.75 seconds, FPS reports submitted pictures per second, DRAW counts rendering CPU cycles excluding nested sound and panel work, and TFT counts polling, copying, blocked submission and monitor service as a percentage of elapsed cycles. These are elapsed CPU shares, including waits. They do not measure SPI utilization. UART also reports sound and gaps. Heavy filtering can reduce playback to a few frames per second. The monitor is part of the firmware, so it also appears in captures.
