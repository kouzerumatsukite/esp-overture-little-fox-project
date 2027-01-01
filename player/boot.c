// Bare-metal ESP8266 start-up, taken from Minespclone's platforms/nosdk8266/nosdk_boot.c (MIT,
// Copyright (c) 2026 Kouzerumatsukite) and trimmed to what a music player needs: clocks, flash
// cache, UART0 output and byte loads from flash. PLL values and the ROM address table come from
// cnlohr/nosdk8266 (MIT, Copyright (c) 2016 CNLohr).
#include <stdint.h>
#include "board.h"

#define IRAM __attribute__((section(".iram.text")))

extern void rom_i2c_writeReg(uint8_t block, uint8_t host_id, uint8_t reg_add, uint8_t data);
extern void Cache_Read_Enable(uint32_t odd_even, uint32_t mb_count, uint32_t no_idea);
extern void Cache_Read_Disable(void);
extern void uart_div_modify(uint8_t uart_no, uint32_t div);
extern void *_xtos_set_exception_handler(int cause, void *fn);
extern int SPIRead(uint32_t from, void *to, uint32_t bytes);
extern int SPIWrite(uint32_t to, const void *from, uint32_t bytes);
#if MOVIE_COPY
#include "tlfs-layout.h"
extern int SPIEraseSector(uint32_t sector);
#endif
extern uint32_t _bss_start, _bss_end, _irom0_end;

// ---- UART0 output through a RAM ring, so printing never stalls the audio ---------------------
#define RING 1024u
static uint8_t ring[RING];
static uint32_t ring_head, ring_tail;

void uart_pump(void) {
  while (ring_tail != ring_head && ((REG(0x01C) >> 16) & 0xFFu) < 126u) {
    REG(0x000) = ring[ring_tail];
    ring_tail = (ring_tail + 1u) & (RING - 1u);
  }
}
uint32_t uart_waiting(void) { return ring_tail != ring_head || (REG(0x01C) >> 16 & 0xFFu); }
static void uart_putc(char c) {
  const uint32_t next = (ring_head + 1u) & (RING - 1u);
  if (next == ring_tail) uart_pump();
  if (next == ring_tail) return;              // full: drop the character rather than the beat
  ring[ring_head] = (uint8_t)c;
  ring_head = next;
}
void print(const char *s) { for (char c; (c = *s); ++s) uart_putc(c); }
void print_number(uint32_t n, uint32_t digits) {
  char text[11];
  uint32_t i = 10;
  text[10] = 0;
  do { text[--i] = (char)('0' + n % 10u); n /= 10u; } while (i && (n || 10u - i < digits));
  print(text + i);
}

// ---- Clocks ----------------------------------------------------------------------------------
static IRAM void set_clocks(void) {
  rom_i2c_writeReg(103, 4, 1, 0x88);          // PLL on: 80 MHz peripherals
  rom_i2c_writeReg(103, 4, 2, 0x91);
  *(volatile uint32_t *)0x3FF00014 |= 1u;     // CPU at 160 MHz
  REG(0x818) &= ~0x130u;                      // GPIO1 = U0TXD
  uart_div_modify(0, 80000000u / 115200u);
#if FLASH_MHZ >= 40
  Cache_Read_Disable();
#if FLASH_MHZ >= 80
  REG(0x800) |= 1u << 8;                      // SPI0_CLK_EQU_SYSCLK, needed as well at 80 MHz
  REG(0x218) = 0x80000000u;
#else
  REG(0x800) &= ~(1u << 8);
  REG(0x218) = 0x00001001u;
#endif
#endif
  Cache_Read_Enable(0, 0, 1);                 // map the first MiB of flash at 0x40200000
}

