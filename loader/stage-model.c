#include "stage-model.h"
#include <string.h>
#define START TLFS_LAYOUT_CACHE_START
#define DATA TLFS_LAYOUT_DATA_START
#define END TLFS_LAYOUT_CACHE_END
#define SECTOR TLFS_LAYOUT_SECTOR
#define CHUNK TLFS_READ_CHUNK

static int read_exact(const TlfsSource *s, uint32_t at, void *dst, uint32_t n) {
  return s && s->read_at && n && n<=CHUNK && at<=s->bytes &&
    n<=s->bytes-at && s->read_at(s->ctx,at,dst,n)==1;
}
static int cache_bounds(uint32_t at, uint32_t n) {
  return at>=START && at<=END && n<=END-at && n && !(at&3u) && !(n&3u);
}
static TlfsStageResult erase(const TlfsStageFlash *t, uint32_t at,
                             TlfsStageWork *w, TlfsStageStats *stats) {
  if (!cache_bounds(at,SECTOR) || at%SECTOR) return TLFS_STAGE_GEOMETRY;
  if (t->erase_sector(t->flash.ctx,at)!=1) return TLFS_STAGE_IO;
  ++stats->erased;
  for (uint32_t i=0;i<SECTOR;i+=CHUNK) {
    if (!read_exact(&t->flash,at+i,w->second,CHUNK)) return TLFS_STAGE_IO;
    for (uint32_t j=0;j<CHUNK;++j)
      if (w->second[j]!=255u) return TLFS_STAGE_VERIFY;
  }
  return TLFS_STAGE_OK;
}
static TlfsStageResult program(const TlfsStageFlash *t, uint32_t at, uint32_t n,
                               TlfsStageWork *w, TlfsStageStats *stats) {
  if (!cache_bounds(at,n) || n>CHUNK || n>CHUNK-at%CHUNK)
    return TLFS_STAGE_GEOMETRY;
  if (t->program(t->flash.ctx,at,w->first,n)!=1) return TLFS_STAGE_IO;
  ++stats->programmed;
  if (!read_exact(&t->flash,at,w->second,n)) return TLFS_STAGE_IO;
  return memcmp(w->first,w->second,n) ? TLFS_STAGE_VERIFY : TLFS_STAGE_OK;
}
// Does this sector hold these bytes of the source already? What is behind the end of the movie does not matter. -1: cannot be read.
static int sector_same(const TlfsStageFlash *t, const TlfsSource *src, uint32_t off, uint32_t n, TlfsStageWork *w) {
  for (uint32_t i=0;i<n;) {
    uint32_t k=n-i; if (k>CHUNK) k=CHUNK;
    if (!read_exact(src,off+i,w->first,k) || !read_exact(&t->flash,DATA+off+i,w->second,k)) return -1;
    if (memcmp(w->first,w->second,k)) return 0;
    i+=k;
  }
  return 1;
}
TlfsStageResult tlfs_stage_model(const TlfsStageFlash *t, const TlfsSource *src,
    TlfsStageSemantic semantic, void *semantic_ctx, TlfsStageWork *w, TlfsStageStats *stats) {
  if (!stats) return TLFS_STAGE_DENIED;
  *stats=(TlfsStageStats){0};
  if (!t || t->authorized!=1 || !t->erase_sector || !t->program || !t->flash.read_at ||
      !semantic || !w || !src || !src->read_at) return TLFS_STAGE_DENIED;
  if (!tlfs_layout_candidate_fits(t->flash.bytes,t->fw_end,src->bytes))
    return TLFS_STAGE_GEOMETRY;
  TlfsSourceInfo info, old, checked;
  if (tlfs_source_probe(src,TLFS_LAYOUT_PACK_MAX,w->first,&info)!=TLFS_SOURCE_OK)
    return TLFS_STAGE_SOURCE;
  // The mandatory gate occurs before even the metadata erase. Do not replace
  // this callback with an envelope-only check on a real target.
  if (semantic(semantic_ctx,src)!=1) return TLFS_STAGE_SEMANTIC;
  TlfsCache cache;
  const TlfsCacheResult r=tlfs_cache_probe(&t->flash,t->fw_end,w->first,&cache,&old);
  if (r==TLFS_CACHE_IO) return TLFS_STAGE_IO;
  if (r==TLFS_CACHE_GEOMETRY) return TLFS_STAGE_GEOMETRY;
  if (r==TLFS_CACHE_OK) {
    TlfsSource existing=tlfs_cache_source(&cache);
    int equal=tlfs_source_equal(src,&existing,w->first,w->second);
    if (equal<0) return TLFS_STAGE_IO;
    if (equal==1) { stats->reused=1; return TLFS_STAGE_REUSED; }
  }
  TlfsStageResult e=erase(t,START,w,stats);
  if (e!=TLFS_STAGE_OK) return e;
  // Once the old marker is gone, erase exactly the sectors that the incoming
  // movie changes. All pointers into the authoritative source remain read-only.
  // The complete comparison below still covers the sectors that stayed.
  for (uint32_t off=0;off<src->bytes;off+=SECTOR) {
    uint32_t n=src->bytes-off;
    if (n>SECTOR) n=SECTOR;
    if (t->progress) t->progress(t->flash.ctx,off);
    const int same=sector_same(t,src,off,n,w);
    if (same<0) return TLFS_STAGE_IO;
    if (same) { ++stats->kept; continue; }
    e=erase(t,DATA+off,w,stats);
    if (e!=TLFS_STAGE_OK) return e;
    for (uint32_t i=0;i<n;) {
      uint32_t k=n-i; if (k>CHUNK) k=CHUNK;
      if (!read_exact(src,off+i,w->first,k)) return TLFS_STAGE_IO;
      e=program(t,DATA+off+i,k,w,stats);
      if (e!=TLFS_STAGE_OK) return e;
      i+=k;
    }
  }
  if (t->progress) t->progress(t->flash.ctx,src->bytes);
  TlfsCache candidate={t->flash,info.bytes};
  TlfsSource copied=tlfs_cache_source(&candidate);
  int equal=tlfs_source_equal(src,&copied,w->first,w->second);
  if (equal<0) return TLFS_STAGE_IO;
  if (!equal) return TLFS_STAGE_VERIFY;
  if (tlfs_source_probe(&copied,TLFS_LAYOUT_PACK_MAX,w->first,&checked)!=TLFS_SOURCE_OK ||
      checked.checksum!=info.checksum || checked.bytes!=info.bytes ||
      checked.sections!=info.sections) return TLFS_STAGE_VERIFY;
  // Both bodies checked: write uncommitted header, verify marker still erased,
  // then program the exact marker as the last mutation.
  if (!tlfs_cache_header(w->first,&info,0)) return TLFS_STAGE_VERIFY;
  e=program(t,START,TLFS_CACHE_MARKER_OFFSET,w,stats);
  if (e!=TLFS_STAGE_OK) return e;
  if (!read_exact(&t->flash,START+TLFS_CACHE_MARKER_OFFSET,w->second,4)) return TLFS_STAGE_IO;
  for (unsigned i=0;i<4;++i) if (w->second[i]!=255u) return TLFS_STAGE_VERIFY;
  if (!tlfs_cache_header(w->first,&info,1)) return TLFS_STAGE_VERIFY;
  memmove(w->first,w->first+TLFS_CACHE_MARKER_OFFSET,4);
  e=program(t,START+TLFS_CACHE_MARKER_OFFSET,4,w,stats);
  if (e!=TLFS_STAGE_OK) return e;
  if (tlfs_cache_probe(&t->flash,t->fw_end,w->first,&cache,&checked)!=TLFS_CACHE_OK)
    return TLFS_STAGE_VERIFY;
  if (checked.bytes!=info.bytes || checked.checksum!=info.checksum ||
      checked.sections!=info.sections) return TLFS_STAGE_VERIFY;
  return TLFS_STAGE_OK;
}
