// Verify the actual bus stream, not a mock of the strip-copy API.
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include "tft.h"
#include "scanline.h"
volatile uint32_t test_registers[0x1000/4];
uint32_t cycles(void){static uint32_t c;return c+=997u;}
void demo_poll(void){tft_poll();}
static uint16_t glass[240][320];
static uint32_t cmd,got,arg[4],xs,xe,ys,ye,x,y,half,hi,writes,pixels;
void tft_wire(const uint8_t *b,uint32_t n,uint32_t data){
  if(!data){
    cmd=b[0];got=half=0;
    if(cmd==0x2c){x=xs;y=ys;++writes;}
    return;
  }
  for(uint32_t i=0;i<n;++i){
    if(cmd==0x2a||cmd==0x2b){
      assert(got<4);arg[got++]=b[i];
      if(got==4){
        uint32_t a=arg[0]<<8|arg[1],z=arg[2]<<8|arg[3];
        if(cmd==0x2a){xs=a;xe=z;}else{ys=a;ye=z;}
      }
    }else if(cmd==0x2c){
      if(!half){hi=b[i];half=1;continue;}
      half=0;assert(x<320&&y<240);glass[y][x]=(uint16_t)(hi<<8|b[i]);++pixels;
      if(++x>xe){x=xs;if(++y>ye)y=ys;}
    }
  }
}
static uint16_t pattern(uint32_t x,uint32_t y){
  return (uint16_t)(((x*23u+y*7u)&31u)<<11|((x*11u+y*13u)&63u)<<5|((x*3u+y*17u)&31u));
}
int main(void){
  static uint32_t strip[320*8/2],text[16][4],legacy[W*H/4];
  tft_start(); writes=pixels=0;
  assert(!tft_native_strip(strip,0,1)&&!tft_native_end());
  assert(tft_native_begin()); assert(!tft_native_begin());
  assert(xs==0&&xe==319&&ys==0&&ye==239&&writes==1);
  assert(!tft_native_strip(strip,1,1));
  assert(!tft_native_strip(strip,0,0)&&!tft_native_strip(strip,0,9));
  assert(!tft_native_strip(0,0,1)&&!tft_native_end());
  for(uint32_t y0=0;y0<240;){
    // Vary strip height, including one row and a short final strip.
    uint32_t rows=1+(y0%8);if(rows>240-y0)rows=240-y0;
    for(uint32_t j=0;j<rows;++j)for(uint32_t i=0;i<320;i+=2)
      strip[j*160+i/2]=(uint32_t)pattern(i,y0+j)|((uint32_t)pattern(i+1,y0+j)<<16);
    assert(tft_native_strip(strip,y0,rows));assert(tft_busy());
    for(uint32_t j=0;j<320*rows/2;++j)strip[j]=0; // caller may reuse immediately
    y0+=rows;
  }
  assert(tft_shown==0&&tft_native_end()&&tft_shown==1);
  assert(!tft_busy()&&writes==1&&pixels==320*240);
  for(uint32_t j=0;j<240;++j)for(uint32_t i=0;i<320;++i)assert(glass[j][i]==pattern(i,j));
  assert(!tft_native_end());
  assert(tft_native_begin()&&tft_native_strip(strip,0,1));
  tft_show((const uint8_t*)legacy,text);while(tft_busy())tft_poll();
  assert(tft_shown==2&&!tft_native_end()); // partial native frame not counted
  assert(tft_native_begin());assert(!tft_native_end());
  // Abandon the intentionally incomplete frame with a legacy picture,
  // then compose a whole native picture strictly one scanline at a time.
  tft_show((const uint8_t*)legacy,text);while(tft_busy())tft_poll();
  const uint32_t before=tft_shown;writes=pixels=0;
  ScanLine line;
  static const uint32_t tex[]={0xF3F2F1F0u},pal[]={0x07e0f800u,0xffff001fu,0,0,0,0,0,0};
  const ScanImage sprite={tex,pal,2,2};
  assert(tft_native_begin());
  for(uint32_t y0=0;y0<240;++y0){
    scan_clear(&line,0);
    scan_sprite(&line,y0,&sprite,0,0,320,240,0,256,256);
    assert(tft_native_strip(line.pair,y0,1));
  }
  assert(tft_native_end()&&tft_shown==before+1&&writes==1&&pixels==76800);
  for(uint32_t j=0;j<240;++j)for(uint32_t i=0;i<320;++i)
    assert(glass[j][i]==(j<120?(i<160?0xf800:0x07e0):(i<160?0x001f:0xffff)));
  puts("ILI9341 native: all 76800 RGB565 pixels, one window, strip ownership and frame accounting passed");
}
