// The grey OLED of Minespclone (MIT, Copyright (c) 2026 Kouzerumatsukite), without interrupts: the SPI transmitter makes
// the I2C signals on two lines, and whoever draws calls grey_poll() every few microseconds.
//
// The first 16 scanned rows are the scroller; their bits are shared by all planes. Most of the time the MUX is parked there: the panel scans only
// these rows, and the artwork is dark. That is when pages 0..5 of the next plane are written. At the deadline the MUX is released for 45% of a
// plane, which is one scan of all 64 rows, so each row of the artwork is lit once, from a plane that is complete. A new scroller is written in the
// middle of that, when the scan is in the artwork. A late park may extend the period, never catch up by shortening it. The panel's internal scan
// phase is not directly observable.
#include "grey.h"
#include "board.h"
#include "oled.h"
#include "oled_port.h"

#ifndef GREY_SPI_DIV
#define GREY_SPI_DIV 10u                                // 80 MHz / 10 = 8 MHz = 2.6 Mbit/s of I2C. Kouzy's panel can take 11.4 MHz
#endif
#define SPI_CMD   REG(0x100)
#define SPI_USER1 REG(0x120)
#define SPI_FIFO  (&REG(0x140))
#define SPI_BUSY  (1u << 18)

#ifndef GREY_BITS
#define GREY_BITS 3                                     // 8 shades; actual cadence depends on the panel
#endif
#ifndef GREY_PLANE_US
#define GREY_PLANE_US 9984                              // as long as a block of sound, so there is one of each
#endif
uint32_t grey_bits = GREY_BITS, grey_plane_us = GREY_PLANE_US, grey_shown, grey_sent, grey_late;
static Planes sets[2] SPARE;
static uint32_t units[256][2] SPARE;                    // every byte as the 56 bits that the two lines need for it
static uint32_t showing, ready;                         // ready = the other set waits
static uint32_t plane, step, left, released, fresh_top;
static uint32_t parked, active_us, active_bits, ready_bits, have_release;
static uint32_t frame_at, frame_marked, period_us;
static const uint32_t *data;

// ---- One SPI transfer ------------------------------------------------------------------------
static inline void go(uint32_t bytes) { SPI_USER1 = (SPI_USER1 & ~(0x1FFu << 17)) | (bytes * 8u - 1u) << 17; SPI_CMD |= SPI_BUSY; }
static void send_units(const uint32_t *list, uint32_t count) {
  uint32_t words[17] = {0}, bytes = 0;
  for (uint32_t i = 0; i < count; ++i) bytes += oled_encode((uint8_t *)words + bytes, list[i]);
  for (uint32_t i = 0; i < 16u; ++i) SPI_FIFO[i] = words[i];
  go(bytes);
}
HOT static void send_eight(uint32_t last) {             // eight bytes of picture = 56 bytes for the lines, 63 with a STOP
  volatile uint32_t *fifo = SPI_FIFO;
  uint32_t acc = 0, have = 0;
  for (uint32_t w = 0; w < 2u; ++w) {
    uint32_t four = *data++;
    for (uint32_t i = 0; i < 4u; ++i, four >>= 8) {
      const uint32_t *u = units[four & 255u], a = u[0], b = u[1];
      if (!have) { *fifo++ = a; acc = b; have = 24; continue; }
      *fifo++ = acc | a << have; acc = a >> (32u - have);
      *fifo++ = acc | b << have; acc = b >> (32u - have);
      have -= 8u;
    }
  }
  if (last) { *fifo++ = 0xFFFFFF8Bu; *fifo++ = 0x00FFFFFFu; }   // STOP, then idle, as in oled_encode()
  while (fifo < SPI_FIFO + 16) *fifo++ = 0;             // the unused end must stay 0: both lines low
  go(last ? 63u : 56u);
}

