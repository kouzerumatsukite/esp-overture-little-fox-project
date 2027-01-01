// Host-only fault-injection harness. The semantic callback is a TEST DOUBLE:
// it recognizes the exact expected fixture and is not a real movie validator.
#include "stage-model.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define START TLFS_LAYOUT_CACHE_START
#define DATA TLFS_LAYOUT_DATA_START
#define END TLFS_LAYOUT_CACHE_END
#define FLASH TLFS_LAYOUT_FLASH_BYTES
#define SECTOR TLFS_LAYOUT_SECTOR

typedef struct { uint8_t *p; uint32_t n; } Mem;
typedef struct {
  Mem mem;
  unsigned ops, reads, cut, read_cut, part, silent;
} Flash;
typedef struct { const Mem *expected; unsigned calls; int allow; } Gate;
typedef struct { Mem mem; unsigned reads, fail; } Input;
static int mr(void *ctx,uint32_t off,void *dst,uint32_t n) {
  Mem *m=ctx;
  assert(n<=TLFS_READ_CHUNK && off<=m->n && n<=m->n-off);
  memcpy(dst,m->p+off,n);
  return 1;
}
static int input_read(void *ctx,uint32_t off,void *dst,uint32_t n) {
  Input *in=ctx;
  if (++in->reads==in->fail) return 0;
  return mr(&in->mem,off,dst,n);
}
static int fr(void *ctx,uint32_t off,void *dst,uint32_t n) {
  Flash *f=ctx;
  assert(off>=START && off<=END && n<=END-off);
  if (++f->reads==f->read_cut) return 0;
  return mr(&f->mem,off,dst,n);
}
static unsigned partial(Flash *f,unsigned n) {
  if (++f->ops!=f->cut) return n;
  if (f->part==0) return 0;
  if (f->part==1) return n/2;
  return n;
}
static int er(void *ctx,uint32_t off) {
  Flash *f=ctx;
  assert(off>=START && off<=END-SECTOR && off%SECTOR==0);
  unsigned n=partial(f,SECTOR);
  memset(f->mem.p+off,255,n);
  return f->ops!=f->cut || f->silent;
}
static int pg(void *ctx,uint32_t off,const void *src,uint32_t n) {
  Flash *f=ctx; const uint8_t *p=src;
  assert(off>=START && off<=END && n<=END-off && !(off&3) && !(n&3));
  assert(n<=TLFS_READ_CHUNK-off%TLFS_READ_CHUNK);
  unsigned count=partial(f,n);
  for (unsigned i=0;i<count;++i) {
    assert((f->mem.p[off+i]&p[i])==p[i]); // NOR: never set a zero to one.
    f->mem.p[off+i]&=p[i];
  }
  return f->ops!=f->cut || f->silent;
}
static int semantic(void *ctx,const TlfsSource *src) {
  Gate *g=ctx; ++g->calls;
  if (!g->allow || src->bytes!=g->expected->n) return 0;
  uint8_t tmp[TLFS_READ_CHUNK];
  for (uint32_t off=0;off<src->bytes;) {
    uint32_t n=src->bytes-off; if (n>sizeof tmp) n=sizeof tmp;
    if (src->read_at(src->ctx,off,tmp,n)!=1 || memcmp(tmp,g->expected->p+off,n)) return 0;
    off+=n;
  }
  return 1;
}
static Mem load(const char *path) {
  FILE *f=fopen(path,"rb"); assert(f && !fseek(f,0,SEEK_END)); long n=ftell(f);
  assert(n>=64 && (unsigned long)n<=TLFS_LAYOUT_PACK_MAX);
  rewind(f); Mem m={malloc((size_t)n),(uint32_t)n};
  assert(m.p && fread(m.p,1,(size_t)n,f)==(size_t)n); fclose(f);
  return m;
}
static uint32_t crc(const uint8_t *p,uint32_t n,uint32_t skip) {
  uint32_t c=UINT32_MAX;
  for (uint32_t i=0;i<n;++i) {
    c^=(i>=skip && i-skip<4)?0:p[i];
    for (unsigned b=0;b<8;++b) c=(c>>1)^(0xedb88320u & (0u-(c&1u)));
  }
  return ~c;
}
static void put(uint8_t *p,uint32_t n) {
  for (unsigned i=0;i<4;++i) p[i]=(uint8_t)(n>>(i*8));
}
static Mem fixture(unsigned seed, unsigned padding) {
  static const char tags[][5]={"META","ARTS","PART","ROLE","WRLD","TIME","STRY","SCEN","PLAY","SONG"};
  static const uint32_t strides[]={64,24,20,16,32,32,64,96,32,8};
  static const uint32_t counts[]={1,0,0,0,1,1,1,0,0,0};
  uint32_t n=64+24*10+16*10+64+32+32+64+padding;
  Mem m={calloc(1,n),n}; assert(m.p);
  memcpy(m.p,"TLFM",4);
  uint32_t head[]={1,64,n,64,10,24,0,0,128,48,1000+seed,256};
  for (unsigned i=0;i<sizeof head/sizeof *head;++i) put(m.p+4+4*i,head[i]);
  uint32_t at=64+24*10;
  for (unsigned i=0;i<10;++i) {
    uint32_t bytes=16+counts[i]*strides[i]+(i==1?padding:0);
    uint8_t *e=m.p+64+i*24,*s=m.p+at;
    memcpy(e,tags[i],4); put(e+4,1); put(e+8,at); put(e+12,bytes); put(e+16,counts[i]);
    put(s,1); put(s+4,strides[i]); put(s+8,counts[i]); put(s+12,at+16);
    for (uint32_t k=16;k<bytes;++k) s[k]=(uint8_t)(seed*31+i*7+k);
    put(e+20,crc(s,bytes,UINT32_MAX)); at+=bytes;
  }
  assert(at==n); put(m.p+52,crc(m.p,n,52)); return m;
}
static void reset(Flash *f,const uint8_t *initial) {
  memcpy(f->mem.p,initial,FLASH);
  f->ops=f->reads=f->cut=f->read_cut=f->part=f->silent=0;
}
static int classify(Flash *f, const Mem *old,const Mem *newer,TlfsStageWork *w) {
  TlfsSource raw={f,fr,FLASH}; TlfsCache cache;
  TlfsSourceInfo info;
  unsigned save=f->read_cut; f->read_cut=0;
  TlfsCacheResult r=tlfs_cache_probe(&raw,START,w->first,&cache,&info);
  f->read_cut=save;
  if (r!=TLFS_CACHE_OK) return 0;
  if (info.bytes==old->n && !memcmp(f->mem.p+DATA,old->p,old->n)) return 1;
  if (info.bytes==newer->n && !memcmp(f->mem.p+DATA,newer->p,newer->n)) return 2;
  assert(!"committed hybrid/corrupt movie"); return -1;
}
static void outside(Flash *f,const uint8_t *initial,uint32_t incoming) {
  uint32_t untouched=DATA+(incoming+SECTOR-1)/SECTOR*SECTOR;
  assert(!memcmp(f->mem.p,initial,START));
  assert(!memcmp(f->mem.p+untouched,initial+untouched,FLASH-untouched));
}
int main(int argc,char **argv) {
  assert(argc==1 || argc==2);
  Mem old=fixture(1,SECTOR), newer=fixture(2,2*SECTOR);
  Flash f={{malloc(FLASH),FLASH},0,0,0,0,0,0}; uint8_t *initial=malloc(FLASH);
  assert(f.mem.p && initial); memset(initial,0x35,FLASH);
  memset(initial+START,255,END-START);
  TlfsStageWork w; TlfsStageStats stats;
  Input input={newer,0,0};
  TlfsSource src={&input,input_read,newer.n}, old_src={&old,mr,old.n};
  TlfsSourceInfo info;
  assert(tlfs_source_probe(&old_src,TLFS_LAYOUT_PACK_MAX,w.first,&info)==TLFS_SOURCE_OK);
  assert(tlfs_cache_header(initial+START,&info,1));
  memcpy(initial+DATA,old.p,old.n);
  // Non-erased garbage in every other cache byte tests the erase ranges.
  memset(initial+DATA+old.n,0x35,END-DATA-old.n);
  Gate gate={&newer,0,1};
  TlfsStageFlash t={{&f,fr,FLASH},er,pg,START,1,0};
  reset(&f,initial);
  assert(tlfs_stage_model(&t,&src,semantic,&gate,&w,&stats)==TLFS_STAGE_OK);
  unsigned ops=f.ops,reads=f.reads,source_reads=input.reads;
  assert(stats.erased==1+(newer.n+SECTOR-1)/SECTOR && ops==stats.erased+stats.programmed);
  assert(classify(&f,&old,&newer,&w)==2); outside(&f,initial,newer.n);
  for (uint32_t i=DATA+newer.n;i<DATA+(newer.n+SECTOR-1)/SECTOR*SECTOR;++i)
    assert(f.mem.p[i]==255);
  f.ops=0;
  assert(tlfs_stage_model(&t,&src,semantic,&gate,&w,&stats)==TLFS_STAGE_REUSED && !f.ops && stats.reused);
  // Denied/invalid/geometry/old cache read error must preserve every byte.
  reset(&f,initial); gate.allow=0;
  assert(tlfs_stage_model(&t,&src,semantic,&gate,&w,&stats)==TLFS_STAGE_SEMANTIC && !f.ops);
  gate.allow=1; t.authorized=0;
  assert(tlfs_stage_model(&t,&src,semantic,&gate,&w,&stats)==TLFS_STAGE_DENIED && !f.ops);
  t.authorized=1; t.fw_end=START+1;
  assert(tlfs_stage_model(&t,&src,semantic,&gate,&w,&stats)==TLFS_STAGE_GEOMETRY && !f.ops);
  t.fw_end=START;
  assert(tlfs_stage_model(&t,&src,NULL,&gate,&w,&stats)==TLFS_STAGE_DENIED && !f.ops);
  newer.p[newer.n-1]^=1;
  assert(tlfs_stage_model(&t,&src,semantic,&gate,&w,&stats)==TLFS_STAGE_SOURCE && !f.ops);
  newer.p[newer.n-1]^=1;
  f.read_cut=1;
  assert(tlfs_stage_model(&t,&src,semantic,&gate,&w,&stats)==TLFS_STAGE_IO && !f.ops);
  assert(!memcmp(initial,f.mem.p,FLASH));
  // Interrupt each erase/program after zero, half or all bytes. On reboot only
  // an intact old or new movie may be committed, never a partially copied one.
  for (unsigned op=1;op<=ops;++op) for (unsigned part=0;part<3;++part) {
    reset(&f,initial); f.cut=op; f.part=part;
    assert(tlfs_stage_model(&t,&src,semantic,&gate,&w,&stats)!=TLFS_STAGE_OK);
    int state=classify(&f,&old,&newer,&w);
    if (state==1) assert(op==1); // partial erase may leave the old marker.
    if (state==2) assert(op==ops && part==2);
    outside(&f,initial,newer.n);
    f.cut=0;
    TlfsStageResult r=tlfs_stage_model(&t,&src,semantic,&gate,&w,&stats);
    assert(r==(state==2?TLFS_STAGE_REUSED:TLFS_STAGE_OK));
    assert(classify(&f,&old,&newer,&w)==2);
  }
  // Each read failure in a successful transaction: safe refusal or a fully
  // copied new cache if the failure came after the final commit.
  for (unsigned read=1;read<=reads;++read) {
    reset(&f,initial); f.read_cut=read;
    assert(tlfs_stage_model(&t,&src,semantic,&gate,&w,&stats)!=TLFS_STAGE_OK);
    classify(&f,&old,&newer,&w); outside(&f,initial,newer.n);
  }
  // Inject errors in the authoritative source too, including preflight,
  // semantic gate, copy and final comparison. No failed read can commit a
  // partial destination, and the input fixture is never modified.
  for (unsigned read=1;read<=source_reads;++read) {
    reset(&f,initial); input.reads=0; input.fail=read;
    assert(tlfs_stage_model(&t,&src,semantic,&gate,&w,&stats)!=TLFS_STAGE_OK);
    assert(classify(&f,&old,&newer,&w)!=2); outside(&f,initial,newer.n);
  }
  input.fail=0;
  // Silent incomplete erase or program must be caught by readback.
  reset(&f,initial); f.cut=1; f.part=0; f.silent=1;
  assert(tlfs_stage_model(&t,&src,semantic,&gate,&w,&stats)==TLFS_STAGE_VERIFY && f.ops==1);
  reset(&f,initial); f.cut=ops; f.part=1; f.silent=1;
  assert(tlfs_stage_model(&t,&src,semantic,&gate,&w,&stats)==TLFS_STAGE_VERIFY && classify(&f,&old,&newer,&w)==0);
  printf("R5 host model: %u write/erase cut points x 3, %u flash and %u source read failures, retries, silent failures and zero-write reuse passed\n",ops,reads,source_reads);
  // One byte of a movie edited: only the sectors that it changes are written (the byte, and the two checksums at the
  // start), and a cut at any point is repaired by the next start all the same.
  Mem before=fixture(4,12*SECTOR), after=fixture(4,12*SECTOR);
  after.p[7*SECTOR+11]^=8;
  for (unsigned i=0;i<10;++i) {
    uint8_t *q=after.p+64+24*i;
    const uint32_t at=(uint32_t)q[8]|(uint32_t)q[9]<<8|(uint32_t)q[10]<<16, n=(uint32_t)q[12]|(uint32_t)q[13]<<8|(uint32_t)q[14]<<16;
    put(q+20,crc(after.p+at,n,UINT32_MAX));
  }
  put(after.p+52,crc(after.p,after.n,52));
  TlfsSource was={&before,mr,before.n}, edited={&after,mr,after.n};
  uint8_t *held=malloc(FLASH); assert(held);
  gate.expected=&before; reset(&f,initial);
  assert(tlfs_stage_model(&t,&was,semantic,&gate,&w,&stats)==TLFS_STAGE_OK);
  memcpy(held,f.mem.p,FLASH); gate.expected=&after; reset(&f,held);
  assert(tlfs_stage_model(&t,&edited,semantic,&gate,&w,&stats)==TLFS_STAGE_OK);
  assert(stats.erased==3 && stats.kept==(after.n+SECTOR-1)/SECTOR-2 && classify(&f,&before,&after,&w)==2);
  const unsigned few=f.ops;
  for (unsigned op=1;op<=few;++op) for (unsigned part=0;part<3;++part) {
    reset(&f,held); f.cut=op; f.part=part;
    assert(tlfs_stage_model(&t,&edited,semantic,&gate,&w,&stats)!=TLFS_STAGE_OK);
    const int state=classify(&f,&before,&after,&w);
    if (state==1) assert(op==1);
    if (state==2) assert(op==few && part==2);
    f.cut=0;
    assert(tlfs_stage_model(&t,&edited,semantic,&gate,&w,&stats)==(state==2?TLFS_STAGE_REUSED:TLFS_STAGE_OK));
    assert(classify(&f,&before,&after,&w)==2);
  }
  printf("One byte edited: 3 of %u sectors rewritten, %u cut points x 3 passed\n",(after.n+SECTOR-1)/SECTOR+1,few);
  free(held); free(before.p); free(after.p); gate.expected=&newer;
  // Full slot and first out-of-range byte count; no write to the neighboring
  // reserved region or LittleFS. Exercise the upper address rather than
  // relying only on a small movie.
  const uint32_t overhead=newer.n-2*SECTOR;
  Mem maximum=fixture(3,TLFS_LAYOUT_PACK_MAX-overhead);
  assert(maximum.n==TLFS_LAYOUT_PACK_MAX);
  TlfsSource biggest={&maximum,mr,maximum.n}; gate.expected=&maximum;
  reset(&f,initial);
  assert(tlfs_stage_model(&t,&biggest,semantic,&gate,&w,&stats)==TLFS_STAGE_OK);
  assert(classify(&f,&old,&maximum,&w)==2); outside(&f,initial,maximum.n);
  printf("Maximum slot: %u bytes, %u sector erases, %u program calls\n",maximum.n,stats.erased,stats.programmed);
  biggest.bytes+=4; f.ops=0;
  assert(tlfs_stage_model(&t,&biggest,semantic,&gate,&w,&stats)==TLFS_STAGE_GEOMETRY && !f.ops);
  free(maximum.p);
  if (argc==2) {
    Mem actual=load(argv[1]); TlfsSource show={&actual,mr,actual.n}; gate.expected=&actual;
    reset(&f,initial);
    assert(tlfs_stage_model(&t,&show,semantic,&gate,&w,&stats)==TLFS_STAGE_OK);
    assert(classify(&f,&old,&actual,&w)==2);
    outside(&f,initial,actual.n);
    printf("Actual TLFM byte-copy: %u bytes, %u sectors erased, %u program calls\n",actual.n,stats.erased,stats.programmed);
    f.ops=0;
    assert(tlfs_stage_model(&t,&show,semantic,&gate,&w,&stats)==TLFS_STAGE_REUSED && !f.ops);
    free(actual.p);
  }
  free(initial); free(f.mem.p); free(old.p); free(newer.p);
  return 0;
}
