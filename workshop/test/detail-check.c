// Check both detail layouts with odd frame dimensions and cross-line reads.
#include <assert.h>
#include <string.h>
#include "detail.h"

static uint8_t bank[2048];
static unsigned loads;
int flash_read(uint32_t from, void *to, uint32_t bytes) {
  assert(from >= 0x100000 && from <= 0x100000 + sizeof bank - bytes);
  assert(bytes == 128 && !(from & 127) && !((uintptr_t)to & 3));
  memcpy(to, bank + from - 0x100000, bytes);
  ++loads;
  return 0;
}

#if ST_RGBA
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
#if ST_RGBA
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
}
