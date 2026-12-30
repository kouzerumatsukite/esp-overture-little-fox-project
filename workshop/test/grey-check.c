// Exercise actual scheduler transitions without pretending to model SSD1306 scan physics.
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "../../engine/grey.c"
volatile uint32_t test_registers[0x1000 / 4];
static uint32_t clock_cycles;
uint32_t cycles(void) { return clock_cycles; }
uint32_t oled_kind, head, tail;
uint16_t queue[QUEUE];
void oled_start(void) { oled_kind = OLED_SPI; }
uint32_t oled_poll(void) { tail = head; return 1; }
uint32_t oled_encode(uint8_t *out, uint32_t unit) {
  memset(out, (int)unit, 7); return 7;
}
void quant_start(uint32_t bits) { assert(bits>=1 && bits<=4); }
static void advance(uint32_t us) { clock_cycles += us * CPU_MHZ; }
static void submit(void) {
  Planes *p = grey_next(); assert(p);
  memset(p, 0x55, sizeof(*p)); grey_commit(); assert(!grey_next());
}
static uint32_t list[8];
static unsigned pages;
static void stage(unsigned want, unsigned change) {
  assert(step == WAIT);
  assert(next_units(list)==0);
  advance(active_us-1); assert(next_units(list)==0);
  advance(1);
  assert(next_units(list)==8); assert(list[2]==0xB0);
  assert(plane==want);
  unsigned bank=showing;
  pages=0;
  do {
    assert(list[2] == (0xB0u | pages));
    assert(data == (pages<6 ? &sets[bank].planes[want][pages*32] : &sets[bank].top[(pages-6)*32]));
    assert(left==128);
    // Real grey_poll never runs next_units until the transaction is idle.
    left=0; advance(520); ++pages;
    if (change && pages==2) { grey_set(2); submit(); }
    assert(showing==bank);
  } while(next_units(list)==8);
  assert(list[2]==0x81 && list[3]==(0xFFu>>want));
  assert(list[4]==0xA8 && list[5]==(STOP|0x3F));
  assert(pages == (fresh_top && !want ? 8u : 6u));
  assert(step==PARK);
}
static void park(unsigned delay) {
  uint32_t target=active_us*9/20;
  advance(target-1); assert(next_units(list)==0);
  advance(1+delay);
  assert(next_units(list)==4 && list[2]==0xA8 && list[3]==(STOP|0x0F));
  assert(step==WAIT);
}
int main(void) {
  clock_cycles=0xFFFFFF00u; // exercise unsigned cycle wrap
  assert(grey_start()==OLED_SPI);
  submit();
  stage(0,1); // request a two-plane picture during a three-plane scan
  assert(grey_shown==1 && active_bits==3 && ready_bits==2 && ready);
  park(0); stage(1,0); park(700); stage(2,0);
  assert(active_bits==3 && grey_shown==1 && grey_late==1);
  park(0); stage(0,0);
  assert(active_bits==2 && grey_shown==2 && !ready && period_us>0);
  assert(grey_present_us()>0);
  unsigned bank=showing;
  park(0); stage(1,0); park(0); stage(0,0);
  assert(showing==bank && grey_shown==2); // repeat full old set
  // Inject a stalled SPI transaction; the state machine may not release or
  // touch the next page until the previous transaction has finished.
  uint32_t before=step;
  SPI_CMD=SPI_BUSY; advance(50000); grey_poll(); assert(step==before);
  SPI_CMD=0; grey_poll(); assert(step==WAIT);
  puts("OLED full-page staging, delayed park, buffer ownership, shade changes and wrap passed");
  return 0;
}
