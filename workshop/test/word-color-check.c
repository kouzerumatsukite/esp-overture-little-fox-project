#include <stdint.h>
#include <assert.h>
#include <stdio.h>
#include "filter.h"
static uint32_t random_state=1;
static uint32_t rnd(void){random_state=random_state*1664525u+1013904223u;return random_state;}
static int trim(int v){return v<0?0:v>255?255:v;}
static unsigned ch(uint32_t a,unsigned s){return (a>>s)&255u;}
static uint32_t ref_mix(uint32_t a,uint32_t b,int n,int d){
 uint32_t p=0;
 for(unsigned s=0;s<24;s+=8){int u=ch(a,s),v=ch(b,s);p|=(uint32_t)trim(u+(v-u)*n/d)<<s;}
 return p;
}
static uint32_t ref_scale(uint32_t a,int n){uint32_t p=0;for(unsigned s=0;s<24;s+=8)p|=(uint32_t)trim((int)ch(a,s)*n/256)<<s;return p;}
static uint32_t ref_add(uint32_t a,int n){uint32_t p=0;for(unsigned s=0;s<24;s+=8)p|=(uint32_t)trim((int)ch(a,s)+n)<<s;return p;}
static uint32_t ref_avg(uint32_t a,uint32_t b,uint32_t c,uint32_t d){uint32_t p=0;for(unsigned s=0;s<24;s+=8)p|=((ch(a,s)+ch(b,s)+ch(c,s)+ch(d,s))/4)<<s;return p;}
static uint32_t ref_paint(uint32_t old,uint32_t sample,int light,int white,int opacity){
 uint32_t p=0; int alpha=(sample>>24)*opacity;
 for(unsigned s=0;s<24;s+=8){ int v=ch(sample,s),u=ch(old,s),lit=trim((v+(255-v)*white/255)*light/256);p|=(uint32_t)trim(u+(lit-u)*alpha/(255*256))<<s; }
 return p;
}
int main(void){
 // Every byte pair, every Q8 blend weight; cross-lane values intentionally differ.
 for(unsigned a=0;a<256;a++)for(unsigned b=0;b<256;b++)for(unsigned n=0;n<=256;n++){
  uint32_t x=(a<<16)|((255-a)<<8)|b,y=(b<<16)|((255-b)<<8)|a;
  assert(rgb888_mix256(x,y,n)==ref_mix(x,y,n,256));
 }
 for(unsigned i=0;i<1000000;i++){
  uint32_t a=rnd()&0xffffffu,b=rnd(),c=rnd(),d=rnd();int n=rnd()%257,light=(int)(rnd()%400)-32,opacity=rnd()%257,white=rnd()%256;
  assert(rgb888_mix(a,b,n,256)==ref_mix(a,b,n,256));
  assert(rgb888_scale(a,light)==ref_scale(a,light));
  assert(rgb888_add(a,light)==ref_add(a,light));
  assert(rgb888_avg4(a,b,c,d)==ref_avg(a,b,c,d));
  assert(rgb888_toward_gray(a,(int)(b&255),n,256)==ref_mix(a,(b&255)*0x10101u,n,256));
  assert(rgb888_paint(a,b,light,white,opacity)==ref_paint(a,b,light,white,opacity));
  b|=0xff000000u;
  assert(rgb888_paint(a,b,light,0,opacity)==ref_paint(a,b,light,0,opacity));
 }
 for(unsigned i=0;i<1000000;i++){
   int samples=(rnd()&1)?4:1;
   int coverage=(int)(rnd()%(255*256*samples+1)),sum=(int)(rnd()%((uint32_t)coverage*255+1));
   int old=(int)(rnd()&255u),opacity=(int)(rnd()%257);
   int64_t delta=(int64_t)sum-coverage*old;
   int want=old+(int)(delta*opacity/(255ll*256*256*samples));
   assert(filter_channel(old,sum,coverage,opacity,samples)==want);
 }
 puts("1,000,000 full-range filter cases exact.");
 puts("16,842,752 exhaustive blend cases and 1,000,000 mixed RGB operations exact.");
}
