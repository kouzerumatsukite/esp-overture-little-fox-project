#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include "fast-div.h"
static void check(int32_t n,int32_t d) {
  int32_t old=n%d;
  uint32_t wrapped=(uint32_t)(old<0?old+d:old);
  int32_t floor=n/d-(old<0);
  assert(rem_signed_word(n,(uint32_t)d)==old);
  assert(wrap_signed_word(n,(uint32_t)d)==wrapped);
  assert(floor_div_word(n,(uint32_t)d)==floor);
}
int main(void) {
  for(int n=-65536;n<=65536;n++)
    for(int d=1;d<=127;d++)check(n,d);
  const int32_t edges[]={INT32_MIN,INT32_MIN+1,-5761,-5760,-89,-88,-1,0,1,88,89,5760,5761,INT32_MAX};
  const int32_t divisors[]={1,2,3,5,60,88,96,127,170,255,256,5760,65535,INT32_MAX};
  for(unsigned i=0;i<sizeof edges/sizeof *edges;i++)for(unsigned j=0;j<sizeof divisors/sizeof *divisors;j++)check(edges[i],divisors[j]);
  uint32_t r=1;
  for(unsigned i=0;i<1000000;i++){r=r*1664525u+1013904223u;int32_t n=(int32_t)r;r=r*1664525u+1013904223u;int32_t d=(int32_t)((r>>1)|1u);check(n,d);}
  for(int first=-32;first<=320;first++)
    for(int begin=first;begin<=320;begin++)
      for(unsigned step=1;step<=2;step++){
        unsigned mask=step-1,shift=step==2;
        int aligned=begin+(int)((0u-(unsigned)(begin-first))&mask);
        assert(aligned==begin+((int)step-(begin-first)%(int)step)%(int)step);
        assert(((unsigned)(aligned-first)>>shift)==(unsigned)((aligned-first)/(int)step));
      }
  puts("Unsigned remainder, normalized wrap, floor division exact across 16.6M bounded + 1M random cases and INT32_MIN/MAX.");
}
