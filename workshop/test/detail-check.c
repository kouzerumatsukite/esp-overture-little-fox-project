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

int main(void) {
  for (unsigned i=0; i<sizeof bank; ++i) bank[i] = (uint8_t)(i*17 + (i>>8));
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
