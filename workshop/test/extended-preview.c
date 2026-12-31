// Direct host preview of the extended native 2x canvas and the show audio clock.
// Usage: extended-preview ART_BANK RGB24 PCM [seconds]
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include "story.h"
#include "sync.h"
#include "sounds.h"
#include "color888.h"
_Static_assert(ILI_EXTENDED && STRIP_HEIGHT==240,"extended canvas required");
static uint32_t flash[0x400000/4];
void demo_poll(void) {}
const uint32_t *flash_window(uint32_t at){assert(!(at&3)&&at<0x100000);return flash+at/4;}
int flash_read(uint32_t at,void *to,uint32_t n){assert(!(at&3)&&!(n&3)&&at<=sizeof flash&&n<=sizeof flash-at);memcpy(to,flash+at/4,n);return 0;}
static int glyph(uint32_t rows[16][4], int x,int y){if(x<32||x>=288||y<204||y>=236)return 0;unsigned a=(x-32)/2,b=(y-204)/2;return (rows[b][a>>5]>>(31-(a&31)))&1;}
static void frame(FILE *v,Sync *s){
 static DemoPixel px[W*H];static uint32_t masks[2*W*H/4],rows[16][4];
 assert(demo_plan(px,s,(uint8_t*)masks));demo_scroller(rows,s);
 for(int y=0;y<240;y+=STRIP_ROWS){
  memset(px,0xa5,320*STRIP_STORAGE_ROWS*sizeof *px);demo_strip(px,y);
  unsigned char rgb[320*3*STRIP_ROWS];
  for(int j=0;j<STRIP_ROWS;++j)for(int x=0;x<320;++x){int i=j*320+x;assert(!(px[i]>>24));unsigned c=rgb888_bayer565(px[i],x,y+j);
   if(glyph(rows,x,y+j))c=rgb888_to565(0xffd65c);
   else if(glyph(rows,x-1,y+j)||glyph(rows,x+1,y+j)||glyph(rows,x,y+j-1)||glyph(rows,x,y+j+1))c=0;
   rgb[3*i]=((c>>11)&31)*255/31;rgb[3*i+1]=((c>>5)&63)*255/63;rgb[3*i+2]=(c&31)*255/31;
  }assert(fwrite(rgb,1,sizeof rgb,v)==sizeof rgb);
 }
}
int main(int argc,char **argv){assert(argc==4||argc==5);int seconds=argc==5?atoi(argv[4]):20;assert(seconds>0&&seconds<=180);
 FILE *a=fopen(argv[1],"rb"),*v=fopen(argv[2],"wb"),*w=fopen(argv[3],"wb");assert(a&&v&&w);assert(fread(flash+0x80000/4,1,sizeof flash-0x80000,a)>0);fclose(a);
 static Player p;static int32_t mix[SIDES][AUDIO_BLOCK];Sync s;player_start(&p,show_song(0),625000,13,100);cues_start(625000,13,100);sync_start(&s);
 unsigned frames=0;uint64_t samples=0;unsigned target=seconds*25;
 for(unsigned block=0;frames<target||samples*13<(uint64_t)seconds*625000;block++){
  int32_t song=cues_block(block);if(song>=0){player_start(&p,show_song(song),625000,13,100);sync_song();}
  player_render(&p,mix,AUDIO_BLOCK);sounds_add(mix,AUDIO_BLOCK);sync_note(&s,&p);
  for(unsigned i=0;i<AUDIO_BLOCK&&samples*13<(uint64_t)seconds*625000;++i,++samples){int q=mix[0][i]>>12;short o=q<-32768?-32768:q>32767?32767:q;assert(fwrite(&o,2,1,w)==1);}
  while(frames<target && (uint64_t)block*AUDIO_BLOCK*13*25 >= (uint64_t)frames*625000){frame(v,&s);++frames;}
 }fclose(v);fclose(w);printf("%u native frames, %llu samples, 0 fallback\n",frames,(unsigned long long)samples);}
