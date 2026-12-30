// Use the generated ILI art types and the production planner and rasterizer.
// Link with section GC to isolate them from the soundtrack and full story.
#include <assert.h>
#include "scenes.c"

int strip_field=-1;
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
    commands=(unsigned char *)(pixels+320*STRIP_STORAGE_ROWS);
    available=LIST_BYTES;
    maps=used=batch=rejected=0;
    recording=1;
    demo_background(0x123456);
    // 4 authored dots become 10 output pixels, spanning three strips.
#if ILI_FULLSCREEN
    filtered_image(pixels,&a,(ILI_VIEW_X+2)*256,3*256,4*256,4*256,256,256,0,0,W);
#else
    filtered_image(pixels,&a,2*256,3*256,4*256,4*256,256,256,0,0,W);
#endif
    recording=0;
    assert(!rejected);
    for (strip_field=-1;strip_field<=1;++strip_field) {
      for (int first=0;first<STRIP_HEIGHT;first+=strip_span()) {
        demo_strip(pixels,first);
        for (int j=0;j<strip_count(first);++j) for (int x=0;x<320;++x) {
          int y=strip_first(first)+(j<<(strip_field>=0));
          uint32_t expected=0x123456;
#if ILI_FULLSCREEN
          if (x>=10 && x<30 && y>=15 && y<35) {
            int u=((2*x+1)-20)/5, v=((2*y+1)-30)/5;
#else
          if (x>=5 && x<15 && y>=7 && y<17) {
            int u=((2*x+1)*2-20)/5, v=((2*y+1)*2-30)/5;
#endif
            expected=pal[8*v+(flip ? 7-u : u)]&0xffffff;
          }
          assert(pixels[j*320+x]==expected);
        }
      }
    }
    strip_field=-1;
  }
#if ILI_FULLSCREEN
  // A two-color transition plus an overlay is completely native, and
  // must not let the second plan overwrite the saved first scene.
  reset_recording(); saved_kind=rejected=0;
  demo_background(0x000000);
  assert(save_transition_plan(BLEND,128));
  demo_background(0xffffff);new_end=used;
  demo_box(ILI_VIEW_X+2,3,ILI_VIEW_X+6,7,0xff0000);
  for(int y=0;y<STRIP_HEIGHT;y+=STRIP_ROWS){
    demo_strip(pixels,y);
    for(int j=0;j<STRIP_ROWS;++j)for(int x=0;x<320;++x){
      uint32_t expected=x>=10&&x<30&&y+j>=15&&y+j<35 ? 0xff0000 : 0x7f7f7f;
      assert(pixels[j*320+x]==expected);
    }
  }
  saved_kind=0;
#endif
  // Exhausting the list must reject the whole frame before transfer.
  for (unsigned i=0;i<LIST_BYTES/sizeof(Draw)+1;++i) demo_background(i);
  assert(rejected && used<=available);
}
