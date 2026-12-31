#include "renderer-choice.h"
// Exercise actual TFT command/pixel path with asymmetric true-color content.
// Host bus model verifies logical coordinates, not a particular glass mounting.
#include <assert.h>
#include <stdio.h>
#include <stdint.h>
#include "tft.h"
#include "color332.h"
volatile uint32_t test_registers[0x1000/4];
uint32_t cycles(void){static uint32_t c;return c+=997u;}
void demo_poll(void){tft_poll();}
#if TFT == TFT_ST7735
enum {PW=160,PH=128,S=1};
#else
enum {PW=320,PH=240,S=2};
#endif
static uint16_t screen[PH][PW];
static uint32_t cmd,got,param[4],xs,xe,ys,ye,x,y,half,hi;
#if TLFS_FIELD_RENDERER
static unsigned pixel_writes,windows,columns;
void tft_wire(const uint8_t *b,uint32_t n,uint32_t data){
  if(!data){cmd=b[0];if(cmd==0x2a)++columns;got=half=0;if(cmd==0x2c){x=xs;y=ys;++windows;}return;}
#else
static unsigned pixel_writes,windows;
void tft_wire(const uint8_t *b,uint32_t n,uint32_t data){
  if(!data){cmd=b[0];got=half=0;if(cmd==0x2c){x=xs;y=ys;++windows;}return;}
#endif
  for(uint32_t i=0;i<n;++i){
    if(cmd==0x2a||cmd==0x2b){
      assert(got<4);param[got++]=b[i];
      if(got==4){uint32_t a=param[0]<<8|param[1],z=param[2]<<8|param[3];if(cmd==0x2a){xs=a;xe=z;}else{ys=a;ye=z;}}
    }else if(cmd==0x2c){
      if(!half){hi=b[i];half=1;continue;}
      half=0;assert(x<PW&&y<PH);++pixel_writes;screen[y][x]=(uint16_t)(hi<<8|b[i]);
      if(++x>xe){x=xs;if(++y>ye)y=ys;}
    }
  }
}
#if TLFS_FIELD_RENDERER
#if COLOR_ART
#include "color888.h"
static void check_quantization(void) {
  // Exercise all red/blue combinations and every green value at each bias.
  for (unsigned mode=0;mode<=16;++mode) {
    unsigned bias=mode==16 ? 127 : 247-16*mode;
    for (unsigned r=0;r<256;++r) for (unsigned b=0;b<256;++b) {
      unsigned g=r^b, c=(r<<16)|(g<<8)|b;
      unsigned expected=((r*31+bias)/255<<11)|((g*63+bias)/255<<5)|((b*31+bias)/255);
      assert(rgb888_quantize565(c,bias)==expected);
    }
  }
}
#if SCENE_STRIPS
static void check_pending(uint32_t *px,unsigned count,int last) {
  assert(!!tft_busy()==!last);
  if (last) return;
  // The producer may immediately repaint the entire source strip.
  for (unsigned i=0;i<count;++i) px[i]=0xdeadbeef;
  unsigned start=pixel_writes;
  test_registers[0x100/4]|=1u<<18;
  tft_poll();
  assert(pixel_writes==start && tft_busy());
  test_registers[0x100/4]&=~(1u<<18);
  tft_poll();
  assert(pixel_writes==start+32);
}
#endif
static unsigned pattern(unsigned x, unsigned y) {
  return ((x*137+y*239)*9871u)&0xffffff;
}
static void check_picture(unsigned before, int native) {
  (void)native;
  static uint32_t px[W*H], rows[16][4];
#if DOUBLE_ART
  if (native) {
#if ILI_FULLSCREEN
    unsigned before_pixels=pixel_writes,before_windows=windows;
#endif
    for (unsigned first=0; first<STRIP_HEIGHT; first+=STRIP_ROWS) {
      for (unsigned y=0; y<STRIP_ROWS; ++y) for (unsigned x=0; x<320; ++x)
        px[y*320+x]=pattern(x,first+y);
      tft_strip(px,rows,first);
      check_pending(px,320*STRIP_ROWS,first+strip_span()>=STRIP_HEIGHT);
      assert(tft_shown==before+(first+STRIP_ROWS==STRIP_HEIGHT));
    }
#if ILI_FULLSCREEN
    assert(pixel_writes-before_pixels==320u*240u && windows-before_windows==1);
#endif
  } else for (unsigned v=0; v<2; ++v) {
    for (unsigned u=0; u<2; ++u) {
      for (unsigned y=0; y<H; ++y) for (unsigned x=0; x<W; ++x)
        px[y*W+x]=pattern(2*x+u,2*y+v);
      if (!u) tft_save_phase(px,v);
      else tft_show_double(px,rows,v);
    }
    assert(tft_shown==before+v);
  }
#else
  for (unsigned y=0; y<H; ++y) for (unsigned x=0; x<W; ++x)
    px[y*W+x]=pattern(x,y);
  tft_show_rgb888(px,rows);
  while (tft_busy()) tft_poll();
#endif
  assert(tft_shown==before+1);
  for (unsigned y=0; y<PH; ++y) for (unsigned x=0; x<PW; ++x) {
    unsigned c=0,u=0,v=0;
#if DOUBLE_ART
#if ILI_FULLSCREEN
    u=native ? x : 2*ILI_VIEW_X+(2*x+1)/5;
    v=native ? y : (2*y+1)/5;
    c=pattern(u,v);
#else
    if (y>=80 && y<200) { u=native ? x : (2*x+1)*256/640; v=native ? y-80 : (2*(y-80)+1)*96/240; c=pattern(u,v); }
#endif
#else
    if (x>=16 && x<144 && y>=48 && y<96) { u=x-16; v=y-48; c=pattern(u,v); }
#endif
    // Construct Bayer ranks recursively from the 2x2 matrix.
    const unsigned b2[2][2]={{0,2},{3,1}};
    unsigned rank=4*b2[v&1][u&1]+b2[(v>>1)&1][(u>>1)&1];
    double bias=tft_dither ? 1.-(rank+.5)/16 : .5;
    unsigned r=(c>>16)*31./255+bias,g=((c>>8)&255)*63./255+bias,b=(c&255)*31./255+bias;
    assert(screen[y][x]==((r<<11)|(g<<5)|b));
  }
}
#if ST_STRIPS
static void check_compact_pixels(void) {
  static uint32_t px[STRIP_WORDS],rows[16][4];
  for(unsigned dither=0;dither<2;++dither) {
    tft_dither=dither;
    tft_st_begin(0,1,rows);
    unsigned start=pixel_writes,cols=columns;
    for(unsigned first=0;first<48;first+=8) {
      for(unsigned y=0;y<8;++y)for(unsigned x=0;x<W;++x)
        px[y*W+x]=pattern(x,first+y);
      tft_st_strip(px,rows,first,0);
      check_pending(px,ST_COMPACT_WORDS,first+8==48);
    }
    assert(pixel_writes-start==W*H && columns-cols==1);
    for(unsigned y=0;y<H;++y)for(unsigned x=0;x<W;++x) {
      const unsigned rgb=pattern(x,y);
      const uint16_t expect=dither?rgb888_bayer565(rgb,x,y):rgb888_to565(rgb);
      assert(screen[48+y][16+x]==expect);
    }
  }
  tft_dither=0;
}
static void check_classic(void) {
  static uint32_t px[W*H],rows[16][4];
  const unsigned before=tft_shown, updates=tft_updates;
  // Enter from fullscreen and immediately reuse the source canvas.
  assert(st_full);
  for (int i=0;i<W*H;++i) px[i]=0xff0000;
  rows[0][0]=1u<<31;
  tft_st_classic(px,rows);
  assert(tft_busy() && !st_full && strip_field<0);
  for (int i=0;i<W*H;++i) px[i]=0x00ff00;
  rows[0][0]=0;
  while (tft_busy()) tft_poll();
  assert(screen[32][16] && !screen[0][0] && !screen[127][159]);
  assert(screen[48][16]==0xf800 && screen[95][143]==0xf800);
  // A steady-state classic transfer owns exactly one 128x64 window.
  unsigned start=pixel_writes, windows_before=windows;
  tft_st_classic(px,rows);
  assert(tft_busy());
  while (tft_busy()) tft_poll();
  assert(windows==windows_before+1 && pixel_writes-start==128*64);
  assert(!screen[32][16] && screen[48][16]==0x07e0);
  // Going back to strips must drain the final canvas before reusing masks.
  tft_st_classic(px,rows);
  assert(tft_busy());
  tft_st_begin(6,0,rows);
  assert(!tft_busy() && strip_field<0);
  assert(tft_shown==before+3 && tft_updates==updates+3);
}
static void check_fields(unsigned full) {
  static uint32_t px[STRIP_WORDS],rows[16][4];
  const unsigned w=full?160:128,h=full?128:48,left=full?0:16,base=full?0:48;
  for (int pass=0;pass<5;++pass) {
    unsigned before=tft_shown;
    int parity=pass==1?0:pass==2?1:-1;
    tft_st_begin(full|(pass==4?0:2),pass==3,rows);
    assert(strip_field==parity);
    unsigned start=pixel_writes,cols=columns;
    for (unsigned first=0;first<h;first+=strip_span()) {
      for (unsigned i=0;i<w*STRIP_ROWS;++i) px[i]=pass==1?0xff0000:pass==2?0x00ff00:0x0000ff;
      tft_st_strip(px,rows,first,0);
      check_pending(px,(!full && ST_BATCH_STRIPS && parity<0)?ST_COMPACT_WORDS:w*STRIP_ROWS,first+strip_span()>=h);
    }
    assert(columns-cols==1);
    assert(pixel_writes-start==w*h/(parity<0?1:2));
    assert(tft_shown==before+(parity!=0));
    for (unsigned y=0;y<h;++y) for (unsigned x=0;x<w;++x) {
      uint16_t expected=0x001f;
      if (parity>=0 && !(y&1)) expected=0xf800;
      if (parity==1 && (y&1)) expected=0x07e0;
      assert(screen[base+y][left+x]==expected);
    }
  }
}
#endif
#if DOUBLE_ART
static void check_ili_fields(void) {
  static uint32_t px[320*STRIP_ROWS],rows[16][4];
  const unsigned top=STRIP_HEIGHT==240 ? 0 : 80;
  for (int pass=0;pass<5;++pass) {
    int parity=pass==1?0:pass==2?1:-1;
    tft_scan_begin(pass==4?0:2,pass==3);
    assert(strip_field==parity);
    unsigned cols=columns, start=pixel_writes, shown=tft_shown;
    for (int first=0;first<STRIP_HEIGHT;first+=strip_span()) {
      for (int j=0;j<strip_count(first);++j) {
        unsigned y=strip_first(first)+(j<<(parity>=0));
        for (int x=0;x<320;++x) px[j*320+x]=parity<0?0xff:(y&1)?0xff00:0xff0000;
      }
      tft_strip(px,rows,first);
      check_pending(px,320*STRIP_ROWS,first+strip_span()>=STRIP_HEIGHT);
    }
    assert(columns-cols==(parity<0 && top ? 2u : 1u));
    assert(pixel_writes-start==320*(top+STRIP_HEIGHT)/(parity<0?1:2));
    assert(tft_shown==shown+(parity!=0));
    for (unsigned y=0;y<STRIP_HEIGHT;++y) for (unsigned x=0;x<320;++x) {
      unsigned expected=0x001f;
      if (parity>=0 && !(y&1)) expected=0xf800;
      if (parity==1 && (y&1)) expected=0x07e0;
      assert(screen[top+y][x]==expected);
    }
  }
}
#endif
int main(void) {
  tft_start();
  check_quantization();
  assert(tft_dither==1);
  check_picture(0,0);
  tft_dither=0;
  check_picture(1,0);
#if ST_STRIPS
  check_fields(0);
  check_compact_pixels();
  check_fields(1);
  check_classic();
  check_fields(0);
  assert(!screen[0][0] && !screen[127][159]);
#endif
#if DOUBLE_ART
  check_picture(2,1);
  tft_dither=1;
  check_picture(3,1);
  check_ili_fields();
#if ILI_FULLSCREEN
  // Native caption is an overlay, not a blank region or enlarged frame.
  static uint32_t px[W*H], rows[16][4];
  rows[0][0]=1u<<31;
  for(unsigned y=0;y<STRIP_HEIGHT;y+=STRIP_ROWS){
    for(unsigned i=0;i<320*STRIP_ROWS;++i)px[i]=0x123456;
    tft_strip(px,rows,y);
  }
  assert(screen[204][32] && screen[204][32]==screen[205][33]);
  assert(screen[203][32]==0 && screen[204][31]==0 && screen[0][0]!=0);
#endif
#endif
}
#else
static uint32_t convert(uint32_t c){
  return ((31u*(c>>5)+3u)/7u)<<11 |
         ((63u*((c>>2)&7u)+3u)/7u)<<5 |
         (31u*(c&3u)+1u)/3u;
}
#if TFT_FILTER && TFT == TFT_ILI9341
// Reference independently evaluates the weighted RGB565 channels in floating point.
static uint32_t mix(uint32_t a,uint32_t b,uint32_t c,uint32_t d,double fx,double fy){
  uint32_t out=0;
  const uint32_t shift[3]={11,5,0},mask[3]={31,63,31};
  for(unsigned k=0;k<3;++k){
    unsigned j=shift[k],m=mask[k];
    double z=((a>>j&m)*(1-fx)+(b>>j&m)*fx)*(1-fy)+((c>>j&m)*(1-fx)+(d>>j&m)*fx)*fy;
    out|=(uint32_t)(z+0.5)<<j;
  }
  return out;
}
#endif
int main(void){
  static uint8_t px[W*H] __attribute__((aligned(4)));
  static uint32_t text[16][4];
  const unsigned ox=(PW-W*S)/2,oy=(PH-64*S)/2;
  // Exhaust all 256 encodings, including independent RGB primaries.
  for(unsigned c=0;c<256;++c)assert(rgb332_to565(c)==convert(c));
  assert(convert(0xe0)==0xf800&&convert(0x1c)==0x07e0&&convert(3)==0x001f);
  for(unsigned y=0;y<H;++y)for(unsigned x=0;x<W;++x)
    px[y*W+x]=(uint8_t)((x*13u+y*47u)^(y*3u));
  tft_start();
  // Switching from a luma picture in flight must not reinterpret its bytes.
  tft_show(px,text);
  tft_show_rgb332(px,text);
  while(tft_busy())tft_poll();
  assert(tft_shown==2);
  for(unsigned y=0;y<H*S;++y)for(unsigned x=0;x<W*S;++x){
    unsigned want;
#if TFT_FILTER && TFT == TFT_ILI9341
    double u=(x+0.5)/S-0.5,v=(y+0.5)/S-0.5;
    if(u<0)u=0;
    if(v<0)v=0;
    if(u>W-1)u=W-1;
    if(v>H-1)v=H-1;
    unsigned i=(unsigned)u,j=(unsigned)v,i1=i+(i+1<W),j1=j+(j+1<H);
    want=mix(convert(px[j*W+i]),convert(px[j*W+i1]),convert(px[j1*W+i]),convert(px[j1*W+i1]),u-i,v-j);
#else
    want=convert(px[(y/S)*W+x/S]);
#endif
    assert(screen[oy+16*S+y][ox+x]==want);
  }
  assert(screen[0][0]==0&&screen[oy][ox]==0);
  tft_show(px,text);while(tft_busy())tft_poll();
  assert(tft_shown==3&&screen[0][0]!=0);
  printf("TFT %u, filter %u: RGB332 sink, RGB565 expansion, color interpolation and luma mode switch passed\n",TFT,TFT_FILTER);
}
#endif
#else
#if COLOR_ART
static unsigned pattern(unsigned x, unsigned y) {
  return ((x*137+y*239)*9871u)&0xffffff;
}
static void check_picture(unsigned before, int native) {
  (void)native;
  static uint32_t px[W*H], rows[16][4];
#if DOUBLE_ART
  if (native) {
#if ILI_FULLSCREEN
    unsigned before_pixels=pixel_writes,before_windows=windows;
#endif
    for (unsigned first=0; first<STRIP_HEIGHT; first+=STRIP_ROWS) {
      for (unsigned y=0; y<STRIP_ROWS; ++y) for (unsigned x=0; x<320; ++x)
        px[y*320+x]=pattern(x,first+y);
      tft_strip(px,rows,first);
      // A queued strip cannot refer to the compositor after submission.
      for(unsigned i=0;i<320*STRIP_STORAGE_ROWS;++i)px[i]=0xdeadbeef;
      assert(tft_shown==before+(first+STRIP_ROWS==STRIP_HEIGHT));
    }
#if ILI_FULLSCREEN
    assert(pixel_writes-before_pixels==320u*240u && windows-before_windows==1);
#endif
  } else for (unsigned v=0; v<2; ++v) {
    for (unsigned u=0; u<2; ++u) {
      for (unsigned y=0; y<H; ++y) for (unsigned x=0; x<W; ++x)
        px[y*W+x]=pattern(2*x+u,2*y+v);
      if (!u) tft_save_phase(px,v);
      else tft_show_double(px,rows,v);
    }
    assert(tft_shown==before+v);
  }
#else
  for (unsigned y=0; y<H; ++y) for (unsigned x=0; x<W; ++x)
    px[y*W+x]=pattern(x,y);
  tft_show_rgb888(px,rows);
  while (tft_busy()) tft_poll();
#endif
  assert(tft_shown==before+1);
  for (unsigned y=0; y<PH; ++y) for (unsigned x=0; x<PW; ++x) {
    unsigned c=0,u=0,v=0;
#if DOUBLE_ART
#if ILI_EXTENDED
    if(native){u=x;v=y;c=pattern(u,v);}
    else if(x>=EXT_X0&&x<EXT_X0+2*W&&y>=EXT_Y0&&y<EXT_Y0+2*H){u=x-EXT_X0;v=y-EXT_Y0;c=pattern(u,v);}
#elif ILI_FULLSCREEN
    u=native ? x : 2*ILI_VIEW_X+(2*x+1)/5;
    v=native ? y : (2*y+1)/5;
    c=pattern(u,v);
#else
    if (y>=80 && y<200) { u=native ? x : (2*x+1)*256/640; v=native ? y-80 : (2*(y-80)+1)*96/240; c=pattern(u,v); }
#endif
#else
    if (x>=16 && x<144 && y>=48 && y<96) { u=x-16; v=y-48; c=pattern(u,v); }
#endif
    // Construct Bayer ranks recursively from the 2x2 matrix.
    const unsigned b2[2][2]={{0,2},{3,1}};
    unsigned rank=4*b2[v&1][u&1]+b2[(v>>1)&1][(u>>1)&1];
    double bias=tft_dither ? 1.-(rank+.5)/16 : .5;
    unsigned r=(c>>16)*31./255+bias,g=((c>>8)&255)*63./255+bias,b=(c&255)*31./255+bias;
    assert(screen[y][x]==((r<<11)|(g<<5)|b));
  }
}
int main(void) {
  tft_start();
  assert(tft_dither==1);
  check_picture(0,0);
  tft_dither=0;
  check_picture(1,0);
#if DOUBLE_ART
  check_picture(2,1);
  tft_dither=1;
  check_picture(3,1);
#if ILI_FULLSCREEN
  // Native caption is an overlay, not a blank region or enlarged frame.
  static uint32_t px[W*H], rows[16][4];
  rows[0][0]=1u<<31;
  for(unsigned y=0;y<STRIP_HEIGHT;y+=STRIP_ROWS){
    for(unsigned i=0;i<320*STRIP_ROWS;++i)px[i]=0x123456;
    tft_strip(px,rows,y);
  }
  assert(screen[204][32] && screen[204][32]==screen[205][33]);
  assert(screen[203][32]==0 && screen[204][31]==0 && screen[0][0]!=0);
#endif
#endif
}
#else
static uint32_t convert(uint32_t c){
  return ((31u*(c>>5)+3u)/7u)<<11 |
         ((63u*((c>>2)&7u)+3u)/7u)<<5 |
         (31u*(c&3u)+1u)/3u;
}
#if TFT_FILTER && TFT == TFT_ILI9341
// Reference independently evaluates the weighted RGB565 channels in floating point.
static uint32_t mix(uint32_t a,uint32_t b,uint32_t c,uint32_t d,double fx,double fy){
  uint32_t out=0;
  const uint32_t shift[3]={11,5,0},mask[3]={31,63,31};
  for(unsigned k=0;k<3;++k){
    unsigned j=shift[k],m=mask[k];
    double z=((a>>j&m)*(1-fx)+(b>>j&m)*fx)*(1-fy)+((c>>j&m)*(1-fx)+(d>>j&m)*fx)*fy;
    out|=(uint32_t)(z+0.5)<<j;
  }
  return out;
}
#endif
int main(void){
  static uint8_t px[W*H] __attribute__((aligned(4)));
  static uint32_t text[16][4];
  const unsigned ox=(PW-W*S)/2,oy=(PH-64*S)/2;
  // Exhaust all 256 encodings, including independent RGB primaries.
  for(unsigned c=0;c<256;++c)assert(rgb332_to565(c)==convert(c));
  assert(convert(0xe0)==0xf800&&convert(0x1c)==0x07e0&&convert(3)==0x001f);
  for(unsigned y=0;y<H;++y)for(unsigned x=0;x<W;++x)
    px[y*W+x]=(uint8_t)((x*13u+y*47u)^(y*3u));
  tft_start();
  // Switching from a luma picture in flight must not reinterpret its bytes.
  tft_show(px,text);
  tft_show_rgb332(px,text);
  while(tft_busy())tft_poll();
  assert(tft_shown==2);
  for(unsigned y=0;y<H*S;++y)for(unsigned x=0;x<W*S;++x){
    unsigned want;
#if TFT_FILTER && TFT == TFT_ILI9341
    double u=(x+0.5)/S-0.5,v=(y+0.5)/S-0.5;
    if(u<0)u=0;
    if(v<0)v=0;
    if(u>W-1)u=W-1;
    if(v>H-1)v=H-1;
    unsigned i=(unsigned)u,j=(unsigned)v,i1=i+(i+1<W),j1=j+(j+1<H);
    want=mix(convert(px[j*W+i]),convert(px[j*W+i1]),convert(px[j1*W+i]),convert(px[j1*W+i1]),u-i,v-j);
#else
    want=convert(px[(y/S)*W+x/S]);
#endif
    assert(screen[oy+16*S+y][ox+x]==want);
  }
  assert(screen[0][0]==0&&screen[oy][ox]==0);
  tft_show(px,text);while(tft_busy())tft_poll();
  assert(tft_shown==3&&screen[0][0]!=0);
  printf("TFT %u, filter %u: RGB332 sink, RGB565 expansion, color interpolation and luma mode switch passed\n",TFT,TFT_FILTER);
}
#endif
#endif
