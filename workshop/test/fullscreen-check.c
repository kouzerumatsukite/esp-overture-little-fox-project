#include "renderer-choice.h"
#if TLFS_FIELD_RENDERER
// Full-show host replay of the compiled TFT strip paths. No captured audio.
#else
// Full-show host replay of the compiled ILI9341 320x240 path. No captured audio.
#endif
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include "story.h"
#include "sync.h"
#include "sounds.h"
#include "filter.h"
#if TLFS_FIELD_RENDERER
#if ST_STRIPS
unsigned st_full;
#else
_Static_assert(ILI_FULLSCREEN && STRIP_HEIGHT==240 && STRIP_ROWS==4,"full renderer required");
#endif
int strip_field=-1;
#else
_Static_assert(ILI_FULLSCREEN && ((ILI_STAGE && STRIP_WIDTH==256 && STRIP_HEIGHT==96 && STRIP_ROWS==8)||(!ILI_STAGE && STRIP_HEIGHT==240 && STRIP_ROWS==4)),"native renderer required");
#endif
static uint32_t flash[0x400000/4];
void demo_poll(void) {}
const uint32_t *flash_window(uint32_t at) {assert(!(at&3)&&at<0x100000);return flash+at/4;}
int flash_read(uint32_t from,void *to,uint32_t n) {assert(!(from&3)&&!(n&3)&&from<=sizeof flash&&n<=sizeof flash-from);memcpy(to,flash+from/4,n);return 0;}
static uint32_t checksum;
static uint64_t audio_hash=1469598103934665603ull;
static void replay(DemoPixel *px,const Sync *s,uint8_t *masks) {
#if TLFS_FIELD_RENDERER
  static unsigned sample;
  const int compare=sample++%97==0 || filter_mode;
  assert(demo_plan(px,s,masks));
  for (int y=0;y<STRIP_HEIGHT;y+=STRIP_ROWS) {
    memset(px,0xa5,STRIP_WORDS*sizeof *px);
    demo_strip(px,y);
    static DemoPixel expected[320*STRIP_ROWS*2];
    int offset=y%(2*STRIP_ROWS);
    if (compare) memcpy(expected+offset*STRIP_WIDTH,px,STRIP_WIDTH*STRIP_ROWS*sizeof *px);
    if (compare && offset) {
      for (strip_field=0;strip_field<2;++strip_field) {
        memset(px,0xa5,STRIP_WORDS*sizeof *px);
        demo_strip(px,y-offset);
        for (int j=0;j<STRIP_ROWS;++j)
          assert(!memcmp(px+STRIP_WIDTH*j,expected+STRIP_WIDTH*(2*j+strip_field),STRIP_WIDTH*sizeof *px));
      }
      strip_field=-1;
      memcpy(px,expected+offset*STRIP_WIDTH,STRIP_WIDTH*STRIP_ROWS*sizeof *px);
    }
    for (int i=0;i<STRIP_WIDTH*STRIP_ROWS;++i){assert(!(px[i]>>24));checksum=checksum*33+px[i];}
  }
}
int main(int argc,char **argv) {
#if ST_STRIPS
  assert(argc==2);st_full=atoi(argv[1]);
#else
  assert(argc==2);FILE *f=fopen(argv[1],"rb");assert(f);assert(fread(flash+0x80000/4,1,sizeof flash-0x80000,f)>0);fclose(f);
#endif
#else
  assert(demo_plan(px,s,masks));
#if ILI_STAGE
  static DemoPixel reference[STRIP_WIDTH*STRIP_HEIGHT];
#endif
  for (int y=0;y<STRIP_HEIGHT;y+=STRIP_ROWS) {
    memset(px,0xa5,320*STRIP_STORAGE_ROWS*sizeof *px);
    demo_strip(px,y);
    for (int i=0;i<STRIP_WIDTH*STRIP_ROWS;++i){assert(!(px[i]>>24));checksum=checksum*33+px[i];}
#if ILI_STAGE
    memcpy(reference+y*STRIP_WIDTH,px,STRIP_WIDTH*STRIP_ROWS*sizeof *px);
#endif
  }
#if ILI_STAGE
  // Each packed field uses the true physical row sample coordinate. Compare
  // both parities at the same immutable snapshot, across every transition.
  for(int parity=0;parity<2;++parity)for(int first=parity;first<STRIP_HEIGHT;first+=2*STRIP_ROWS){
    memset(px,0xa5,320*STRIP_STORAGE_ROWS*sizeof *px);
    demo_stage_strip(px,first,2);
    for(int j=0;j<STRIP_ROWS;++j)
      assert(!memcmp(px+j*STRIP_WIDTH,reference+(first+2*j)*STRIP_WIDTH,STRIP_WIDTH*sizeof *px));
  }
#endif
}
int main(int argc,char **argv) {
  assert(argc==2);FILE *f=fopen(argv[1],"rb");assert(f);assert(fread(flash+0x80000/4,1,sizeof flash-0x80000,f)>0);fclose(f);
#endif
  static Player p; static int32_t mix[SIDES][AUDIO_BLOCK];
  static DemoPixel px[W*H]; static uint32_t masks[2*W*H/4];
  Sync s; player_start(&p,show_song(0),625000,13,100); cues_start(625000,13,100); sync_start(&s);
  unsigned frames=0,filtered=0;
  for (int block=0;block<DEMO_MS/1000.*100.16;++block) {
    int32_t song=cues_block(block);if(song>=0){player_start(&p,show_song(song),625000,13,100); sync_song();}
    player_render(&p,mix,AUDIO_BLOCK); sounds_add(mix,AUDIO_BLOCK);
    for(unsigned i=0;i<SIDES;i++)for(unsigned j=0;j<AUDIO_BLOCK;j++)
      audio_hash=(audio_hash^(uint32_t)mix[i][j])*1099511628211ull;
    sync_note(&s,&p);
    if (block&1) continue;
    filter_mode=0;replay(px,&s,(uint8_t*)masks);++frames;
    // Across the complete timeline, sample all four filtering combinations.
    if(block%1000==0)for(unsigned mode=1;mode<4;++mode){filter_mode=mode;replay(px,&s,(uint8_t*)masks);++filtered;}
  }
  assert(frames==8890);
  printf("Audio mix %016llx\n",(unsigned long long)audio_hash);
  printf("%u native frames, %u native filtered checks; zero fallback; checksum %08x\n",frames,filtered,checksum);
}
