// Direct production sampler vs scalar coordinate reference. No external assets.
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "scenes.c"
const Art ground={0};
#if ILI_EXTENDED
const Art sky_night={0},dusk_sky={0},hills_day={0};
#endif
void demo_poll(void) {}
#define MAPPED_TEST 0x78000u
#define EXTERNAL_TEST 0x180000u
static uint32_t bank[16384];
static uint32_t fail_at;static unsigned fail_count;
const uint32_t *flash_window(uint32_t at) {
  assert(at>=MAPPED_TEST && at-MAPPED_TEST<sizeof bank && !(at&3));
  return bank+(at-MAPPED_TEST)/4;
}
int flash_read(uint32_t from,void *to,uint32_t n) {
  assert(from>=EXTERNAL_TEST && from-EXTERNAL_TEST+n<=sizeof bank);
  assert(!(from&3) && !(n&3));
  if(from==fail_at && !fail_count++){return 1;}
  memcpy(to,bank+(from-EXTERNAL_TEST)/4,n);return 0;
}
static unsigned rng=7123;
static unsigned rnd(void){rng=rng*1664525u+1013904223u;return rng>>9;}
static unsigned reads[3];
int main(void) {
  static uint32_t pal[256], bounds[3];
  static DemoPixel actual[STRIP_WIDTH*STRIP_ROWS],expected[STRIP_WIDTH*STRIP_ROWS];
  for(unsigned j=0;j<sizeof bank/4;j++)bank[j]=(j%17==0)?0:(rnd()|(rnd()<<23));
  for(unsigned j=0;j<256;j++)pal[j]=((j%7==0?0:j%4==0?64:255u)<<24)|((rnd()*7)&0xffffff);
  unsigned pair_cases=0,group_cases=0,hash=0;
  for(unsigned trial=0;trial<18000;trial++) {
    const int w=1+rnd()%80,h=1+rnd()%32;
    const unsigned left=rnd()%w,top=rnd()%h,width=1+rnd()%(w-left),height=1+rnd()%(h-top);
    const unsigned area=width*height,source=(rnd()%4096)&~3u;
    const unsigned mode=trial%3,wrap=(trial%5==0),mirror=wrap?0:(trial/3)&1u;
    bounds[0]=(mode?EXTERNAL_TEST:MAPPED_TEST)+source;
    bounds[1]=left|(width<<16);bounds[2]=top|(height<<16);
    Art tile={.frames=1,.w=w,.h=h,.detail=bounds,.detail_palette=pal};
    FilterImage input={.art=&tile,.w=wrap?w*3+2:w,.h=h,.mirror=mirror,.wrap=wrap?w:0,.origin=wrap?(int)(rnd()%w):0};
    const int maxx=least(STRIP_WIDTH,2*input.w+4);
    Draw d={.kind=IMAGE,.l=(int)(rnd()%5),.t=0,.r=least(maxx,5+(int)(rnd()%maxx)),.b=STRIP_ROWS,
      .v=(trial%3==0)?256:(int)(rnd()%257),.w=(trial%4==0)?(int)(rnd()%257):256,.h=(trial%5==0)?(int)(rnd()%256):0};
    if(d.r<=d.l)d.r=d.l+1;
    const int step=1+(trial&1), y0=0, y1=STRIP_ROWS*step;
    // Clip around both even and odd texture positions and source edges.
    Texture q={.du=(wrap&&trial%2==0)?32768+(int)(rnd()%163840):65536,.dv=65536,
      .u=((int)(rnd()%(2*w+9))-4)*65536+(int)(rnd()%65536),
      .v=((int)(rnd()%(2*h+5))-2)*65536+(int)(rnd()%65536)};
    __builtin_memcpy(q.source,&input,sizeof q.source);
    for(unsigned n=0;n<sizeof actual/sizeof *actual;n++)
      expected[n]=actual[n]=(rnd()*11)&0xffffff;
    for(int y=y0;y<y1;y+=step)for(int x=d.l;x<d.r;x++){
      int sx=(q.u+(x-d.l)*q.du)>>16,sy=(q.v+(y-d.t)*q.dv)>>16;
      unsigned ph=((sx&1)^mirror)|((sy&1)<<1);
      sx>>=1;sy>>=1;
      if((unsigned)sx>=(unsigned)input.w||(unsigned)sy>=(unsigned)h)continue;
      if(mirror)sx=w-1-sx;
      if(wrap)sx=(sx+input.origin)%w;
      if((unsigned)(sx-left)>=width||(unsigned)(sy-top)>=height)continue;
      const unsigned idx=source+ph*area+(sy-top)*width+(sx-left);
      uint32_t c=pal[(bank[idx>>2]>>(8*(idx&3)))&255];
      unsigned at=(y/step)*STRIP_WIDTH+x;
      if(c>>24)expected[at]=shade(expected[at],c,d.v,d.h,d.w);
    }
    transition_active=(mode==2);detail_clear();filter_mode=0;
    paint_texture(actual,&d,&q,y0,y1,step);
    assert(!memcmp(actual,expected,sizeof actual));
    ++reads[mode];if(d.r-d.l>=2)++pair_cases;if(!(area&3)&&d.r-d.l>=8)++group_cases;
    for(unsigned n=0;n<sizeof actual/sizeof *actual;n++)hash=hash*33+actual[n];
  }
  // A zero word may be an injected transient line-read failure. The
  // first phase pixel is transparent and subsequent pixels must retry.
  for(unsigned mirror=0;mirror<2;++mirror) {
    const unsigned source=32768u+4096u*mirror;
    for(unsigned k=0;k<256;k++)bank[source/4+k]=0x01010101u;
    pal[0]=0;pal[1]=0xff123456u;
    bounds[0]=EXTERNAL_TEST+source;bounds[1]=16u<<16;bounds[2]=16u<<16;
    Art tile={.frames=1,.w=16,.h=16,.detail=bounds,.detail_palette=pal};
    FilterImage input={.art=&tile,.w=16,.h=16,.mirror=mirror};
    Texture q={.u=0,.v=0,.du=65536,.dv=65536};
    __builtin_memcpy(q.source,&input,sizeof q.source);
    Draw d={.l=0,.r=32,.t=0,.b=1,.v=256,.w=256};
    for(unsigned x=0;x<STRIP_WIDTH;x++)actual[x]=0x010203u;
    fail_at=EXTERNAL_TEST+source+mirror*256u;fail_count=0;
    transition_active=1;detail_clear();filter_mode=0;
    paint_texture(actual,&d,&q,0,1,1);
    assert(fail_count>=2);
    assert(actual[0]==0x010203u);
    for(unsigned x=1;x<32;x++)assert(actual[x]==0x123456u);
    fail_at=0;
  }
  printf("Paired sampler exact: %u mapped, %u borrowed-or-streamed, %u uncached; %u pair-width, %u congruent group-width cases; checksum %08x\n",
         reads[0],reads[1],reads[2],pair_cases,group_cases,hash);
}
