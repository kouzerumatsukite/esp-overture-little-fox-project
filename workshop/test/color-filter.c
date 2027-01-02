// Compare the filtered accumulator to the nearest paint path at texel centers.
#include <assert.h>
#include "filter.h"
#include "fox_art.h"

int main(void) {
#if ST_PALETTE == 2
  uint32_t a2_colors[64];
  for (unsigned i=0; i<64; ++i) a2_colors[i]=i*0x010101u;
  for (unsigned c=0; c<256; ++c) {
    unsigned alpha=(c>>6)*85, color=a2_colors[c&63];
    uint32_t texel=a2i6_texel(c,a2_colors);
    assert(texel==(alpha ? (alpha<<24)|color : 0));
    assert(rgb888_paint(0,texel,256,0,256)==((c&63)*alpha/255)*0x010101u);
  }
#endif
#if ST_RGBA || ST_PALETTE
  for (unsigned alpha=0; alpha<256; ++alpha) {
    uint32_t c=(alpha<<24) | 0xff0000;
    assert(rgb888_paint(0xff,c,256,0,256)==((alpha<<16)|(255-alpha)));
    for (unsigned samples=1; samples<=4; samples*=4) {
      FilterSum sum={0};
      for (unsigned k=0; k<samples; ++k) filter_add(&sum,c,256,256,0);
      assert(filter_finish(sum,0xff,256,samples)==rgb888_paint(0xff,c,256,0,256));
      assert(filter_finish(sum,0x123456,213,samples)==rgb888_paint(0x123456,c,256,0,213));
    }
  }
  assert(rgb888_paint(0,0xff010203u,256,0,256)==0x010203);
  FilterSum mix={0};
  filter_add(&mix,0xffff0000,128,256,0);
  filter_add(&mix,0x0000ff00,128,256,0);
  assert(filter_finish(mix,255,256,1)==rgb888_pack(127,0,128));
#else
  for (unsigned i = 0; i < 65536; ++i) {
    uint32_t texel = (i << 16) | (i & 255u);
    assert(rgb888_to565(rgb565_to888(i)) == i);
    assert(rgb888_paint(0, (i << 16) | 0xf0, 256, 0, 256) == rgb565_to888(i));
    for (unsigned samples = 1; samples <= 4; samples *= 4) {
      FilterSum s = {0};
      for (unsigned k = 0; k < samples; ++k)
        filter_add(&s, texel, 256, 192, 43);
      assert(filter_finish(s, 0x123456, 213, samples) == rgb888_paint(0x123456, texel, 192, 43, 213));
    }
  }
  FilterSum s = {0};
  filter_add(&s, 0xf80000f0u, 128, 256, 0);
  filter_add(&s, 0x07e00000u, 128, 256, 0); // transparent green
  assert(filter_finish(s, 255, 256, 1) == rgb888_pack(127, 0, 128));
#endif
  // Packed palette artwork must write one RGB888 word per pixel.
  const uint32_t packed[] = {1};
  const fox_u16 palette[] = {0, 0xf800};
  const FoxArt art = {.pixels=packed, .palette=palette};
  const FoxPic pic = {0,1,1,0,0};
  uint32_t pixels[8*8+1] = {0};
  pixels[64] = 0xa5;
  FoxPen_ pen = {&art,pixels,8,0,8,1,1};
  const int64_t matrix[] = {65536,0,0,65536,4*65536+32768,4*65536};
  fox_blit_(&pen,&pic,matrix,255,0,0);
  assert(pixels[36] == rgb888_pack(95,0,0) && pixels[37] == pixels[36]);
  assert(pixels[64] == 0xa5);
  const FoxArt gray = {.pixels=packed};
  pen.a = &gray;
  FoxFilter_ tap = {0};
  fox_tap_(&pen,&pic,0,0,&tap,0,0,256);
  assert(tap.r == 256 && tap.g == 256 && tap.b == 256);
  assert(rgb888_add(0x010203, 1) == 0x020304);
  return 0;
}
