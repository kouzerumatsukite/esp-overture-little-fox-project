#include "tlfs-source.h"
#include <stddef.h>

#define HEADER 64u
#define ENTRY 24u
#define PREFIX 16u
#define TAG(a,b,c,d) ((uint32_t)(a) | (uint32_t)(b)<<8 | (uint32_t)(c)<<16 | (uint32_t)(d)<<24)

static uint32_t le(const uint8_t *p) {
  return (uint32_t)p[0] | (uint32_t)p[1]<<8 | (uint32_t)p[2]<<16 | (uint32_t)p[3]<<24;
}
static int read_exact(const TlfsSource *s, uint32_t off, uint8_t *p, uint32_t n) {
  return off <= s->bytes && n <= s->bytes-off && n <= TLFS_READ_CHUNK &&
    s->read_at(s->ctx, off, p, n) == 1;
}
static int crc_range(const TlfsSource *s, uint32_t off, uint32_t n, uint32_t zero,
                     uint8_t *p, uint32_t *out) {
  uint32_t crc = 0xffffffffu;
  while (n) {
    uint32_t k = n > TLFS_READ_CHUNK ? TLFS_READ_CHUNK : n;
    if (!read_exact(s, off, p, k)) return 0;
    for (uint32_t i = 0; i < k; ++i) {
      uint32_t a = off+i;
      crc ^= (a >= zero && a-zero < 4u) ? 0u : p[i];
      for (unsigned b = 0; b < 8; ++b)
        crc = (crc >> 1) ^ (0xedb88320u & (0u-(crc & 1u)));
    }
    off += k; n -= k;
  }
  *out = ~crc;
  return 1;
}
typedef struct { uint32_t tag, stride; } Known;
static const Known known[] = {
  {TAG('M','E','T','A'),64}, {TAG('A','R','T','S'),24},
  {TAG('P','A','R','T'),20}, {TAG('R','O','L','E'),16},
  {TAG('W','R','L','D'),32}, {TAG('T','I','M','E'),32},
  {TAG('S','T','R','Y'),64}, {TAG('S','C','E','N'),96},
  {TAG('P','L','A','Y'),32}, {TAG('S','O','N','G'),8},
  {TAG('C','U','E','S'),12}, {TAG('D','O','T','S'),4}
};

TlfsSourceResult tlfs_source_probe(const TlfsSource *s, uint32_t max_bytes,
                                  uint8_t p[TLFS_READ_CHUNK], TlfsSourceInfo *info) {
  if (!s || !s->read_at || !p || !info || s->bytes < HEADER ||
      (s->bytes & 3u) || s->bytes > max_bytes) return TLFS_SOURCE_SIZE;
  if (!read_exact(s,0,p,HEADER)) return TLFS_SOURCE_IO;
  uint32_t count=le(p+20), checksum=le(p+52), crc;
  if (le(p)!=TAG('T','L','F','M') || le(p+4)!=1u || le(p+8)!=HEADER ||
      le(p+12)!=s->bytes || le(p+16)!=HEADER || !count ||
      count>TLFS_SOURCE_MAX_SECTIONS || le(p+24)!=ENTRY || le(p+28)>7u || le(p+32) ||
      le(p+36)!=128u || le(p+40)!=48u || le(p+48)!=256u ||
      le(p+56) || le(p+60)) return TLFS_SOURCE_HEADER;
  const uint32_t color=le(p+28)&1u, far=le(p+28)>>1&1u;   // MOVIE_FEATURE_RGBA: pictures and parts have palettes. MOVIE_FEATURE_FAR: a section DOTS, the last one
  uint32_t last=HEADER+count*ENTRY, seen=0, tags[TLFS_SOURCE_MAX_SECTIONS];
  if (last>s->bytes) return TLFS_SOURCE_DIRECTORY;
  for (uint32_t i=0; i<count; ++i) {
    if (!read_exact(s,HEADER+i*ENTRY,p,ENTRY)) return TLFS_SOURCE_IO;
    uint32_t tag=le(p), flags=le(p+4), off=le(p+8), n=le(p+12),
      records=le(p+16), expected=le(p+20);
    if (flags>1u || off<last || off>s->bytes || (off&3u) || (n&3u) ||
        n<PREFIX || n>s->bytes-off) return TLFS_SOURCE_DIRECTORY;
    for (uint32_t j=0; j<i; ++j) if (tags[j]==tag) return TLFS_SOURCE_DIRECTORY;
    tags[i]=tag;
    unsigned k=0;
    while (k<sizeof known/sizeof *known && known[k].tag!=tag) ++k;
    if (k==sizeof known/sizeof *known) {
      if (flags) return TLFS_SOURCE_DIRECTORY;
    } else {
      if (flags != (k != 10u)) return TLFS_SOURCE_DIRECTORY; // known required tags, CUES optional
      seen |= 1u<<k;
      const uint32_t stride=color && (k==1 || k==2) ? 28u : known[k].stride;
      if (!read_exact(s,off,p,PREFIX)) return TLFS_SOURCE_IO;
      if (le(p)!=1u || le(p+4)!=stride || le(p+8)!=records ||
          (records && (le(p+12)!=off+PREFIX || records>(n-PREFIX)/stride)))
        return TLFS_SOURCE_DIRECTORY;
      if ((k==0 || k==4 || k==5 || k==6) && records!=1u)
        return TLFS_SOURCE_DIRECTORY;
      if (k==11 && (!far || records || i+1u!=count))
        return TLFS_SOURCE_DIRECTORY;
    }
    if (!crc_range(s,off,n,UINT32_MAX,p,&crc)) return TLFS_SOURCE_IO;
    if (crc!=expected) return TLFS_SOURCE_CHECKSUM;
    last=off+n;
  }
  if ((seen & 0x3ffu)!=0x3ffu || (far && !(seen>>11&1u))) return TLFS_SOURCE_DIRECTORY;
  if (!crc_range(s,0,s->bytes,52u,p,&crc)) return TLFS_SOURCE_IO;
  if (crc!=checksum) return TLFS_SOURCE_CHECKSUM;
  *info=(TlfsSourceInfo){s->bytes,checksum,count};
  return TLFS_SOURCE_OK;
}
