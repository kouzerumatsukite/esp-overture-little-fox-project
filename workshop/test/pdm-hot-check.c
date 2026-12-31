#include <stdint.h>
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "audio.h"
extern void encode_old(uint32_t *,int32_t [SIDES][AUDIO_BLOCK]);
extern void encode_new(uint32_t *,int32_t [SIDES][AUDIO_BLOCK]);
extern void encode_old_start(void),encode_new_start(void);
extern uint32_t volume_old,volume_new;
int main(void){
  uint32_t a[SIDES*AUDIO_BLOCK*WORDS_PER_SAMPLE],b[SIDES*AUDIO_BLOCK*WORDS_PER_SAMPLE],rng=1;
  int32_t mix[SIDES][AUDIO_BLOCK];
  encode_old_start();encode_new_start();
  for(unsigned block=0;block<4096;++block){
    volume_old=volume_new=block%128<64?250:80;
    for(unsigned s=0;s<SIDES;++s)for(unsigned i=0;i<AUDIO_BLOCK;++i){
      rng=rng*1664525u+1013904223u;
      mix[s][i]=(int32_t)rng>>5;
      if(block%8==0)mix[s][i]=0;
    }
    encode_old(a,mix);encode_new(b,mix);assert(!memcmp(a,b,sizeof a));
  }
  printf("PDM cache: %u identical encoded samples\n",4096u*AUDIO_BLOCK*SIDES);
}
