// Check actual ILI9341 command/pixel stream, including untouched margins,
// field parity and address-window counts. No emulator timing assumptions.
#include <assert.h>
#include <stdio.h>
#include <stdint.h>
#include "tft.h"
#include "color888.h"
volatile uint32_t test_registers[0x1000/4];
uint32_t cycles(void){static uint32_t c;return c+=997u;}
void demo_poll(void){tft_poll();}
static uint16_t glass[240][320];
static unsigned cmd,got,param[4],xs,xe,ys,ye,x,y,half,hi;
static unsigned pixels,windows,columns;
void tft_wire(const uint8_t *b,uint32_t n,uint32_t data) {
  if(!data){cmd=b[0];got=half=0;if(cmd==0x2c){x=xs;y=ys;++windows;}if(cmd==0x2a)++columns;return;}
  for(unsigned i=0;i<n;++i){
    if(cmd==0x2a||cmd==0x2b){
      assert(got<4);param[got++]=b[i];
      if(got==4){unsigned a=param[0]<<8|param[1],z=param[2]<<8|param[3];if(cmd==0x2a){xs=a;xe=z;}else{ys=a;ye=z;}}
    }else if(cmd==0x2c){
      if(!half){hi=b[i];half=1;continue;}half=0;assert(x<320&&y<240);++pixels;glass[y][x]=hi<<8|b[i];
      if(++x>xe){x=xs;if(++y>ye)y=ys;}
    }
  }
}
static unsigned pattern(unsigned x,unsigned y,unsigned field){return ((x*137+y*239+field*91)*9871u)&0xffffff;}
static void stage(unsigned parity,unsigned step,unsigned field){
  static uint32_t px[320*STRIP_STORAGE_ROWS];
  unsigned before=pixels,w=windows,c=columns,shown=tft_shown;
  for(unsigned first=parity;first<96;first+=8*step){
    for(unsigned j=0;j<8;++j)for(unsigned x=0;x<256;++x)px[j*256+x]=pattern(x,first+j*step,field);
    tft_stage_strip(px,first,step);
    // Simulate the next compositor overwriting both output and scratch.
    for(unsigned i=0;i<256*9;++i)px[i]=0xdeadbeef;
  }
  assert(pixels-before==256*96/step);
  assert(windows-w==(step==1?1:48));
  assert(columns-c==1);
  assert(tft_shown==shown+1);
}
static void check(unsigned even,unsigned odd){
  for(unsigned yy=0;yy<240;++yy)for(unsigned xx=0;xx<320;++xx){
    unsigned want=0;
    if(xx>=32&&xx<288&&yy>=72&&yy<168){
      unsigned x=xx-32,y=yy-72,c=pattern(x,y,y&1?odd:even);
      want=tft_dither?rgb888_bayer565(c,x,y):rgb888_to565(c);
    }
    assert(glass[yy][xx]==want);
  }
}
int main(void){
  tft_start();stage(0,1,0);check(0,0);
  stage(0,2,1);check(1,0);
  stage(1,2,2);check(1,2);
  static uint32_t rows[16][4],low[W*H];
  // Compatibility renderer uses the same exact stage and selected parity.
  for(unsigned v=0;v<2;++v){
    unsigned before=pixels;
    for(unsigned u=0;u<2;++u){
      for(unsigned j=0;j<H;++j)for(unsigned x=0;x<W;++x)
        low[j*W+x]=pattern(x*2+u,j*2+v,3+v);
      if(!u)tft_save_phase(low,v);else tft_show_double(low,rows,v);
    }
    assert(pixels-before==12288);
  }
  check(3,4);
  tft_stage_caption(rows);
  unsigned before=pixels; tft_stage_caption(rows);assert(pixels==before);
  rows[2][0]=1u<<31;tft_stage_caption(rows);assert(pixels-before==512);
  assert(glass[208][32]&&glass[209][33]&&glass[207][32]==0&&glass[208][34]==0);
  before=pixels; tft_stage_caption(rows);assert(pixels==before);
  // Without dither, the exact integer quantizer follows rounded RGB565.
  rows[2][0]=0;tft_stage_caption(rows);tft_dither=0;stage(0,1,5);check(5,5);
  printf("stage: 24576 pixels progressive, 12288 pixels per field, correct parity, black margins and dirty captions\n");
}
