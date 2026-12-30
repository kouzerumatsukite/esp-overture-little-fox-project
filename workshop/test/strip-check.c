// Use the generated ILI art types and the production planner and rasterizer.
// Link with section GC to isolate them from the soundtrack and full story.
#include <assert.h>
#include "scenes.c"

const Art ground={0};
void demo_poll(void) {}
static uint32_t indices[16];
const uint32_t *flash_window(uint32_t at) {
  assert(at==0x78000);
  return indices;
}
int flash_read(uint32_t from,void *to,uint32_t n) {
  (void)from; (void)to; (void)n;
  assert(0);
  return 1;
}
int main(void) {
  static DemoPixel pixels[W*H];
  static uint8_t storage[2*W*H];
  static uint32_t pal[256];
  const uint32_t bounds[]={0x78000,4<<16,4<<16};
  const Art tile={.frames=1,.w=4,.h=4,.detail=bounds,.detail_palette=pal};
  for (unsigned y=0;y<8;++y) for (unsigned x=0;x<8;++x) {
    unsigned i=8*y+x, phase=2*(y&1)+(x&1);
    unsigned at=16*phase+4*(y/2)+x/2;
    indices[at/4]|=i<<(8*(at&3));
    pal[i]=0xff000000u|i*0x030201u;
  }
  for (int flip=0;flip<2;++flip) {
    FilterImage a={.art=&tile,.w=4,.h=4,.mirror=flip};
    masks=storage;
    commands=(unsigned char *)(pixels+320*STRIP_ROWS);
    available=LIST_BYTES;
    maps=used=batch=rejected=0;
    recording=1;
    demo_background(0x123456);
    // 4 authored dots become 10 output pixels, spanning three strips.
    filtered_image(pixels,&a,2*256,3*256,4*256,4*256,256,256,0,0,W);
    recording=0;
    assert(!rejected);
    for (int first=0;first<120;first+=STRIP_ROWS) {
      demo_strip(pixels,first);
      for (int y=first;y<first+STRIP_ROWS;++y) for (int x=0;x<320;++x) {
        uint32_t expected=0x123456;
        if (x>=5 && x<15 && y>=7 && y<17) {
          int u=((2*x+1)*2-20)/5, v=((2*y+1)*2-30)/5;
          expected=pal[8*v+(flip ? 7-u : u)]&0xffffff;
        }
        assert(pixels[(y-first)*320+x]==expected);
      }
    }
  }
  // Exhausting the list must reject the whole frame before transfer.
  for (unsigned i=0;i<LIST_BYTES/sizeof(Draw)+1;++i) demo_background(i);
  assert(rejected && used<=available);
}
