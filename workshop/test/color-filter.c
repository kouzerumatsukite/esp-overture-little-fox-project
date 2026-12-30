// Compare the filtered accumulator to the nearest paint path at texel centers.
#include <assert.h>
#include "filter.h"
#include "fox_art.h"

int main(void) {
  for (unsigned i = 0; i < 256; ++i) {
    uint32_t texel = (rgb332_to565(i) << 16) | i;
    for (unsigned samples = 1; samples <= 4; samples *= 4) {
      FilterSum s = {0};
      for (unsigned k = 0; k < samples; ++k)
        filter_add(&s, texel, 256, 192, 43);
      assert(filter_finish(s, 0x52, 213, samples) == rgb332_paint(0x52, texel, 192, 43, 213));
    }
  }
  FilterSum s = {0};
  filter_add(&s, 0xf80000f0u, 128, 256, 0);
  filter_add(&s, 0x07e00000u, 128, 256, 0); // transparent green
  assert(filter_finish(s, 3, 256, 1) == rgb332_pack(127, 0, 128));
  // Packed palette artwork must write RGB332 bytes, never uint16_t pixels.
  const uint32_t packed[] = {1};
  const fox_u16 palette[] = {0, 0xf800};
  const FoxArt art = {.pixels=packed, .palette=palette};
  const FoxPic pic = {0,1,1,0,0};
  uint8_t pixels[8*8+1] = {0};
  pixels[64] = 0xa5;
  FoxPen_ pen = {&art,pixels,8,0,8};
  const int64_t matrix[] = {65536,0,0,65536,4*65536+32768,4*65536};
  fox_blit_(&pen,&pic,matrix,255,0,0);
  assert(pixels[36] == rgb332_pack(95,0,0) && pixels[37] == pixels[36]);
  assert(pixels[64] == 0xa5);
  return 0;
}
