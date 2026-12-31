// Exercise the exact production word walker independently of scene art.
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "scenes.c"
void demo_poll(void) {}
unsigned st_full;
int strip_field=-1;
static uint32_t rnd_state=2917;
static unsigned rnd(void) {rnd_state=rnd_state*1664525u+1013904223u;return rnd_state>>8;}
int main(void) {
  static uint32_t bank[256], pal[256];
  DemoPixel actual[W],expected[W];
  unsigned hash=0,grouped=0;
  for(unsigned trial=0;trial<20000;++trial) {
    for(unsigned i=0;i<256;i++) {
      bank[i]=i%13==0?0:rnd()|(rnd()<<24);
      pal[i]=((i%4==0?255u:i%3==0?64u:0u)<<24)|(rnd()&0xffffff);
    }
    // Zero is sometimes visible: skip a zero word only with transparent pal[0].
    if(trial&1)pal[0]=0;
    unsigned at=rnd()%17,width=1+rnd()%W, count=1+rnd()%width;
    unsigned start=rnd()%(width-count+1), x=rnd()%(W-count+1);
    int sign=(trial&2)?-1:1;
    unsigned index=start+(sign<0?count-1:0);
    Row row={bank,at,width,0,trial%7?pal:NULL};
    Draw d={.v=trial%3?256:(int)(rnd()%257),.w=trial%5?256:(int)(rnd()%257),.h=trial%6?0:(int)(rnd()%256)};
    for(unsigned j=0;j<W;++j)expected[j]=actual[j]=rnd()&0xffffff;
    for(unsigned i=0;i<count;i++) {
      uint32_t c=row_byte(&row,index+i*sign);
      if(c>>24)expected[x+i]=shade(expected[x+i],c,d.v,d.h,d.w);
    }
    paint_word_span(actual,&d,&row,x,x+count,index,sign);
    assert(!memcmp(actual,expected,sizeof actual));
    for(unsigned i=0;i<W;i++)hash=hash*33+actual[i];
    if(count>=7)++grouped;
  }
  // Exact endpoint, reverse from first word to zero: no invalid pointer.
  Row row={bank,0,4,0,pal}; Draw d={.v=256,.w=256};
  memset(actual,0,sizeof actual);memset(expected,0,sizeof expected);
  for(unsigned i=0;i<4;i++) {
    uint32_t c=row_byte(&row,3-i);
    if(c>>24)expected[i]=shade(0,c,d.v,d.h,d.w);
  }
  paint_word_span(actual,&d,&row,0,4,3,-1);
  assert(!memcmp(actual,expected,sizeof actual));
  // A row ending exactly at its padded allocation boundary.
  uint32_t tiny[2]={0x01020304u,0x05060708u};
  for(unsigned a=0;a<4;++a)for(int dir=-1;dir<=1;dir+=2) {
    Row tight={tiny,a,8-a,0,pal};
    unsigned n=tight.wide,start=dir<0?n-1:0;
    memset(actual,0,sizeof actual);memset(expected,0,sizeof expected);
    for(unsigned i=0;i<n;i++) {
      uint32_t c=row_byte(&tight,start+i*dir);
      if(c>>24)expected[i]=shade(0,c,d.v,d.h,d.w);
    }
    paint_word_span(actual,&d,&tight,0,n,start,dir);
    assert(!memcmp(actual,expected,sizeof actual));
  }
  printf("Word spans: 20000 differential cases, %u group-width; checksum %08x\n",grouped,hash);
}
