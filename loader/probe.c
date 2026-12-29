// The R4 probe firmware: boots, looks at the movie on LittleFS and the active-pack cache with tlfs-device.c,
// says what it found on the serial line (115200 baud), and then waits. No sound, no pictures, no writes.
// It is small enough for the candidate layout's 256 KiB firmware region, which today's all-in-one demo is not.
// Build: loader/build-probe.sh (needs xtensa-lx106-elf-gcc and esptool, like ./build.sh).
#include "board.h"
#include "tlfs-device.h"

static uint32_t work[1024];                // 4 KiB: the loader's state lives here only while it looks
static TlfsDeviceView view;

void main_loop(void) {
  board_start();
  print("\r\n\r\nTLFS probe (R4): read-only look at the movie and its cache. Nothing is written.\r\n");
  tlfs_device_boot(0, work, sizeof work, &view);
  print("  bound: "); print_number(view.words ? view.bytes : 0, 1); print(" bytes, checksum ");
  for (uint32_t shift = 32; shift; ) { shift -= 4; const uint32_t v = view.checksum >> shift & 15u; const char c[2] = {(char)(v < 10u ? '0' + v : 'a' + v - 10u), 0}; print(c); }
  print("\r\nTLFS probe done.\r\n");
  for (;;) uart_pump();
}
