// Check both detail layouts with odd frame dimensions and cross-line reads.
#include <assert.h>
#include <string.h>
void demo_poll(void) {}
#include "detail.h"

static uint8_t bank[2048];
static unsigned loads, fail_at;
int flash_read(uint32_t from, void *to, uint32_t bytes) {
  assert(from >= 0x100000 && from <= 0x100000 + sizeof bank - bytes);
  assert(!((bytes | from | (uintptr_t)to) & 3));
  if (from == fail_at) return 1;
  memcpy(to, bank + from - 0x100000, bytes);
  ++loads;
  return 0;
}

#if ST_RGBA || DOUBLE_ART
static uint32_t mapped[FLASH_MAPPED / 4];
const uint32_t *flash_window(uint32_t at) {
  assert(!(at & 3) && at < FLASH_MAPPED);
  return &mapped[at / 4];
}
static void check_boundary(void) {
  // A crop crossing the window uses both paths. Mapped reads must neither
  // call SPIRead nor displace the cached line at the same slot.
  mapped[0x50000 / 4] = 0xffabcdef;
  mapped[FLASH_MAPPED / 4 - 1] = 0x01020304;
  assert(art_flash_word(FLASH_MAPPED - 4) == 0x01020304);
  assert(loads == 0);
  uint32_t first;
  memcpy(&first, bank, sizeof first);
  assert(art_flash_word(FLASH_MAPPED) == first && loads == 1);
  assert(art_flash_word(0x50000) == 0xffabcdef && loads == 1);
  assert(art_flash_word(FLASH_MAPPED) == first && loads == 1);
}
#endif

int main(void) {
  for (unsigned i=0; i<sizeof bank; ++i) bank[i] = (uint8_t)(i*17 + (i>>8));
#if ST_RGBA || DOUBLE_ART
  check_boundary();
#endif
  for (unsigned phase=0; phase<4; ++phase) {
    for (unsigned i=0; i<187; ++i) {
      unsigned n=phase*187+i;
      assert(detail_texel(0x10007c,187,i,phase)==bank[124+n]);
      unsigned code=bank[1024+n/2];
      assert(detail_texel(0x80100400,187,i,phase)==(240 | ((n&1) ? code>>4 : code&15)));
    }
  }
  assert(loads);
#if DOUBLE_ART
  // All four planes alias the same direct-mapped slot at 512-byte strides.
  unsigned initial = loads;
  for (unsigned x=0;x<64;++x) for (unsigned p=0;p<4;++p)
    assert(detail_texel(0x100000,512,x,p)==bank[512*p+x]);
  assert(loads-initial<=4);
  uint32_t pool[128];
  unsigned before = loads;
  assert(detail_acquire(0x50000, 64, 0, 0) == mapped + 0x50000/4);
  assert(detail_texel(0x50000, 1, 1, 0) == 0xcd);
  assert(!detail_acquire(0x100000, 129, pool, 128));
  assert(!detail_acquire(0x100000, 64, 0, 128));
  assert(loads == before);
  assert(detail_acquire(0x100000, 64, pool, 128) == pool);
  assert(detail_acquire(0x100100, 64, pool, 128) == pool+64);
  assert(detail_acquire(0x100000, 64, pool, 128) == pool);
  assert(loads == before+2 && !memcmp(pool, bank, sizeof pool));
  // Wrap and fail halfway through replacing both crops.
  fail_at = 0x100300;
  assert(!detail_acquire(0x100200, 65, pool, 128));
  fail_at = 0;
  assert(detail_acquire(0x100000, 64, pool, 128) == pool);
  assert(!memcmp(pool, bank, 256) && loads == before+4);
  detail_clear();
  memset(pool, 0, sizeof pool);
  assert(detail_acquire(0x100000, 64, pool, 128) == pool);
  assert(!memcmp(pool, bank, 256) && loads == before+5);
#endif
}