// ---- Flash ----------------------------------------------------------------------------------
// The program itself runs from flash and must not be needed while the flash does something else.
static IRAM __attribute__((noinline)) int flash_do(uint32_t what, uint32_t at, void *data, uint32_t bytes) {
  uint32_t level;
  __asm__ volatile("rsil %0, 15" : "=a"(level));
  Cache_Read_Disable();
#if MOVIE_COPY
  const int result = what == 0 ? SPIRead(at, data, bytes) : what == 1 ? SPIWrite(at, data, bytes) : SPIEraseSector(at >> 12);
#else
  const int result = what == 0 ? SPIRead(at, data, bytes) : SPIWrite(at, data, bytes);
#endif
  Cache_Read_Enable(0, 0, 1);
  __asm__ volatile("wsr %0, ps\n isync" :: "a"(level));
  return result;
}
// Read JEDEC capacity with the same SPI0 command sequence as quad.c. No flash mutation. Not inlined: it turns the
// flash cache off, so its code must stay in IRAM rather than be folded into flash_capacity(), which runs from flash.
static IRAM __attribute__((noinline)) uint32_t flash_jedec_id(void) {
  uint32_t level;
  __asm__ volatile("rsil %0, 15" : "=a"(level));
  Cache_Read_Disable();
  uint32_t tries=1000000u;
  while(REG(0x200)&&--tries) {}
  const uint32_t ctrl=REG(0x208),clock=REG(0x218),user=REG(0x21C),u1=REG(0x220),u2=REG(0x224),mux=REG(0x800);
  uint32_t id=0;
  if(tries){
    REG(0x800)=mux&~(1u<<8);REG(0x208)=0;REG(0x218)=0x00003043u;
    REG(0x21C)=1u<<31|1u<<28|1u<<5|1u<<4;REG(0x220)=23u<<8;REG(0x224)=7u<<28|0x9fu;
    REG(0x200)=1u<<18;
    tries=1000000u;while((REG(0x200)&(1u<<18))&&--tries){}
    if(tries)id=REG(0x240)&0xffffffu;
    REG(0x21C)=user;REG(0x220)=u1;REG(0x224)=u2;REG(0x208)=ctrl;REG(0x218)=clock;REG(0x800)=mux;
  }
  Cache_Read_Enable(0,0,1);
  __asm__ volatile("wsr %0, ps; isync" :: "a"(level));
  return id;
}
uint32_t flash_capacity(void) {
  const uint32_t id=flash_jedec_id(), exp=id>>16;
  return (id&255u)&& (id&255u)!=255u && exp>=20u&&exp<=24u ? 1u<<exp : 0;
}
int flash_read(uint32_t from, void *to, uint32_t bytes) { return flash_do(0, from, to, bytes); }
#if (DOUBLE_ART && !ILI_LEGACY_FIELDS && !ILI_INTERLACE) || TLFS_BATCH_READ_PROBE
// SPIRead needs DRAM, whereas the artwork cache is word-only IRAM.
// Bound the cache-disabled interval to 1 KiB and keep the existing
// 256-byte ROM calls (no changed flash timings or flash writes).
IRAM __attribute__((noinline)) int flash_read_words_batched(uint32_t from, volatile uint32_t *to, uint32_t bytes) {
  if(!bytes || bytes>1024u || ((from|bytes|(uintptr_t)to)&3u))return 1;
  uint32_t scratch[64],level;
  int result=0;
  __asm__ volatile("rsil %0, 15" : "=a"(level));
  Cache_Read_Disable();
  while(bytes) {
    uint32_t n=bytes>256u?256u:bytes;
    result=SPIRead(from,scratch,n);
    if(result)break;
    for(uint32_t i=0;i<n/4u;++i)*to++=scratch[i];
    bytes-=n;from+=n;
  }
  Cache_Read_Enable(0, 0, 1);
  __asm__ volatile("wsr %0, ps\n isync" :: "a"(level));
  return result;
}

#endif
int flash_write(uint32_t to,const void*from,uint32_t bytes){
 if(!TRACKER_SCRATCH_START||to<TRACKER_SCRATCH_START||to<flash_free()||to>=FLASH_MAPPED||bytes>FLASH_MAPPED-to||
   (to&3u)||(bytes&3u)||((uintptr_t)from&3u))return 1;
 return flash_do(1,to,(void*)from,bytes);
}
#if MOVIE_COPY
// Only the place of the movie, whatever the caller asks for: not the program, not LittleFS.
static int movie_place(uint32_t at, uint32_t bytes) {
  return at >= TLFS_LAYOUT_CACHE_START && at >= flash_free() && at < TLFS_LAYOUT_CACHE_END && bytes <= TLFS_LAYOUT_CACHE_END - at;
}
int flash_movie_erase(uint32_t at) { return !movie_place(at, 4096u) || (at & 4095u) ? 1 : flash_do(2, at, 0, 0); }
int flash_movie_write(uint32_t to, const uint32_t *from, uint32_t bytes) {
  if (!movie_place(to, bytes) || !bytes || ((to | bytes | (uintptr_t)from) & 3u) || bytes > 256u - (to & 255u)) return 1;
  return flash_do(1, to, (void *)from, bytes);
}
#endif
uint32_t flash_free(void) { return ((uint32_t)&_irom0_end - 0x40200000u + 4095u) & ~4095u; }
const uint32_t *flash_window(uint32_t at) { return (const uint32_t *)(0x40200000u + at); }

