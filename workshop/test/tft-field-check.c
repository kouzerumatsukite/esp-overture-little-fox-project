// gcc -O2 -std=c11 -Wall -Wextra -Werror -DTFT=1 -DTFT_NATIVE=1 -Iengine -Iplayer workshop/test/tft-field-check.c engine/tft.c -o /tmp/field
#include <assert.h>
#include <stdio.h>
#include "tft.h"

volatile uint32_t test_registers[0x1000/4];
uint32_t cycles(void) { static uint32_t c; return c+=997u; }
void demo_poll(void) { tft_poll(); }

static uint16_t glass[240][320];
static uint32_t line[160], ticks[2];
static uint32_t active, interlaced, first, index_px, overhead, command, phase;
static uint32_t old_fields, old_pairs, old_frames;

static uint16_t pixel(uint32_t x,uint32_t y,uint32_t t) {
  return (uint16_t)(x*0x207u+y*0x185u+t*0x433u);
}

void tft_wire(const uint8_t *b,uint32_t n,uint32_t data) {
  if (!active) return;
  assert(tft_fields==old_fields && tft_pairs==old_pairs && tft_shown==old_frames);
  uint32_t y=first+(index_px/320)*(1+interlaced);
  assert(y<240);
  if (!data) {
    assert(n==1 && index_px%320==0);
    assert(b[0]==(phase==0 ? 0x2a : phase==2 ? 0x2b : 0x2c));
    assert(phase==0 || phase==2 || phase==4);
    command=b[0];
    ++phase;
    ++overhead;
  } else if (command!=0x2c) {
    assert(n==4 && (phase==1 || phase==3));
    assert((uint32_t)(b[0]*256+b[1])==(phase==1 ? 0 : y));
    assert((uint32_t)(b[2]*256+b[3])==(phase==1 ? 319 : interlaced ? y : 239));
    ++phase;
    overhead+=n;
  } else {
    assert(phase==5 && n==64);
    for (uint32_t i=0;i<n;i+=2)
      glass[y][index_px++%320]=(uint16_t)(b[i]*256+b[i+1]);
    if (interlaced && index_px%320==0) phase=2;
  }
}

static void capture(uint32_t field,uint32_t parity) {
  old_fields=tft_fields;
  old_pairs=tft_pairs;
  old_frames=tft_shown;
  interlaced=field;
  first=parity;
  phase=index_px=overhead=0;
  active=1;
}

static void check(void) {
  assert(index_px==(interlaced ? 38400u : 76800u));
  assert(overhead==(interlaced ? 725u : 11u));
  assert(!tft_busy());
  for (uint32_t y=0;y<240;++y)
    for (uint32_t x=0;x<320;++x)
      assert(glass[y][x]==pixel(x,y,ticks[y%2]));
  active=0;
}

static void compose(uint32_t y,uint32_t tick) {
  for (uint32_t x=0;x<320;x+=2)
    line[x/2]=pixel(x,y,tick)|((uint32_t)pixel(x+1,y,tick)<<16);
}

static void refresh(uint32_t tick) {
  capture(0,0);
  assert(tft_native_begin());
  assert(!tft_field_begin(0,tick,&tick) && !tft_field_row(line,0));
  for (uint32_t y=0;y<240;++y) {
    compose(y,tick);
    assert(tft_native_strip(line,y,1));
  }
  assert(tft_native_end() && tft_shown==old_frames+1);
  ticks[0]=ticks[1]=tick;
  check();
}

static void field(uint32_t parity,uint32_t audio,uint32_t expected,uint32_t second) {
  uint32_t tick;
  capture(1,parity);
  assert(!tft_field_begin(parity^1,audio,&tick));
  assert(!tft_field_begin(parity,audio,0));
  assert(tft_field_begin(parity,audio,&tick) && tick==expected);
  assert(!tft_field_config(FIELD_TEMPORAL,0) && !tft_native_begin());
  assert(!tft_field_begin(parity,audio,&tick) && !tft_native_strip(line,0,1));
  assert(!tft_field_row(0,parity));
  assert(!tft_field_row((const uint32_t *)((uintptr_t)line+1),parity));
  for (uint32_t y=parity;y<240;y+=2) {
    assert(!tft_field_end() && !tft_field_row(line,y^1));
    assert(!tft_field_row(line,y+2));
    compose(y,tick);
    assert(tft_field_row(line,y));
    assert(!tft_field_row(line,y));
    compose(y,tick+1); // caller can overwrite immediately
  }
  assert(!tft_field_row(line,240+parity) && !tft_native_end());
  assert(tft_busy() && tft_field_end() && !tft_field_end());
  assert(tft_fields==old_fields+1 && tft_pairs==old_pairs+second && tft_shown==old_frames);
  ticks[parity]=tick;
  check();
}

int main(void) {
  uint32_t tick;
  tft_start();
  assert(!tft_field_config(0,0) && !tft_field_config(FIELD_COHERENT,2));
  assert(tft_field_config(FIELD_COHERENT,0));
  assert(!tft_field_begin(0,1,&tick));
  refresh(1);
  field(0,2,2,0);
  field(1,500,2,1); // delayed second field keeps its snapshot
  field(0,501,501,0);
  capture(1,1);
  assert(tft_field_begin(1,502,&tick) && tft_field_row(line,1));
  tft_native_cancel();
  assert(index_px==320 && !tft_field_end() && tft_fields==3 && tft_pairs==1);
  assert(!tft_field_begin(1,0,&tick) && !tft_field_begin(0,0,&tick));
  active=0;
  assert(tft_native_begin() && tft_native_strip(line,0,1));
  tft_native_cancel();
  assert(!tft_field_begin(0,0,&tick));
  refresh(3);
  field(0,4,4,0);
  assert(tft_field_config(FIELD_TEMPORAL,1));
  assert(!tft_field_begin(1,5,&tick));
  refresh(5);
  field(1,6,6,0);
  field(0,7,7,1);
  field(1,7,7,0); // paused
  field(0,7,7,1);
  assert(tft_pairs==3 && tft_fields==8 && tft_shown==3);
  puts("ILI9341 field: all pixels, recovery, timestamps and accounting passed (76800 payload + 725 control bytes)");
}
