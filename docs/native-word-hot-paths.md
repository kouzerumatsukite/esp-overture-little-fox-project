# Native-word hot path pass (LX106)

This is an additive optimization after the exact integer-division pass.
The portable movie/Studio asset format, song bytes, packed palette indices,
and framebuffer dimensions are unchanged.

- Firmware sine LUT: 1024 sign-extended 32-bit words in flash, generated
  from the unchanged packed source. One aligned load, no variable halfword
  extraction/sign extension. Costs 2048 additional table bytes, zero DRAM.
- Effect maps: clear aligned maps 32 bits at a time, polling at bounded
  512-byte blocks. Mist overwrites its whole map, so it skips the clear
  and packs four bounded samples per word store. Unaligned test buffers
  retain the scalar path.
- Ground transforms: keep transient x/height vectors as native signed words
  instead of narrowing and re-extending them on every row. This uses
  640 additional bytes of active stack, not persistent memory.
- Packed RGB888: process the red/blue lanes in parallel in a 32-bit word;
  preserve saturation and signed truncation when mixing. Panel RGB565
  stays a 32-bit register until its two pixels are packed for SPI.
- AA/bilinear: split the potentially 34-bit opacity product at bit 16.
  Both partial products fit in 32 bits, and their shifted sum is exact.
  Preserve signed truncation with the bounded /255 helper.

Run `workshop/test/memory-hot-check.sh`. The word-color test exhausts
all 256×256×257 byte-pair blend cases and checks 1M mixed-color and
1M full-range filter cases against scalar/64-bit references. Compare
full-show native replay frame and pre-encoder audio hashes with the
previous commit. Generated movie JSON and music stay identical.

Do not remove meaningful masks (packed color channels, byte indices,
oscillator phase, SPI wire fields) or expand the large persistent
tracker/sync structures just to avoid byte accesses. Some camera and
song-clock setup calculations still use 64-bit values to preserve range;
the per-pixel default and RGBA filter arithmetic use native word math.
ESPemu timings are modeled rather than physical board measurements.