// ---- Byte loads from flash -------------------------------------------------------------------
// The flash window only allows 32-bit loads. Song data respects that; strings do not, so emulate
// the byte and halfword loads that raise exception 3 (cf. esp8266/Arduino core_esp8266_non32xfer).
struct frame { uint32_t epc, ps, sar, unused, a_reg[15], cause; };
static __attribute__((noreturn)) void crash(struct frame *f, int cause);
static IRAM __attribute__((optimize("O2"))) void narrow_load(struct frame *f, int cause) {
  (void)cause;
  uint32_t address;
  __asm__ volatile("rsr.excvaddr %0" : "=a"(address));
  const volatile uint32_t *w = (const volatile uint32_t *)(f->epc & ~3u);
  const uint32_t lo = w[0], hi = w[1], sh = (f->epc & 3u) * 8u;
  const uint32_t insn = (sh ? ((lo >> sh) | (hi << (32u - sh))) : lo) & 0xFFFFFFu, op = insn & 0x00F00Fu;
  const uint32_t mask = op == 0x000002u ? 0xFFu : (op == 0x001002u || op == 0x009002u) ? 0xFFFFu : 0;
  uint32_t reg = (insn >> 4) & 15u;
  if (!mask || reg == 1u) crash(f, 3);
  if (reg) --reg;
  uint32_t value = (*(volatile uint32_t *)(address & ~3u) >> ((address & 3u) * 8u)) & mask;
  if (op == 0x009002u && (value & 0x8000u)) value |= 0xFFFF0000u;
  f->a_reg[reg] = value;
  f->epc += 3u;
}

// ---- Crashes ---------------------------------------------------------------------------------
// The boot ROM's message repeats forever, and an interrupt in between spoils its addresses. This one
// stops everything and says once what happened. It must not touch the flash, which may be the reason.
static IRAM void crash_putc(uint32_t c) {
  while (((REG(0x01C) >> 16) & 0xFFu) > 100u) {}
  REG(0x000) = c;
}
static IRAM void crash_hex(uint32_t name, uint32_t n) {
  crash_putc(' '); crash_putc(name); crash_putc('=');
  for (uint32_t shift = 32; shift; ) { shift -= 4; const uint32_t v = n >> shift & 15u; crash_putc(v < 10u ? '0' + v : 'A' + v - 10u); }
}
static IRAM __attribute__((noreturn)) void crash(struct frame *f, int cause) {
  uint32_t level, address;
  __asm__ volatile("rsil %0, 15" : "=a"(level));
  __asm__ volatile("rsr.excvaddr %0" : "=a"(address));
  crash_putc('\r'); crash_putc('\n'); crash_putc('C'); crash_putc('R'); crash_putc('A'); crash_putc('S'); crash_putc('H');
  crash_hex('C', (uint32_t)cause); crash_hex('P', f->epc); crash_hex('V', address);   // cause, program counter, address
  crash_hex('0', f->a_reg[0]); crash_hex('2', f->a_reg[1]); crash_hex('3', f->a_reg[2]);
  crash_putc('\r'); crash_putc('\n');
  for (;;) {}
}

void __attribute__((section(".nosdk.entry"), noreturn)) nosdk_entry(void) {
  for (uint32_t *p = &_bss_start; p < &_bss_end; ++p) *p = 0;
  _xtos_set_exception_handler(3, (void *)narrow_load);
  _xtos_set_exception_handler(0, (void *)crash);       // no such instruction
  _xtos_set_exception_handler(2, (void *)crash);       // code where there is none
  _xtos_set_exception_handler(9, (void *)crash);       // address not a multiple of 4
  _xtos_set_exception_handler(20, (void *)crash);
  _xtos_set_exception_handler(28, (void *)crash);      // nothing to read there
  _xtos_set_exception_handler(29, (void *)crash);      // or to write
  set_clocks();
  main_loop();
  for (;;) {}
}
