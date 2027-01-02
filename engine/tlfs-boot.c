// Experimental cold boot from a preprovisioned TLFC cache; optionally compare a read-only LittleFS source.
// No flash writes, no DMA or display activity before validation.
#include "board.h"
#include "movie.h"
#include "tlfs-cache.h"
#if FS_MOVIE
#include "tlfs-device.h"
int tlfs_boot_movie(uint32_t *work,uint32_t bytes) {
  TlfsDeviceView view;
  tlfs_device_boot(0,work,bytes,&view);
  if (!view.words || !view.bytes) {
    print("TLFS cache rejected: no bound movie\r\n"); return 0;
  }
  // An envelope-valid cache is not sufficient: validate every nested record
  // in place before any DMA, display initialization or playback state is used.
  uint32_t bad=movie_open(view.words,view.bytes);
  if (bad) { print("TLFS movie rejected: "); print(movie_error(bad)); print("\r\n"); return 0; }
  print("TLFS cache accepted: "); print_number(view.bytes,1); print(" bytes\r\n");
  return 1;
}
#else

static int mapped_read(void *ctx,uint32_t at,void *dst,uint32_t n) {
  (void)ctx;
  if (at<TLFS_LAYOUT_CACHE_START || at>TLFS_LAYOUT_CACHE_END ||
      n>TLFS_LAYOUT_CACHE_END-at || (at&3u) || (n&3u) || n>TLFS_READ_CHUNK)
    return 0;
  uint32_t behind[TLFS_READ_CHUNK/4u];                    // what the CPU cannot look at directly
  const int mapped=at<FLASH_MAPPED && n<=FLASH_MAPPED-at;
  if (!mapped && flash_read(at,behind,n)) return 0;
  const volatile uint32_t *w=mapped ? flash_window(at) : behind;
  uint8_t *p=dst;
  // Only aligned 32-bit loads from the ESP8266 mapped flash window.
  for (uint32_t i=0;i<n;i+=4u) {
    const uint32_t v=w[i>>2];
    p[i]=(uint8_t)v; p[i+1]=(uint8_t)(v>>8);
    p[i+2]=(uint8_t)(v>>16); p[i+3]=(uint8_t)(v>>24);
  }
  return 1;
}
int tlfs_boot_movie(void) {
  const uint32_t capacity=flash_capacity(), fw_end=flash_free();
  TlfsSource raw={0,mapped_read,capacity};
  TlfsCache cache;
  TlfsSourceInfo info;
  uint8_t scratch[TLFS_READ_CHUNK];
  print("TLFS cache: capacity "); print_number(capacity,1);
  print(", mapped firmware end "); print_number(fw_end,1); print("\r\n"); uart_pump();
  const TlfsCacheResult r=tlfs_cache_probe(&raw,fw_end,scratch,&cache,&info);
  if (r!=TLFS_CACHE_OK) {
    print("TLFS cache rejected: "); print_number((uint32_t)r,1); print("\r\n");
    return 0;
  }
  const uint32_t bad=movie_open(flash_window(TLFS_LAYOUT_DATA_START),info.bytes);
  if (bad) {
    print("TLFS movie rejected: "); print(movie_error(bad)); print("\r\n");
    return 0;
  }
  print("TLFS cache accepted: "); print_number(info.bytes,1); print(" bytes\r\n");
  return 1;
}

#endif
