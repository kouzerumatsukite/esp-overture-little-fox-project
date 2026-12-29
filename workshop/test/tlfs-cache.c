// Read-only cache model: synthetic flash containing the actual exported TLFM.
#include "tlfs-cache.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct { uint8_t *p; uint32_t n, fail, reads; } Mem;
static int rd(void *ctx,uint32_t off,void *dst,uint32_t n) {
  Mem *m=ctx;
  assert(off<=m->n && n<=m->n-off && n<=TLFS_READ_CHUNK);
  ++m->reads;
  if (off<=m->fail && m->fail-off<n) return 0;
  memcpy(dst,m->p+off,n); return 1;
}
int main(int argc,char **argv) {
  assert(argc==2);
  FILE *f=fopen(argv[1],"rb"); assert(f && !fseek(f,0,SEEK_END));
  long n=ftell(f); assert(n>=64 && (unsigned long)n<=TLFS_LAYOUT_PACK_MAX);
  rewind(f);
  Mem movie={malloc((size_t)n),(uint32_t)n,UINT32_MAX,0};
  Mem flash={malloc(TLFS_LAYOUT_FLASH_BYTES),TLFS_LAYOUT_FLASH_BYTES,UINT32_MAX,0};
  assert(movie.p && flash.p && fread(movie.p,1,(size_t)n,f)==(size_t)n);
  fclose(f); memset(flash.p,255,flash.n);
  TlfsSource src={&movie,rd,movie.n}, raw={&flash,rd,flash.n};
  uint8_t p[TLFS_READ_CHUNK],q[TLFS_READ_CHUNK],saved[TLFS_CACHE_HEADER_BYTES];
  TlfsSourceInfo info={0},found={0};
  TlfsCache cache={0};
  assert(tlfs_source_probe(&src,TLFS_LAYOUT_PACK_MAX,p,&info)==TLFS_SOURCE_OK);
  uint8_t *header=flash.p+TLFS_LAYOUT_CACHE_START,*data=flash.p+TLFS_LAYOUT_DATA_START;
  assert(tlfs_cache_probe(&raw,TLFS_LAYOUT_FW_END,p,&cache,&found)==TLFS_CACHE_UNCOMMITTED);
  assert(!cache.bytes && !found.bytes);
  assert(tlfs_cache_header(header,&info,0));
  memcpy(data,movie.p,movie.n);
  assert(tlfs_cache_probe(&raw,TLFS_LAYOUT_FW_END,p,&cache,&found)==TLFS_CACHE_UNCOMMITTED);
  assert(tlfs_cache_header(saved,&info,1));
  // Every incomplete final-marker bit pattern: clear at most all but one of
  // the bits that the complete marker would clear from erased flash.
  for (unsigned bit=0;bit<32;++bit) if (!(TLFS_CACHE_COMMIT&(1u<<bit))) {
    memcpy(header,saved,sizeof saved);
    header[60+bit/8]|=(uint8_t)(1u<<(bit%8));
    assert(tlfs_cache_probe(&raw,TLFS_LAYOUT_FW_END,p,&cache,&found)==TLFS_CACHE_UNCOMMITTED);
  }
  memcpy(header,saved,sizeof saved);
  assert(tlfs_cache_probe(&raw,TLFS_LAYOUT_FW_END,p,&cache,&found)==TLFS_CACHE_OK);
  assert(found.bytes==info.bytes && found.checksum==info.checksum);
  TlfsSource cached=tlfs_cache_source(&cache);
  assert(tlfs_source_equal(&src,&cached,p,q)==1);
  for (unsigned i=0;i<60;++i) {
    header[i]^=1;
    assert(tlfs_cache_probe(&raw,TLFS_LAYOUT_FW_END,p,&cache,&found)==TLFS_CACHE_METADATA);
    header[i]^=1;
  }
  TlfsSourceInfo wrong=info; wrong.checksum^=1;
  assert(tlfs_cache_header(header,&wrong,1));
  assert(tlfs_cache_probe(&raw,TLFS_LAYOUT_FW_END,p,&cache,&found)==TLFS_CACHE_CONTENT);
  memcpy(header,saved,sizeof saved);
  data[movie.n-1]^=1;
  assert(tlfs_source_equal(&src,&cached,p,q)==0);
  assert(tlfs_cache_probe(&raw,TLFS_LAYOUT_FW_END,p,&cache,&found)==TLFS_CACHE_CONTENT);
  data[movie.n-1]^=1;
  flash.fail=TLFS_LAYOUT_DATA_START+movie.n-1;
  assert(tlfs_source_equal(&src,&cached,p,q)==-1);
  assert(tlfs_cache_probe(&raw,TLFS_LAYOUT_FW_END,p,&cache,&found)==TLFS_CACHE_IO);
  flash.fail=UINT32_MAX;
  unsigned before=flash.reads;
  assert(tlfs_cache_probe(&raw,TLFS_LAYOUT_FW_END+1,p,&cache,&found)==TLFS_CACHE_GEOMETRY);
  assert(flash.reads==before);
  assert(cache.bytes==info.bytes && found.checksum==info.checksum);
  assert(tlfs_cache_probe(&raw,TLFS_LAYOUT_FW_END,p,&cache,&found)==TLFS_CACHE_OK);
  puts("TLFC: erased/torn marker, metadata CRC, content corruption, exact comparison, read failure and geometry gates passed");
  free(movie.p); free(flash.p); return 0;
}
