# Unsigned remainders and field-row indexing

The LX106 compiler links a substantial signed remainder routine when
coordinates are written with signed C `%`. Most code needs a positive
divisor. Keep the semantics distinct:

- Proven nonnegative input: use an unsigned remainder directly.
- Signed C remainder: reduce the unsigned magnitude, then restore sign
  (`-1 % 88` is -1). Used for centered motion and authored hill phases.
- Normalized wrapping: reduce the unsigned magnitude and use width-r
  for a negative nonzero remainder (`wrap(-1,88)` is 87). Used for
  repeated scenery and angles. Do not just cast a negative coordinate
  to unsigned; 2^32 is not a multiple of an arbitrary tile width.
- Floor division for the extended camera also uses a native unsigned
  quotient with exact remainder correction. INT32_MIN stays defined.

ILI progressive or alternate fields use only row steps 1 and 2:
align rows using a bit mask and index them by a shift. The points
renderer steps directly over the selected rows instead of doing
modulo in the per-pixel loop.

Both target ELFs, ILI extended and legacy OLED now have no linked
`__modsi3` or `__moddi3`. Existing unsigned ROM math remains allowed;
there is no approximation. No changes to song bytes, artwork, or
persistent RAM. Run `workshop/test/memory-hot-check.sh` for
signed/normalized wrap, floor, extremes and field parity regression.
