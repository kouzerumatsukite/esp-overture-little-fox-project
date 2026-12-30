# ILI9341 native 320×240 renderer — strip sink (30 December 2026 WITA)

Kouzy wants actual native resolution, not upscaling the existing 128×48 OLED artwork. This PR adds the optional `TFT_NATIVE=1` RGB565 strip sink, not a new movie renderer yet. The old 128×64 logical picture still uses its existing centered integer-scale path unless a native renderer calls the new API.

The sink opens one 320×240 GRAM window, receives consecutive 1–8-row strips and transmits 32 pixels per HSPI transaction. It reuses the current 6144-byte word-only transfer store; one 320×8 RGB565 strip is 5120 bytes. No full-panel buffer, no additional strip storage inside the driver. The caller can reuse its input after submission because the sink has copied it. End counts one picture only after all 240 rows and the final SPI transaction have completed. Legacy submission cancels an incomplete native frame and clears the surrounding panel normally. Audio service remains available in the drain loop.

At 40 MHz SPI, the wire minimum is 30.72 ms for 153600 bytes: at most 32.55 FPS even with zero overhead. This excludes composition, SPI setup and software gaps; actual rates need measurements. The transfer cannot be optimized to the previous 64 KiB picture size if every native pixel changes.

## Next renderer work

1. Keep authored coordinates in their existing space, but transform geometry to a 320×240 target viewport with explicitly chosen aspect/layout. Reserve dialogue space; do not merely enlarge low-resolution art.
2. Decode higher-resolution source art directly into strip-local RGB565 composition. The current hand-authored effects and generic Studio paths assume a full W×H buffer, and two transition caches store previous pictures. Refactor them to clip to the strip and preserve frame-global state once per picture (not once per strip).
3. Reuse the existing 6144-byte render workspace for the caller strip; avoid adding a second 5 KiB DRAM allocation. Transition snapshots need a separate bounded approach, such as replaying frozen scene state, not three native framebuffers. Validate memory/IRAM, CPU, audio and scene equivalence before enabling.
4. Add a native host reference and full-show emulator capture. The present bus test verifies 76800 distinct-position RGB565 pixels through the actual TFT driver's command/data path, one full-screen window, variable strip lengths, caller reuse, invalid submissions and complete-frame accounting. It does not measure native composition speed or physical panel behavior.

PR is stacked on the compiled color prototype. Do not call this a native-resolution movie until the native renderer is integrated.

## Scanline-first composition

The atomic rendering unit is now **one native row**, not eight rows. `engine/scanline.h` provides a 640-byte RGB565 scanline, clipped spans and nearest sampled A4:index4 sprites with channel-correct opacity/light and mirroring. It accesses only aligned words, and has no frame-global mutable state. Draw back to front for each y using immutable frame commands; advance the animation clock and resolve the camera/rig transforms once before y=0. The existing strip sink accepts a single row and can batch up to eight rows if useful. At 40 MHz, one line costs 128 microseconds on the wire before overhead; 240 rows still cost 30.72 ms. The panel window stays open across line submissions.

Host tests compare every pixel against a scalar reference in forward and reverse scan order, with clipped sprites, alpha and scaling, and exercise one-row composition directly through the native TFT bus. This is a foundation, not integration of the Overture's scene graph, high-resolution artwork, effects or transitions. The current movie path remains unchanged. No extra permanent frame RAM allocated by this header; the caller must provide a line (or reuse the existing render workspace).
