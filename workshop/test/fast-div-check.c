#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include "fast-div.h"
int main(void) {
  for(unsigned n=0;n<=65534;n++)assert(div255_u16(n)==n/255);
  for(int d=-255;d<=255;d++)
    for(unsigned a=0;a<=255*256;a++)
      assert(blend8_step(d,a)==d*(int)a/(255*256));
  for(unsigned r=2;r<=95;r++)
    for(unsigned dist=0;dist<200000;dist++)
      assert(ring_band(dist,r)==(dist/r<4?dist/r:4));
  for(unsigned r=2;r<=95;r++)
    for(int dy=-(int)r-3;dy<=(int)r+3;dy++)
      for(int dx=-(int)r-3;dx<=(int)r+3;dx++){
        int e=dx*dx+dy*dy-(int)(r*r); unsigned d=e<0?-e:e;
        if(dx<-(int)r-1||dx>(int)r+1||dy<-(int)r-1||dy>(int)r+1)assert(d/r>=4);
      }
  for(unsigned n=0;n<96;n++)assert(dma_descriptor_index12(n)==n/12);
  for(unsigned n=0;n<=127;n++)assert(pan_fraction(n)==n*256/127);
  for(int n=-65535;n<=65535;n++)assert(div3_signed(n)==n/3);
  const int edge[]={INT32_MIN,INT32_MAX,-65536,65536};
  for(unsigned i=0;i<4;i++)assert(div3_signed(edge[i])==edge[i]/3);
  puts("Exact ring bounds, signed blending, DMA, pan and division checks passed.");
}