// ---- What the panel gets, in order -----------------------------------------------------------
static uint32_t page_units(uint32_t *list, uint32_t page) {
  data = page < 6u ? &sets[showing].planes[plane][page * 32u] : &sets[showing].top[(page - 6u) * 32u];
  left = 128;
  list[0] = ADDRESS; list[1] = 0x80; list[2] = 0xB0u | page; list[3] = 0x80; list[4] = 0x00; list[5] = 0x80; list[6] = 0x10; list[7] = 0x40;
  return 8;
}
static uint32_t age_us(uint32_t at) { return (cycles() - at) / CPU_MHZ; }
static void next_picture(void) {
  fresh_top = ready;
  if (ready) { showing ^= 1u; ready = 0; active_bits = ready_bits; }
}
enum { TOP = 6, PARK = 8, WAIT }; // steps 0..5 write the artwork while parked, WAIT releases, 6 and 7 write the scroller, PARK
static uint32_t next_units(uint32_t *list) {
  if (oled_kind == OLED_GPIO) {
    if (step == 8u) {
      step = 0; ++grey_sent; next_picture(); if (fresh_top) ++grey_shown;
    }
    return page_units(list, step++);
  }
  if (step == WAIT) {
    if (have_release) {
      const uint32_t at = age_us(released);
      // Normal parked interval is 55% of one plane. Only a very late
      // park extends it: leave at least one 16-row period before release.
      if (at < active_us || age_us(parked) < active_us / 4u) return 0;
      if (at > active_us + 200u) ++grey_late;
    }
    if (!plane) {
      if (frame_marked) period_us = age_us(frame_at);
      frame_at = cycles(); frame_marked = 1;
    }
    active_us = grey_plane_us;
    released = cycles();
    have_release = 1;
    step = fresh_top && !plane ? TOP : PARK;
    list[0] = ADDRESS; list[1] = 0x00; list[2] = 0x81; list[3] = 0xFFu >> plane; list[4] = 0xA8; list[5] = STOP | 0x3Fu;
    return 6;
  }
  if (step == TOP && age_us(released) < active_us / 9u) return 0;   // the scan leaves the scroller first
  if (step == PARK) {
    if (age_us(released) < active_us * 9u / 20u) return 0;
    parked = cycles();
    step = 0;
    ++grey_sent; // artwork and optional scroller transactions have completed
    if (++plane >= active_bits) {
      plane = 0;
      if (fresh_top) ++grey_shown; // count newly flushed full pictures, not submissions
      next_picture();              // its first plane is written right now
    }
    list[0] = ADDRESS; list[1] = 0x00; list[2] = 0xA8; list[3] = STOP | 0x0Fu;
    return 4;
  }
  const uint32_t page = step++; if (step == TOP) step = WAIT;
  return page_units(list, page);
}
static uint32_t until(uint32_t at, uint32_t us) { const uint32_t age = age_us(at); return age < us ? us - age : 0; }
uint32_t grey_pause(void) {
  if (oled_kind != OLED_SPI) return 10000;
  if (left) return 0;
  if (step == TOP) return until(released, active_us / 9u);
  if (step == PARK) return until(released, active_us * 9u / 20u);
  if (step == WAIT && have_release) {
    const uint32_t a = until(released, active_us), b = until(parked, active_us / 4u);
    return a > b ? a : b;
  }
  return 0;
}
uint32_t grey_present_us(void) {
  // Predict the next picture's presentation from measured complete-picture
  // release intervals. A repeated picture still consumes an entire cycle.
  if (oled_kind != OLED_SPI) return 19968u;
  if (!frame_marked) return 0;
  const uint32_t period = period_us ? period_us : active_bits * active_us;
  const uint32_t age = age_us(frame_at), taken = !plane && (step < TOP || step == WAIT) ? period : 0;   // the next release has its picture already
  return taken + (age < period ? period - age : 0);
}
void grey_poll(void) {
  static uint32_t list[8], at, count;
  if (oled_kind == OLED_SPI) {
    if (SPI_CMD & SPI_BUSY) return;
    if (left) { left -= 8u; send_eight(!left); return; }
    count = next_units(list);
    if (count) send_units(list, count);
  } else if (oled_kind == OLED_GPIO) {
    if (at < count) { queue[head++ & (QUEUE - 1u)] = (uint16_t)list[at++]; oled_poll(); return; }
    if (left) {
      const uint32_t i = 128u - left--, b = data[i >> 2] >> ((i & 3u) * 8u) & 255u;
      queue[head++ & (QUEUE - 1u)] = (uint16_t)(b | (left ? 0u : STOP)); oled_poll(); return;
    }
    at = 0; count = next_units(list);
  }
}
Planes *grey_next(void) { return oled_kind && !ready ? &sets[showing ^ 1u] : 0; }
void grey_commit(void) { ready_bits = grey_bits; ready = 1; }
void grey_set(uint32_t bits) {
  // The new quantization applies only when its complete buffer is consumed.
  // Changing shade count must not cut an existing bitplane sequence short.
  grey_bits = oled_kind == OLED_GPIO ? 1u : bits < 1u ? 1u : bits > 4u ? 4u : bits;
  quant_start(grey_bits);
}

