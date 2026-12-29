#include "tlfs-cache.h"
#include <stddef.h>

static uint32_t le(const uint8_t *p) {
  return (uint32_t)p[0] | (uint32_t)p[1]<<8 | (uint32_t)p[2]<<16 | (uint32_t)p[3]<<24;
}
static void put(uint8_t *p, uint32_t v) {
  for (unsigned i=0;i<4;++i) p[i]=(uint8_t)(v>>(8*i));
}
static uint32_t header_crc(const uint8_t *p) {
  uint32_t crc=0xffffffffu;
  for (unsigned i=0;i<TLFS_CACHE_MARKER_OFFSET;++i) {
    crc ^= (i>=24u && i<28u) ? 0u : p[i];
    for (unsigned b=0;b<8;++b) crc=(crc>>1)^(0xedb88320u & (0u-(crc&1u)));
  }
  return ~crc;
}
int tlfs_cache_header(uint8_t p[TLFS_CACHE_HEADER_BYTES],
                      const TlfsSourceInfo *info, int committed) {
  if (!p || !info || info->bytes<64u || (info->bytes&3u) ||
      info->bytes>TLFS_LAYOUT_PACK_MAX) return 0;
  for (unsigned i=0;i<TLFS_CACHE_HEADER_BYTES;++i) p[i]=0;
  put(p,TLFS_CACHE_MAGIC); put(p+4,TLFS_CACHE_VERSION);
  put(p+8,TLFS_CACHE_HEADER_BYTES); put(p+12,TLFS_CACHE_LAYOUT_ID);
  put(p+16,info->bytes); put(p+20,info->checksum);
  put(p+24,header_crc(p));
  put(p+TLFS_CACHE_MARKER_OFFSET,committed?TLFS_CACHE_COMMIT:UINT32_MAX);
  return 1;
}
static int read_exact(const TlfsSource *s,uint32_t off,void *dst,uint32_t n) {
  return s && s->read_at && off<=s->bytes && n<=s->bytes-off &&
    n<=TLFS_READ_CHUNK && s->read_at(s->ctx,off,dst,n)==1;
}
static int cache_read(void *ctx,uint32_t off,void *dst,uint32_t n) {
  TlfsCache *c=ctx;
  if (!c || c->bytes>TLFS_LAYOUT_PACK_MAX || off>c->bytes || n>c->bytes-off)
    return 0;
  return read_exact(&c->flash,TLFS_LAYOUT_DATA_START+off,dst,n);
}
TlfsSource tlfs_cache_source(TlfsCache *cache) {
  return (TlfsSource){cache,cache_read,cache?cache->bytes:0u};
}
TlfsCacheResult tlfs_cache_probe(const TlfsSource *flash,uint32_t fw_end,
                                uint8_t p[TLFS_READ_CHUNK],
                                TlfsCache *cache,TlfsSourceInfo *info) {
  if (!flash || !p || !cache || !info ||
      !tlfs_layout_candidate_fits(flash->bytes,fw_end,64u))
    return TLFS_CACHE_GEOMETRY;
  if (!read_exact(flash,TLFS_LAYOUT_CACHE_START,p,TLFS_CACHE_HEADER_BYTES))
    return TLFS_CACHE_IO;
  if (le(p+TLFS_CACHE_MARKER_OFFSET)!=TLFS_CACHE_COMMIT)
    return TLFS_CACHE_UNCOMMITTED;
  if (le(p)!=TLFS_CACHE_MAGIC || le(p+4)!=TLFS_CACHE_VERSION ||
      le(p+8)!=TLFS_CACHE_HEADER_BYTES || le(p+12)!=TLFS_CACHE_LAYOUT_ID ||
      le(p+24)!=header_crc(p)) return TLFS_CACHE_METADATA;
  for (unsigned i=28;i<TLFS_CACHE_MARKER_OFFSET;i+=4)
    if (le(p+i)) return TLFS_CACHE_METADATA;
  uint32_t n=le(p+16),checksum=le(p+20);
  if (!tlfs_layout_candidate_fits(flash->bytes,fw_end,n)) return TLFS_CACHE_METADATA;
  TlfsCache candidate={*flash,n};
  TlfsSource source=tlfs_cache_source(&candidate);
  TlfsSourceInfo found;
  TlfsSourceResult result=tlfs_source_probe(&source,TLFS_LAYOUT_PACK_MAX,p,&found);
  if (result==TLFS_SOURCE_IO) return TLFS_CACHE_IO;
  if (result!=TLFS_SOURCE_OK || found.checksum!=checksum) return TLFS_CACHE_CONTENT;
  *cache=candidate; *info=found;
  return TLFS_CACHE_OK;
}
int tlfs_source_equal(const TlfsSource *a,const TlfsSource *b,
                      uint8_t p[TLFS_READ_CHUNK],uint8_t q[TLFS_READ_CHUNK]) {
  if (!a || !b || !a->read_at || !b->read_at || !p || !q || p==q) return -1;
  if (a->bytes!=b->bytes) return 0;
  for (uint32_t off=0;off<a->bytes;) {
    uint32_t n=a->bytes-off;
    if (n>TLFS_READ_CHUNK) n=TLFS_READ_CHUNK;
    if (!read_exact(a,off,p,n) || !read_exact(b,off,q,n)) return -1;
    for (uint32_t i=0;i<n;++i) if (p[i]!=q[i]) return 0;
    off+=n;
  }
  return 1;
}
