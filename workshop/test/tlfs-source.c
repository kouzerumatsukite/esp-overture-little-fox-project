// Host-only test against the canonical exported movie. No heap allocation for the probe.
#include "tlfs-source.h"
#include "tlfs-layout.h"
#include <assert.h>
#include <stdio.h>
#include <limits.h>
#include <string.h>

typedef struct { FILE *f; uint32_t bytes, calls, fail_at, flip_at; } TestFile;
static int rd(void *ctx, uint32_t off, void *dst, uint32_t n) {
  TestFile *f=ctx;
  assert(n<=TLFS_READ_CHUNK && off<=f->bytes && n<=f->bytes-off);
  ++f->calls;
  if (off<=f->fail_at && f->fail_at-off<n) return 0;
  if (fseek(f->f,(long)off,SEEK_SET) || fread(dst,1,n,f->f)!=n) return 0;
  if (off<=f->flip_at && f->flip_at-off<n) ((uint8_t*)dst)[f->flip_at-off]^=1;
  return 1;
}
int main(int argc, char **argv) {
  assert(argc==2);
  FILE *f=fopen(argv[1],"rb"); assert(f && !fseek(f,0,SEEK_END));
  long n=ftell(f); assert(n>64 && (unsigned long)n<=UINT32_MAX);
  TestFile tf={f,(uint32_t)n,0,UINT32_MAX,UINT32_MAX};
  TlfsSource s={&tf,rd,tf.bytes};
  uint8_t scratch[TLFS_READ_CHUNK];
  TlfsSourceInfo info={0};
  assert(tlfs_source_probe(&s,TLFS_LAYOUT_PACK_MAX,scratch,&info)==TLFS_SOURCE_OK);
  assert(info.bytes==s.bytes && info.sections>=10);
  const TlfsSourceInfo good=info;
  unsigned reads=tf.calls;
  tf.calls=0;
  assert(tlfs_source_probe(&s,s.bytes-1,scratch,&info)==TLFS_SOURCE_SIZE && !tf.calls);
  assert(info.bytes==good.bytes && info.checksum==good.checksum && info.sections==good.sections);
  tf.fail_at=0;
  assert(tlfs_source_probe(&s,TLFS_LAYOUT_PACK_MAX,scratch,&info)==TLFS_SOURCE_IO);
  tf.fail_at=s.bytes-1;
  assert(tlfs_source_probe(&s,TLFS_LAYOUT_PACK_MAX,scratch,&info)==TLFS_SOURCE_IO);
  tf.fail_at=UINT32_MAX; tf.flip_at=0;
  assert(tlfs_source_probe(&s,TLFS_LAYOUT_PACK_MAX,scratch,&info)==TLFS_SOURCE_HEADER);
  tf.flip_at=68; // first required directory entry marked optional
  assert(tlfs_source_probe(&s,TLFS_LAYOUT_PACK_MAX,scratch,&info)==TLFS_SOURCE_DIRECTORY);
  tf.flip_at=52;
  assert(tlfs_source_probe(&s,TLFS_LAYOUT_PACK_MAX,scratch,&info)==TLFS_SOURCE_CHECKSUM);
  tf.flip_at=UINT32_MAX;
  // A false file length cannot authorize out-of-bounds reads.
  s.bytes-=4;
  assert(tlfs_source_probe(&s,TLFS_LAYOUT_PACK_MAX,scratch,&info)==TLFS_SOURCE_HEADER);
  assert(info.bytes==good.bytes && info.checksum==good.checksum && info.sections==good.sections);
  assert(tlfs_layout_candidate_fits(0x400000u,0x40000u,good.bytes));
  assert(!tlfs_layout_candidate_fits(0x200000u,0x40000u,good.bytes));
  assert(!tlfs_layout_candidate_fits(0x400000u,0x40001u,good.bytes));
  assert(tlfs_layout_candidate_fits(0x400000u,0x40000u,TLFS_LAYOUT_PACK_MAX));
  assert(!tlfs_layout_candidate_fits(0x400000u,0x40000u,TLFS_LAYOUT_PACK_MAX+4));
  printf("TLFS preflight: %u bytes, %u sections, %u bounded reads; size, I/O, CRC and geometry gates passed\n",
         good.bytes,good.sections,reads);
  fclose(f); return 0;
}
