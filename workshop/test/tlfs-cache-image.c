// Creates a NEW emulator fixture only. Never opens a device or existing image for writing.
#include "tlfs-cache.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct { const uint8_t *p; uint32_t n; } Mem;
static int rd(void *ctx,uint32_t off,void *dst,uint32_t n) {
  Mem *m=ctx;
  if (off>m->n || n>m->n-off || n>TLFS_READ_CHUNK) return 0;
  memcpy(dst,m->p+off,n); return 1;
}
static int load(const char *name,uint8_t *dst,uint32_t max,uint32_t *size) {
  FILE *f=fopen(name,"rb"); if (!f) return 0;
  int ok=0;
  if (!fseek(f,0,SEEK_END)) {
    long n=ftell(f);
    if (n>0 && (unsigned long)n<=max && !fseek(f,0,SEEK_SET) &&
        fread(dst,1,(size_t)n,f)==(size_t)n) { *size=(uint32_t)n; ok=1; }
  }
  fclose(f); return ok;
}
int main(int argc,char **argv) {
  if (argc!=4) { fprintf(stderr,"usage: cache-image TLFS_PLAYER.bin MOVIE.tlfsmovie NEW_EMULATOR_FLASH.bin\n"); return 2; }
  uint8_t *image=malloc(TLFS_LAYOUT_FLASH_BYTES);
  if (!image) return 1;
  memset(image,255,TLFS_LAYOUT_FLASH_BYTES);
  uint32_t fw=0,n=0; int ok=0;
  if (!load(argv[1],image,TLFS_LAYOUT_FW_END,&fw) ||
      !load(argv[2],image+TLFS_LAYOUT_DATA_START,TLFS_LAYOUT_PACK_MAX,&n) ||
      !tlfs_layout_candidate_fits(TLFS_LAYOUT_FLASH_BYTES,fw,n)) {
    fprintf(stderr,"fixture: image or package does not fit candidate geometry\n"); goto done;
  }
  Mem m={image+TLFS_LAYOUT_DATA_START,n}; TlfsSource src={&m,rd,n};
  TlfsSourceInfo info; uint8_t scratch[TLFS_READ_CHUNK];
  if (tlfs_source_probe(&src,TLFS_LAYOUT_PACK_MAX,scratch,&info)!=TLFS_SOURCE_OK ||
      !tlfs_cache_header(image+TLFS_LAYOUT_CACHE_START,&info,1)) {
    fprintf(stderr,"fixture: invalid movie envelope\n"); goto done;
  }
  FILE *f=fopen(argv[3],"wbx"); // exclusive creation; never replace an existing image
  if (!f) { perror(argv[3]); goto done; }
  ok=fwrite(image,1,TLFS_LAYOUT_FLASH_BYTES,f)==TLFS_LAYOUT_FLASH_BYTES;
  if (fclose(f)) ok=0;
  if (!ok) remove(argv[3]);
  else printf("Emulator fixture: firmware %u bytes, movie %u bytes\n",fw,n);
done:
  free(image); return ok?0:1;
}
