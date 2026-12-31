// Deterministic row-local renderer regression; independent scalar reference.
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "scanline.h"
static uint32_t tex[12],pal[8];
static uint32_t refmix(uint32_t a,uint32_t b,uint32_t n) {
  uint32_t result=0;
  const unsigned shifts[]={0,5,11}, masks[]={31,63,31};
  for(unsigned k=0;k<3;++k){
    unsigned s=shifts[k],m=masks[k];
    double v=((a>>s)&m)*(256.-n)/256.+((b>>s)&m)*n/256.;
    result|=(unsigned)(v+.5)<<s;
  }
  return result;
}
static uint32_t refpixel(int x,int y,int left,int top,unsigned dw,unsigned dh,
    unsigned mirror,unsigned opacity,uint32_t bg){
  if(x<left||y<top||x>=left+(int)dw||y>=top+(int)dh)return bg;
  unsigned sx=(unsigned)(((double)(x-left)+.5)*7/dw);
  unsigned sy=(unsigned)(((double)(y-top)+.5)*6/dh);
  if(mirror)sx=6-sx;
  unsigned at=sy*7+sx,t=(tex[at/4]>>((at%4)*8))&255u,idx=t&15u;
  return refmix(bg,(pal[idx/2]>>((idx%2)*16))&65535u,((t>>4)*opacity+7)/15);
}
int main(void){
  struct {uint32_t pre;ScanLine line;uint32_t post;} f={.pre=0x12345678,.post=0x87654321};
  for(unsigned i=0;i<42;++i)tex[i/4]|=((i*73u+19u)&255u)<<((i%4)*8);
  for(unsigned i=0;i<16;++i)pal[i/2]|=((i*3907u)&65535u)<<((i%2)*16);
  ScanImage a={tex,pal,7,6};
  for(unsigned pass=0;pass<2;++pass)for(unsigned j=0;j<240;++j){
    unsigned y=pass?239-j:j; // same state, reverse scan order
    scan_clear(&f.line,0x39e7);
    scan_span(&f.line,-9,31,0xf800,256);
    scan_sprite(&f.line,y,&a,-7,8,109,95,1,256,177);
    scan_sprite(&f.line,y,&a,180,120,173,145,0,256,256);
    for(int x=0;x<320;++x){
      uint32_t c=x<31?0xf800:0x39e7;
      c=refpixel(x,(int)y,-7,8,109,95,1,177,c);
      c=refpixel(x,(int)y,180,120,173,145,0,256,c);
      assert(scan_get(&f.line,(unsigned)x)==c);
    }
    assert(f.pre==0x12345678&&f.post==0x87654321);
  }
  assert(scan_light(0xffff,0)==0&&scan_light(0xffff,256)==0xffff);
  assert(scan_mix(0xf800,0x001f,128)==0x8010);
  puts("Native scanline: 640 B, clipping, mirroring, scaling, alpha, order independence passed");
}
