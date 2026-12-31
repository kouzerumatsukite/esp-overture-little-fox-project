// Actual scheduler state machine, with a simulated cycle clock and SPI busy bit.
// This verifies command/page order, not the physical SSD1306 scan phase.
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
static void release(unsigned want) {
  assert(step == WAIT);
  uint32_t wait = grey_pause();
  if (wait) {
    assert(next_units(list)==0);
    advance(wait-1); assert(next_units(list)==0);
    advance(1);
  }
  assert(next_units(list)==6 && list[2]==0x81 && list[3]==(0xFFu>>want));
  assert(list[4]==0xA8 && list[5]==(STOP|0x3F));
  assert(plane==want && step==0 && left==0);
}
static void pages_and_park(unsigned want, unsigned change, unsigned delay) {
  unsigned bank=showing;
  unsigned count=fresh_top && !want ? 8u : 6u;
  // Page zero must be the very next transaction, no full-plane wait.
  for (unsigned p=0;p<count;++p) {
    assert(next_units(list)==8 && list[2]==(0xB0u|p));
    assert(data==(p<6?&sets[bank].planes[want][p*32]:&sets[bank].top[(p-6)*32]));
    assert(left==128 && showing==bank);
    left=0; advance(520);
    if(change && p==1){grey_set(2);submit();}
  }
  uint32_t at=age_us(released), target=active_us*9u/20u;
  if(at<target){assert(next_units(list)==0);advance(target-at);}
  advance(delay);
  assert(next_units(list)==4 && list[2]==0xA8 && list[3]==(STOP|0x0F));
  assert(step==WAIT && showing==bank);
}
int main(void) {
  clock_cycles=0xFFFFFF00u;
  assert(grey_start()==OLED_SPI);
  submit();
  release(0); pages_and_park(0,1,0);
  assert(active_bits==3 && ready_bits==2 && ready && grey_shown==0);
  release(1); pages_and_park(1,0,0);
  release(2); pages_and_park(2,0,0);
  assert(grey_shown==1 && grey_sent==3 && grey_late==0);
  release(0);
  assert(active_bits==2 && !ready && period_us==3u*GREY_PLANE_US);
  assert(grey_present_us()==period_us);
  pages_and_park(0,0,0);
  release(1); pages_and_park(1,0,0);
  assert(grey_shown==2);
  unsigned bank=showing;
  release(0); assert(period_us==2u*GREY_PLANE_US && showing==bank);
  pages_and_park(0,0,0);
  release(1); pages_and_park(1,0,9000); // park misses the usual release time
  assert(grey_pause()>=active_us/4u);
  release(0); assert(grey_late==1 && grey_shown==2 && showing==bank);
  // SPI backpressure cannot overwrite a page pointer or switch planes.
  SPI_CMD=SPI_BUSY; unsigned before=step; advance(50000);
  grey_poll(); assert(step==before);
  SPI_CMD=0; grey_poll(); assert(step==1 && left==128);
  puts("OLED release-before-page-zero, cadence, buffer ownership, late park, shade changes and wrap passed");
  return 0;
}