uint32_t grey_start(void) {
  for (uint32_t s = 0; s < 2u; ++s) for (uint32_t i = 0; i < sizeof(Planes) / 4u; ++i) ((uint32_t *)&sets[s])[i] = 0;
  oled_start();
  if (!oled_kind) return 0;
  for (uint32_t v = 0; v < 256u; ++v) { uint32_t w[2] = {0, 0}; (void)oled_encode((uint8_t *)w, v); units[v][0] = w[0]; units[v][1] = w[1]; }
  // Minespclone's tuned numbers: fastest picture clock, short charging, scan from below, rows turned by 16 so that the first
  // 16 rows of every scan are the scroller.
  static const uint32_t greys[] FLASH = {ADDRESS, 0x00, 0xD5, 0xF0, 0xD9, 0x32, 0xDB, 0x00, 0xC0, 0xD3, 0x10, 0x70, 0xA8, STOP | 0x0Fu};
  static const uint32_t plain[] FLASH = {ADDRESS, 0x00, 0xC0, STOP | 0x40u};
  const uint32_t spi = oled_kind == OLED_SPI, n = spi ? sizeof greys / 4u : sizeof plain / 4u;
  for (uint32_t i = 0; i < n; ++i) queue[head++ & (QUEUE - 1u)] = (uint16_t)(spi ? greys[i] : plain[i]);
  while (queued()) (void)oled_poll();
  if (spi) {
    while (SPI_CMD & SPI_BUSY) {}
    REG(0x118) = (GREY_SPI_DIV - 1u) << 12 | GREY_SPI_DIV / 2u;
  }
  grey_set(grey_bits);
  active_bits = grey_bits; active_us = grey_plane_us;
  step = spi ? WAIT : 0u; plane = 0; parked = cycles();
  return oled_kind;
}

#if MOVIE_COPY
#include "loading.h"
// The same dots in every plane, so it does not matter which one the panel shows while nobody has time for it. This ends in the part
// of a cycle where the panel scans all 64 rows, and there it can stay as long as it wants.
static void loading_dots(Planes *p, uint32_t x, uint32_t y, uint32_t column) {
  for (uint32_t j = 0; j < 8u; ++j) if (column >> j & 1u) {
    const uint32_t up = 63u - (y + j), page = up >> 3, bit = 1u << ((x & 3u) * 8u + (up & 7u));   // the panel is upside down, quant.c
    if (page >= 6u) p->top[(page - 6u) * 32u + (x >> 2)] |= bit;
    else for (uint32_t k = 0; k < 4u; ++k) p->planes[k][page * 32u + (x >> 2)] |= bit;
  }
}
void grey_loading(const char *title, const char *name, uint32_t part) {
  const uint32_t from = cycles(), before = grey_shown;
  Planes *p;
  if (!oled_kind) return;
  while (!(p = grey_next())) { grey_poll(); if (age_us(from) > 200000u) return; }
  for (uint32_t i = 0; i < sizeof(Planes) / 4u; ++i) ((uint32_t *)p)[i] = 0;
  uint8_t columns[128];
  if (title) {
    loading_columns(columns, title, 0); for (uint32_t x = 0; x < 128u; ++x) loading_dots(p, x, LOADING_TITLE_Y, columns[x]);
    for (uint32_t x = 0; x < 128u; ++x) loading_dots(p, x, LOADING_BAR_Y, loading_bar(x, part));
    loading_columns(columns, name, 1); for (uint32_t x = 0; x < 128u; ++x) loading_dots(p, x, LOADING_NAME_Y, columns[x]);
  }
  grey_commit(); ready_bits = 1;                          // no greys: one plane is the whole picture, so it is there sooner
  while (age_us(from) < 300000u) {
    if (grey_shown != before && !left && (oled_kind == OLED_GPIO ? step == 8u && !queued() : step == PARK && !(SPI_CMD & SPI_BUSY))) return;
    grey_poll(); if (oled_kind == OLED_GPIO) (void)oled_poll();
  }
}
#endif
