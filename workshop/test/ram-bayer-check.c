#include <assert.h>
#include <stdio.h>
#include "color888.h"
int main(void){
  const unsigned ranks[]={0,8,2,10,12,4,14,6,3,11,1,9,15,7,13,5};
  for(unsigned y=0;y<4;++y)for(unsigned x=0;x<4;++x) {
    unsigned bias=247-16*ranks[y*4+x];
    assert(rgb888_bayer_bias(x,y)==bias);
    for(unsigned v=0;v<256;++v){
      assert(rgb888_bayer565(v<<16,x,y)==((v*31+bias)/255)<<11);
      assert(rgb888_bayer565(v<<8,x,y)==((v*63+bias)/255)<<5);
      assert(rgb888_bayer565(v,x,y)==(v*31+bias)/255);
    }
  }
  printf("Bayer ranks and 12288 channel quantizations exact (RAM=%d)\n",BAYER_RAM);
}
