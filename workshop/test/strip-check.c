#include "renderer-choice.h"
// Use the generated ILI art types and the production planner and rasterizer.
// Link with section GC to isolate them from the soundtrack and full story.
#include <assert.h>
#if TLFS_FIELD_RENDERER
#include "scenes.c"

int strip_field=-1;
const Art ground={0};
#else
#include <string.h>
#include "scenes.c"

const Art ground={0};
#if ILI_EXTENDED
const Art sky_night={0},dusk_sky={0},hills_day={0};
#endif
#endif
void demo_poll(void) {}
static uint32_t indices[16];
const uint32_t *flash_window(uint32_t at) {
  assert(at==0x78000);
  return indices;
}
int flash_read(uint32_t from,void *to,uint32_t n) {
#if TLFS_FIELD_RENDERER
  (void)from; (void)to; (void)n;
  assert(0);
  return 1;
#else
  // One deliberately unmapped crop, four phases in one aligned cache line.
  assert(from==0x180000 && n==ART_CACHE_BYTES);
  memset(to,0,n);memcpy(to,indices,sizeof indices);
  return 0;
#endif
}
int main(void) {
  static DemoPixel pixels[W*H];
  static uint8_t storage[2*W*H];
  static uint32_t pal[256];
#if TLFS_FIELD_RENDERER
  const uint32_t bounds[]={0x78000,4<<16,4<<16};
#else
  uint32_t bounds[]={0x78000,4<<16,4<<16};
#endif
  const Art tile={.frames=1,.w=4,.h=4,.detail=bounds,.detail_palette=pal};
  for (unsigned y=0;y<8;++y) for (unsigned x=0;x<8;++x) {
    unsigned i=8*y+x, phase=2*(y&1)+(x&1);
    unsigned at=16*phase+4*(y/2)+x/2;
    indices[at/4]|=i<<(8*(at&3));
    pal[i]=0xff000000u|i*0x030201u;
  }
#if TLFS_FIELD_RENDERER
#else
  for(int external=0;external<2;++external) {
    bounds[0]=external?0x180000:0x78000;
    // Do not borrow the transition arena: force the external flash row path.
    transition_active=external;
#endif
  for (int flip=0;flip<2;++flip) {
    FilterImage a={.art=&tile,.w=4,.h=4,.mirror=flip};
    masks=storage;
    commands=(unsigned char *)(pixels+320*STRIP_STORAGE_ROWS);
    available=LIST_BYTES;
    maps=used=batch=rejected=0;
    recording=1;
    demo_background(0x123456);
    // 4 authored dots become 10 output pixels, spanning three strips.
#if TLFS_FIELD_RENDERER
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
#else
#if ILI_FULLSCREEN && !ILI_EXACT
    filtered_image(pixels,&a,(ILI_VIEW_X+2)*256,3*256,4*256,4*256,256,256,0,0,W);
#else
    filtered_image(pixels,&a,2*256,3*256,4*256,4*256,256,256,0,0,W);
#endif
    recording=0;
    assert(!rejected);
    for (int first=0;first<STRIP_HEIGHT;first+=STRIP_ROWS) {
      demo_strip(pixels,first);
      for (int y=first;y<first+STRIP_ROWS;++y) for (int x=0;x<STRIP_WIDTH;++x) {
        uint32_t expected=0x123456;
#if ILI_STAGE
        if(x>=4&&x<12&&y>=6&&y<14){int u=x-4,v=y-6;
#elif ILI_EXTENDED
        if(x>=36&&x<44&&y>=78&&y<86){int u=x-36,v=y-78;
#elif ILI_FULLSCREEN
        if (x>=10 && x<30 && y>=15 && y<35) {
          int u=((2*x+1)-20)/5, v=((2*y+1)-30)/5;
#else
        if (x>=5 && x<15 && y>=7 && y<17) {
          int u=((2*x+1)*2-20)/5, v=((2*y+1)*2-30)/5;
#endif
          expected=pal[8*v+(flip ? 7-u : u)]&0xffffff;
        }
        assert(pixels[(y-first)*STRIP_WIDTH+x]==expected);
      }
    }
  }
  }
  transition_active=0;
#if ILI_FULLSCREEN
  // A two-color transition plus an overlay is completely native, and
  // must not let the second plan overwrite the saved first scene.
  reset_recording(); saved_kind=rejected=0;
  demo_background(0x000000);
  assert(save_transition_plan(BLEND,128));
  demo_background(0xffffff);new_end=used;
#if ILI_EXACT
  demo_box(2,3,6,7,0xff0000);
#else
  demo_box(ILI_VIEW_X+2,3,ILI_VIEW_X+6,7,0xff0000);
#endif
  for(int y=0;y<STRIP_HEIGHT;y+=STRIP_ROWS){
    demo_strip(pixels,y);
    for(int j=0;j<STRIP_ROWS;++j)for(int x=0;x<STRIP_WIDTH;++x){
#if ILI_STAGE
      uint32_t expected=x>=4&&x<12&&y+j>=6&&y+j<14?0xff0000:0x7f7f7f;
#elif ILI_EXTENDED
      uint32_t expected=x>=36&&x<44&&y+j>=78&&y+j<86?0xff0000:0x7f7f7f;
#else
      uint32_t expected=x>=10&&x<30&&y+j>=15&&y+j<35 ? 0xff0000 : 0x7f7f7f;
#endif
      assert(pixels[j*STRIP_WIDTH+x]==expected);
    }
  }
  saved_kind=0;
#endif
#endif
  // Exhausting the list must reject the whole frame before transfer.
  for (unsigned i=0;i<LIST_BYTES/sizeof(Draw)+1;++i) demo_background(i);
  assert(rejected && used<=available);
}
