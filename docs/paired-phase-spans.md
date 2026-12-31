# Paired ILI phase spans

At exact native 2x stage scale, two adjacent destination pixels refer
to the same source x in two different phase planes. The new row
kernel clips the crop, removes a leading unmatched phase, resolves
two source streams once, and advances both by one texel per pair.
Mirror reverses the stream order and step; a trailing pixel remains
scalar. Mapped and borrowed word storage uses aligned reads; streamed
art retains the phase-specific flash cache. Both opaque colors share
lighting and opacity checks rather than repeating the same tests.

Repeating panoramas now split exact-scale rows into tile spans and
use that same paired kernel. The scaled nearest path walks wrapping
coordinates monotonically, without a per-pixel signed modulo or
generic sampler setup. Bounds, alpha, phase selection,
horizontal crop offsets and vertical parity are unchanged. AA and
bilinear retain the existing generic sampler. No framebuffer or
persistent RAM is added.

Build knobs:
- `ILI_PAIR_SPANS=0`: original scalar branch, including original wrap.
- `ILI_PAIR_SPANS=1`: paired streams (recommended default).
- `ILI_PAIR_SPANS=2`: optional four pairs per two aligned source words,
  with scalar pairs for unaligned streams and exact retry behavior
  after a zero external word. This was slightly slower than mode 1
  in the tested opening.
- `ILI_WRAP_SPANS=0`: isolate the nonrepeating paired sampler.

With the earlier native-word baseline, exact pairs alone were essentially
a tie. The repeating-span specialization is the substantial win.
The 15-second opening window on the same 160 MHz ESPemu model gives
16.11 -> 20.33 fields/s; mean draw time 41.47 -> 30.75 ms. Fields cover
alternating half-height rows, not full spatial pictures.

Run `workshop/test/pair-span-check.sh BUILD/overture` (after building
compiled-color ILI stage). 18,000 synthetic cases exercise crop offsets,
odd starts/ends, mirroring, fractional scale, repeating tiles, varying
alpha/lighting, mapped, borrowed-or-streamed, and uncached source
addresses. Both directions also inject a transient zero-word external
read and expect subsequent retries. All three mode checks match.
Run the existing full-show replay with actual generated assets and
ASan/UBSan for stage, exact extended, and fullscreen modes.
