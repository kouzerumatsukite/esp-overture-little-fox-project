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
  assert(plane==want && left==0);
}
// While the MUX is released only the scroller is written, and not before the scan has left it. The artwork of this plane is complete.
static void scroller_and_park(unsigned want, unsigned change, unsigned delay) {
  unsigned bank=showing, fresh=fresh_top && !want;
  assert(step==(fresh?TOP:PARK));
  if (fresh) {
    uint32_t wait=grey_pause(); assert(wait==active_us/9u && next_units(list)==0); advance(wait);
    for (unsigned p=6;p<8;++p) {
      assert(next_units(list)==8 && list[2]==(0xB0u|p) && data==&sets[bank].top[(p-6)*32]);
      assert(left==128 && showing==bank); left=0; advance(520);
    }
  }
  if(change){grey_set(2);submit();}
  uint32_t at=age_us(released), target=active_us*9u/20u;
  if(at<target){assert(grey_pause()==target-at && next_units(list)==0);advance(target-at);}
  advance(delay);
  unsigned waits=ready, last=plane+1u>=active_bits;
  assert(next_units(list)==4 && list[2]==0xA8 && list[3]==(STOP|0x0F));
  assert(step==0 && showing==(last && waits ? bank^1u : bank));
}
// The next plane, in the dark: pages 0 to 5 at once, all of them before the release
static void artwork(unsigned want) {
  unsigned bank=showing;
  for (unsigned p=0;p<6;++p) {
    assert(step==p && grey_pause()==0);
    assert(next_units(list)==8 && list[2]==(0xB0u|p) && data==&sets[bank].planes[want][p*32]);
    assert(left==128 && showing==bank); left=0; advance(520);
  }
  assert(step==WAIT);
}
int main(void) {
  clock_cycles=0xFFFFFF00u;
  assert(grey_start()==OLED_SPI);
  submit();
  for (unsigned k=0;k<3;++k) { release(k); scroller_and_park(k,0,0); artwork((k+1)%3); }   // black, until the picture can be written
  assert(grey_shown==0 && grey_sent==3 && !ready);
  assert(grey_present_us()>3u*GREY_PLANE_US);              // what is submitted now waits for the picture after this one
  release(0); assert(grey_present_us()==period_us); scroller_and_park(0,1,0); artwork(1);
  assert(active_bits==3 && ready_bits==2 && ready && grey_shown==0);
  release(1); scroller_and_park(1,0,0); artwork(2);
  release(2); scroller_and_park(2,0,0);
  assert(grey_shown==1 && grey_sent==6 && grey_late==0);
  assert(active_bits==2 && !ready); artwork(0);
  release(0); assert(period_us==3u*GREY_PLANE_US);
  scroller_and_park(0,0,0); artwork(1);
  release(1); scroller_and_park(1,0,0); artwork(0);
  assert(grey_shown==2);
  unsigned bank=showing;
  release(0); assert(period_us==2u*GREY_PLANE_US && showing==bank);
  scroller_and_park(0,0,0); artwork(1);
  release(1); scroller_and_park(1,0,9000);                 // the park misses the usual release time
  artwork(0); release(0); assert(grey_late==1 && grey_shown==2 && showing==bank);
  // SPI backpressure cannot overwrite a page pointer or switch planes.
  scroller_and_park(0,0,0);
  SPI_CMD=SPI_BUSY; unsigned before=step; advance(50000);
  grey_poll(); assert(step==before);
  SPI_CMD=0; grey_poll(); assert(step==1 && left==128);
  puts("OLED artwork while parked, scroller behind the scan, cadence, buffer ownership, late park, shade changes and wrap passed");
  return 0;
}
