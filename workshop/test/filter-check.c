// Tests real movie sampler (cropped and packed source pixels) and standalone
// export sampler. Link with -ffunction-sections -Wl,--gc-sections to discard
// the rest of scenes.c and its generated asset references.
#include <stdio.h>
#include <string.h>
#include <assert.h>
#include "../../overture/scenes.c"
#include "fox_art.h"
void demo_poll(void) {}
static const uint32_t dots[] = {0x000000FFu};
static const uint32_t bounds[] = {0, 1u<<16, 1u<<16};
static const Art art = {dots,bounds,1,1,1};
int main(void) {
  uint8_t px[W*H] = {0};
  FilterImage in={.art=&art,.w=1,.h=1};
  for (int i=0;i<4;i++) in.tag[i]=-1;
  FilterSum sum={0,0};
  filtered_sample(&in,&sum,0,32768,256,0,FILTER_LINEAR);
  // White half coverage over dark luma, no dark fringe from absent texels.
  assert(sum.coverage==15u*128u && sum.light==255u*sum.coverage);
  assert(filter_finish(sum,0,256,1)==127 && filter_finish(sum,255,256,1)==255);
  assert(filter_finish(sum,0,128,1)==63);
  assert(sampled_dot(&in,-1,0)==0 && sampled_dot(&in,1,0)==0 && sampled_dot(&in,0,1)==0);
  // At x=4.5 a one-pixel white sprite straddles two destination dots.
  // AA-only and bilinear-only each cover half of them, combined filtering
  // softens both axes (3/8 at the center of the row).
  if (FILTER_DEFAULT) {
    filtered_image(px,&in,4*256+128,4*256,256,256,256,256,0,0,W);
    const int want=AA && BILINEAR?95:127;
    assert(px[4*W+4]==want && px[4*W+5]==want);
    assert(px[4*W+3]==0 && px[4*W+6]==0);
    // Unit aligned opaque art stays on the fast nearest path.
    assert(!filtered_transform(4*256,4*256,256,256,1,1));
    assert(filtered_transform(4*256+128,4*256,256,256,1,1));
  }
  {
    // Packed export's grayscale one-pixel image, displaced by half a pixel.
    const uint32_t packed[]={255u};
    const FoxPic p={0,1,1,0,0};
    const FoxArt a={.pixels=packed};
    FoxPen_ pen={.a=&a,.to=px,.w=W,.top=0,.rows=H};
    const int64_t m[]={65536,0,0,65536,4*65536+32768,4*65536};
    memset(px,0,sizeof px);
    fox_blit_(&pen,&p,m,255,0,0);
    if (FILTER_DEFAULT) {
      const int want=AA && BILINEAR?95:127;
      assert(px[4*W+4]==want && px[4*W+5]==want);
    } else assert(px[4*W+4]==255 && px[4*W+5]==0);
  }
  printf("sampling mode %u: coverage, opacity, transparent edges, packed sprites OK\n",(unsigned)FILTER_DEFAULT);
  return 0;
}
