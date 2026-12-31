# Integer hot-path pass

The LX106 firmware contains no floating arithmetic. Caller-PC tracing of
`__divsi3` and `__udivsi3` showed that a large fraction of divisions
came from the ripple effect, the DMA poll, color compositing, and voice pan.

* Ripple: `abs(distance²-r²)/r` only produces visible bands 0–3.
  Test against r, 2r, 3r, 4r instead. Clip to the existing outer annulus's
  bounding square and update x² using its first difference; keep the
  audio poll per authored row. The age range is 0–1500 ms.
* DMA: delta is less than 8 × 12 = 96 on LX106. `delta*43 >> 9`
  exactly equals floor(delta/12) over that entire range. Other
  descriptor layouts keep the original quotient.
* Stereo pan fraction: for near in 0–127, `near*256/127` equals
  `2*near + (near>=64) + (near==127)`.
* RGB8 products fit the 0–65534 domain of the add-and-shift /255.
  Alpha blends first shift the magnitude by eight, then divide by 255;
  restore sign to preserve C's truncation towards zero. No approximate
  color arithmetic is introduced. The ST camera's signed /3 uses an
  exact bounded reciprocal with a general fallback.

No persistent RAM or lookup tables are added. Run
`workshop/test/memory-hot-check.sh` for the exhaustive bounded arithmetic
checks, Bayer check, and PDM differential comparison. The full-show
native replay now prints a pre-encoder audio hash as well as the frame
checksum. Compare these against the previous tree, including filter
and interlace checks. ESPemu timings are model estimates, not silicon
measurements.
