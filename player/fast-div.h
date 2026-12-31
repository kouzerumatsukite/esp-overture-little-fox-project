#pragma once
#include <stdint.h>
// Bounded, exact quotients used in the ESP8266 renderer and DMA path.
// No 64-bit multiply, ROM division, table, or extra RAM is required.
static inline uint32_t div255_u16(uint32_t n) {
  // Valid for 0..65534, including all RGB8 products.
  n += 1;
  return (n + (n >> 8)) >> 8;
}
static inline int32_t blend8_step(int32_t delta, unsigned alpha) {
  // |delta| <= 255; alpha <= 255*256. C divides signed values toward zero.
  int32_t n=delta*(int32_t)alpha;
  uint32_t m=(uint32_t)(n<0?-n:n)>>8;
  int32_t q=(int32_t)div255_u16(m);
  return n<0?-q:q;
}
static inline unsigned ring_band(unsigned distance,unsigned r) {
  // Only four nonzero ring bands, then completely transparent.
  const unsigned r2=r+r;
  return distance>=r2+r2?4u:(unsigned)((distance>=r)+(distance>=r2)+(distance>=r2+r));
}
static inline unsigned dma_descriptor_index12(unsigned delta) {
  // Eight 12-byte descriptors, delta < 96. Includes nonaligned addresses.
  return (delta*43u)>>9;
}
static inline unsigned pan_fraction(unsigned near) {
  // near is clamped to 0..127 by the macro player. 256 = 2*127+2.
  return 2u*near+(near>=64u)+(near==127u);
}
static inline int32_t div3_signed(int32_t n) {
  uint32_t m=n<0?0u-(uint32_t)n:(uint32_t)n;
  uint32_t q=m<=65535u?(m*43691u)>>17:m/3u;
  return n<0?-(int32_t)q:(int32_t)q;
}


// A positive divisor (1..INT32_MAX). Do not cast negative coordinates
// straight to unsigned: 2^32 is not a multiple of most tile widths.
// Unsigned subtraction also handles INT32_MIN without an overflow.
static inline uint32_t abs_word(int32_t n) {
  uint32_t u=(uint32_t)n;
  return n<0 ? 0u-u : u;
}
static inline int32_t rem_signed_word(int32_t n,uint32_t d) {
  const uint32_t r=abs_word(n)%d;
  return n<0 ? -(int32_t)r : (int32_t)r;
}
static inline uint32_t wrap_signed_word(int32_t n,uint32_t d) {
  const uint32_t r=abs_word(n)%d;
  return n<0 && r ? d-r : r;
}
static inline int32_t floor_div_word(int32_t n,uint32_t d) {
  const uint32_t m=abs_word(n),q=m/d;
  // For a negative input subtract one in range rather than converting
  // an unsigned 0x80000000 to signed (implementation-defined).
  return n<0 ? -1-(int32_t)(q-(m-q*d==0)) : (int32_t)q;
}
