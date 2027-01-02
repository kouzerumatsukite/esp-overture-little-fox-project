#include "renderer-choice.h"
// The demo on a colour TFT, an ILI9341 or an ST7735, over the ESP8266's HSPI. Built with TFT=ili9341 or TFT=st7735, see build.sh.
//
// Wiring (NodeMCU or Wemos D1 mini names):   SCK D5 (GPIO14)   MOSI/SDA D7 (GPIO13)   CS D8 (GPIO15)   DC/A0 D1 (GPIO5)
//                                             RST D2 (GPIO4), or 3V3 with TFT_RST=-1   VCC and LED 3V3   GND GND   MISO not needed
// TFT_DC and TFT_RST can be 4, 5 or 12 instead. Sound stays on GPIO3 (RX), the FLASH button on GPIO0 and the LED on GPIO2.
//
// The demo draws the same picture as for the OLED: 128 x 48 shades as the eye sees them, 0 to 255, and the 16 rows of words above.
// A TFT has real shades, so nothing has to blink: every shade becomes a colour between a dark and a light one, with a 2 x 2 pattern
// for what falls between two steps of RGB565. At twice the size, every dot of the demo gets all four of the pattern, so the picture
// has more steps than RGB565 has. The words are in their own colour, as on the yellow rows of a two-coloured OLED.
//
// A TFT keeps its picture by itself, so unlike grey.c there is no timetable: what is sent is simply shown, and the sound goes first.
// One picture is 16 KB (ST7735, as big as the demo) or 64 KB (ILI9341, twice as big): 6.5 ms at 20 MHz, 13 ms at 40 MHz.
#include "tft.h"
#if MOVIE_COPY
#include "loading.h"
#endif
#include "board.h"
#if TFT_COLOR
#include "color332.h"
#if COLOR_ART
#include "color888.h"
#endif
#endif

#if TFT == TFT_ST7735
#define PANEL_W 160u
#define PANEL_H 128u
#define PANEL_SCALE 1u
#define PANEL_DIV 4u                                    // 20 MHz. The datasheet says 15, most panels take 40
#define PANEL_MADCTL 0xA8u                              // across, colours in BGR order
#elif TFT == TFT_ILI9341
#define PANEL_W 320u
#define PANEL_H 240u
#define PANEL_SCALE 2u
#define PANEL_DIV 2u                                    // 40 MHz
#define PANEL_MADCTL 0x28u                              // across, colours in BGR order
#else
#error "TFT must be TFT_ILI9341 (1) or TFT_ST7735 (2)"
#endif

#ifndef TFT_W
#define TFT_W PANEL_W
#endif
#ifndef TFT_H
#define TFT_H PANEL_H
#endif
#ifndef TFT_SCALE
#define TFT_SCALE PANEL_SCALE                           // 1 to 3; the demo is 128 x 64 dots
#endif
#ifndef TFT_SPI_DIV
#define TFT_SPI_DIV PANEL_DIV                           // 80 MHz / this. Wrong or missing dots: try a bigger one
#endif
#ifndef TFT_MADCTL
#define TFT_MADCTL PANEL_MADCTL
#endif
#ifndef TFT_FLIP
#define TFT_FLIP 0                                      // 1 = turned round by half, for panels that show it upside down
#endif
#ifndef TFT_RGB
#define TFT_RGB 0                                       // 1 = red and blue were swapped
#endif
#ifndef TFT_INVERT
#define TFT_INVERT 0                                    // 1 = some ST7735 and ST7789 panels show light as dark
#endif
#ifndef TFT_X_OFF
#define TFT_X_OFF 0                                     // some ST7735 panels begin a few dots in: 1 or 2
#endif
#ifndef TFT_Y_OFF
#define TFT_Y_OFF 0
#endif
#ifndef TFT_FILTER
#define TFT_FILTER 0
#endif
#if TFT_FILTER != 0 && TFT_FILTER != 1
#error "TFT_FILTER must be 0 or 1"
#endif
#ifndef TFT_LOOK
#define TFT_LOOK 0
#endif

#if TFT_SCALE < 1 || TFT_SCALE > 3 || 128 * TFT_SCALE > TFT_W || 64 * TFT_SCALE > TFT_H
#error "the demo (128 x 64 dots at TFT_SCALE) does not fit on this panel"
#endif
#if TFT_SPI_DIV < 2 || TFT_SPI_DIV > 64
#error "TFT_SPI_DIV is 2 to 64"
#endif
#define PIN_MUX(p) ((p) == 4 ? 0x83Cu : (p) == 5 ? 0x840u : 0x804u)
#define PIN_FN(p)  ((p) == 12 ? 3u : 0u)
#if (TFT_DC != 4 && TFT_DC != 5 && TFT_DC != 12) || (TFT_RST != -1 && TFT_RST != 4 && TFT_RST != 5 && TFT_RST != 12) || TFT_DC == TFT_RST
#error "TFT_DC and TFT_RST can be 4, 5 or 12 (TFT_RST also -1), and not the same"
#endif

#define SPI_CMD   REG(0x100)
#define SPI_CTRL  REG(0x108)
#define SPI_CTRL1 REG(0x10C)
#define SPI_CTRL2 REG(0x114)
#define SPI_CLOCK REG(0x118)
#define SPI_USER  REG(0x11C)
#define SPI_USER1 REG(0x120)
#define SPI_USER2 REG(0x124)
#define SPI_PIN   REG(0x12C)
#define SPI_FIFO  (&REG(0x140))
#define SPI_BUSY  (1u << 18)

#define X0 ((TFT_W - 128u * TFT_SCALE) / 2u)
#define Y0 ((TFT_H - 64u * TFT_SCALE) / 2u)

uint32_t tft_shown, tft_look = TFT_LOOK;
const char *const tft_look_names[TFT_LOOKS] = {"warm light", "yellow and blue, like the OLED", "white"};
// dark, light, words: 0xRRGGBB. The warm one is the light of the studio's full art
static const uint32_t looks[TFT_LOOKS][3] FLASH = {{0x0A0314u, 0xFFF0DAu, 0xFFD65Cu}, {0x000000u, 0x85D9FFu, 0xFFD640u}, {0x000000u, 0xFFFFFFu, 0xFFFFFFu}};
#if COLOR_ART
static uint32_t shown[W * H / 2u]; // two finished RGB565 pixels per word
#else
static uint32_t shown[W * H / 4u] SPARE;
#endif
static uint32_t top[64] SPARE;  // the picture on its way: the shades, four in a word, and the 16 rows of words
#if TLFS_FIELD_RENDERER
#if DOUBLE_ART
_Static_assert(TFT_W==320 && TFT_H==240 && TFT_SCALE==2, "double artwork requires 320x240");
#endif
#if (DOUBLE_ART && !ILI_FULLSCREEN) || (SCENE_STRIPS && TFT_MONITOR)
static uint8_t monitor_columns[128];
#elif !COLOR_ART
static uint32_t lut[4][128] SPARE;
#endif                      // shade -> RGB565 with its bytes swapped, two in a word, for every place of the 2 x 2 pattern
#if TFT_COLOR
static uint32_t full_color; // 0 luma, 1 RGB332, 2 RGB565
#endif
#else
#if DOUBLE_ART
_Static_assert(TFT_W==320 && TFT_H==240 && TFT_SCALE==2, "double artwork requires 320x240");
#if !ILI_FULLSCREEN || (TFT_MONITOR && !ILI_STAGE)
static uint8_t monitor_columns[128];
#endif
#elif !COLOR_ART
static uint32_t lut[4][128] SPARE;
#endif                      // shade -> RGB565 with its bytes swapped, two in a word, for every place of the 2 x 2 pattern
#if TFT_COLOR
static uint32_t full_color; // 0 luma, 1 RGB332, 2 RGB565
#endif
#if DOUBLE_ART && ILI_BATCH_STRIPS
// Only the packed wire buffer is read by tft_poll. Unlike the compositing
// arena, its contents stay immutable while the next row/strip is drawn.
static const uint32_t *ili_wire;
static unsigned ili_words;
#if !ILI_STAGE
static uint32_t ili_lines[2][STRIP_WIDTH/2] SPARE;
#endif
#endif
#endif
#if MOVIE_DOUBLE
static uint32_t big_picture, big_end, big_field;       // the picture comes in strips of 24 rows; up to here they are in `shown`. Field 1, 2: even, odd rows
#endif
static uint32_t dark, words, sending, row, dc;          // row: of the panel, from the top of the demo
static uint32_t clear, left, then;                     // the whole panel goes dark first: after other colours. left: bytes of that, then: a picture follows
#if TFT_NATIVE
_Static_assert(TFT_W==TFT_NATIVE_W && TFT_H==TFT_NATIVE_H, "native sink requires a 320x240 panel");
_Static_assert(TFT_NATIVE_W*TFT_NATIVE_ROWS*2u<=sizeof(shown), "reuse existing transfer buffer");
enum { NATIVE_IDLE, NATIVE_PROGRESSIVE, NATIVE_FIELD };
static FieldSchedule schedule;
uint32_t tft_fields, tft_pairs;
static uint32_t native_frame, native_y, native_at, native_words;
#endif

// ---- The SPI ---------------------------------------------------------------------------------
static void idle(void) { while (SPI_CMD & SPI_BUSY) {} }
static inline void go(uint32_t bytes) {
  SPI_USER1 = (SPI_USER1 & ~(0x1FFu << 17)) | (bytes * 8u - 1u) << 17;
  SPI_CMD |= SPI_BUSY;
#ifndef __XTENSA__                                      // PC tests: nothing moves the bytes, so hand them over and be done
  uint8_t b[64];
  for (uint32_t i = 0; i < bytes; ++i) b[i] = (uint8_t)(SPI_FIFO[i >> 2] >> ((i & 3u) * 8u));
  tft_wire(b, bytes, dc);
  SPI_CMD &= ~SPI_BUSY;
#endif
}
static void pin(uint32_t p, uint32_t high) { REG(high ? 0x304 : 0x308) = 1u << p; }
static void send(const uint8_t *b, uint32_t count) {    // at most 64
  uint32_t w[16] = {0};
  for (uint32_t i = 0; i < count; ++i) w[i >> 2] |= (uint32_t)b[i] << ((i & 3u) * 8u);
  idle();
  for (uint32_t i = 0; i < 16u; ++i) SPI_FIFO[i] = w[i];
  go(count);
}
static void command(uint32_t c, const uint8_t *data, uint32_t count) {
  const uint8_t b = (uint8_t)c;
  idle(); pin(TFT_DC, dc = 0); send(&b, 1);
  idle(); pin(TFT_DC, dc = 1); if (count) send(data, count);
}
static void sleep_ms(uint32_t ms) { const uint32_t from = cycles(); while (cycles() - from < ms * 1000u * CPU_MHZ) {} }
static void window(uint32_t x, uint32_t y, uint32_t w, uint32_t h) {   // then RAMWR: dots follow, left to right, top to bottom
  x += TFT_X_OFF; y += TFT_Y_OFF;
  const uint8_t cols[4] = {(uint8_t)(x >> 8), (uint8_t)x, (uint8_t)((x + w - 1u) >> 8), (uint8_t)(x + w - 1u)};
  const uint8_t rows_[4] = {(uint8_t)(y >> 8), (uint8_t)y, (uint8_t)((y + h - 1u) >> 8), (uint8_t)(y + h - 1u)};
  command(0x2A, cols, 4); command(0x2B, rows_, 4); command(0x2C, 0, 0);
}

#if TLFS_FIELD_RENDERER
#if TFT_NATIVE || SCENE_STRIPS
// RAMWR resets the column cursor. Keep CASET for the rest of this field.
static void field_window(unsigned x,unsigned y,unsigned width,int first) {
  if (first) { window(x,y,width,1); return; }
  y+=TFT_Y_OFF;
  const uint8_t page[4]={y>>8,y,y>>8,y};
  command(0x2B,page,4);
  command(0x2C,0,0);
}
#endif

#if TFT_MONITOR
// The compiled show leaves a black border. Update it only at report time,
// without touching the scrolling text, artwork, or picture counters.
static void digits(char *p, uint32_t value) {
  p[0] = value >= 100 ? '0' + value / 100 : ' ';
  p[1] = value >= 10 ? '0' + value / 10 % 10 : ' ';
  p[2] = '0' + value % 10;
}
void tft_monitor(uint32_t fps, uint32_t draw, uint32_t display) {
  if (Y0 < 8u * TFT_SCALE) return;
  char label[] = "FPS000 DRAW000% TFT000%";
  digits(label+3, fps);
  digits(label+11, draw);
  digits(label+19, display);
  uint8_t columns[128] = {0};
  uint32_t n = 0;
  for (unsigned i = 0; label[i]; ++i) {
    const uint32_t *glyph = title_font[label[i]-32];
    for (unsigned k = 0; k < (glyph[1] >> 24) && n < sizeof columns; ++k)
      columns[n++] = glyph[k >> 2] >> (8 * (k & 3));
  }
#if ST_STRIPS
  for (unsigned i=0; i<128; ++i) monitor_columns[i]=columns[i];
  if (st_full) return;
#elif DOUBLE_ART
  for (unsigned i=0; i<128; ++i) monitor_columns[i] = columns[i];
  return;
#endif
  while (sending) demo_poll();
  window(X0, (Y0 - 8u*TFT_SCALE)/2u, 128u*TFT_SCALE, 8u*TFT_SCALE);
  for (unsigned y = 0; y < 8u*TFT_SCALE; ++y) {
    for (unsigned x = 0; x < 128u*TFT_SCALE; x += 32) {
      uint8_t pixels[64];
      for (unsigned i = 0; i < 32; ++i)
        pixels[2*i] = pixels[2*i+1] = (columns[(x+i)/TFT_SCALE] >> (y/TFT_SCALE)) & 1u ? 255 : 0;
      send(pixels, sizeof pixels);
    }
    demo_poll();
  }
  idle();
}
#endif
#else
#if TFT_MONITOR
// The compiled show leaves a black border. Update it only at report time,
// without touching the scrolling text, artwork, or picture counters.
static void digits(char *p, uint32_t value) {
  p[0] = value >= 100 ? '0' + value / 100 : ' ';
  p[1] = value >= 10 ? '0' + value / 10 % 10 : ' ';
  p[2] = '0' + value % 10;
}
void tft_monitor(uint32_t fps, uint32_t draw, uint32_t display) {
  if (Y0 < 8u * TFT_SCALE) return;
  char label[] = "FPS000 DRAW000% TFT000%";
  digits(label+3, fps);
  digits(label+11, draw);
  digits(label+19, display);
  uint8_t columns[128] = {0};
  uint32_t n = 0;
  for (unsigned i = 0; label[i]; ++i) {
    const uint32_t *glyph = title_font[label[i]-32];
    for (unsigned k = 0; k < (glyph[1] >> 24) && n < sizeof columns; ++k)
      columns[n++] = glyph[k >> 2] >> (8 * (k & 3));
  }
#if DOUBLE_ART && !ILI_STAGE
  for (unsigned i=0; i<128; ++i) monitor_columns[i] = columns[i];
  return;
#endif
  while (sending) demo_poll();
  window(X0, (Y0 - 8u*TFT_SCALE)/2u, 128u*TFT_SCALE, 8u*TFT_SCALE);
  for (unsigned y = 0; y < 8u*TFT_SCALE; ++y) {
    for (unsigned x = 0; x < 128u*TFT_SCALE; x += 32) {
      uint8_t pixels[64];
      for (unsigned i = 0; i < 32; ++i)
        pixels[2*i] = pixels[2*i+1] = (columns[(x+i)/TFT_SCALE] >> (y/TFT_SCALE)) & 1u ? 255 : 0;
      send(pixels, sizeof pixels);
    }
    demo_poll();
  }
  idle();
}
#endif
#endif

// ---- Colours -----------------------------------------------------------------------------------
// One channel, from dark to light at shade v, in `steps` steps, with `eighths` of a step added before it is cut: 1, 3, 5, 7 for the pattern
static uint32_t channel(uint32_t from, uint32_t to, uint32_t v, uint32_t steps, uint32_t eighths) {
  const uint32_t x = from * 255u + (to - from) * v;    // to >= from in every look, 0 to 65025
  const uint32_t q = (8u * x * steps + eighths * 65025u) / (8u * 65025u);
  return q > steps ? steps : q;
}
static uint32_t colour(uint32_t from, uint32_t to, uint32_t v, uint32_t eighths) {
  const uint32_t r = channel(from >> 16 & 255u, to >> 16 & 255u, v, 31u, eighths), g = channel(from >> 8 & 255u, to >> 8 & 255u, v, 63u, eighths),
                 b = channel(from & 255u, to & 255u, v, 31u, eighths), p = r << 11 | g << 5 | b;
  return (p >> 8 | (p & 255u) << 8) & 0xFFFFu;          // the panel wants the high byte first
}
void tft_set_look(uint32_t look) {
  tft_look = look % TFT_LOOKS;
  const uint32_t from = looks[tft_look][0], to = looks[tft_look][1];
#if !COLOR_ART
  static const uint32_t rank[4] = {1u, 5u, 7u, 3u};    // eighths for x even/odd, y even, then y odd: the 2 x 2 Bayer pattern
  for (uint32_t t = 0; t < 4u; ++t) for (uint32_t v = 0; v < 256u; v += 2u)
    lut[t][v >> 1] = colour(from, to, v, rank[t]) | colour(from, to, v + 1u, rank[t]) << 16;
#else
  (void)to;
#endif
  dark = colour(from, from, 0, 4u);
  words = colour(looks[tft_look][2], looks[tft_look][2], 0, 4u);
  clear = 1;                                            // the edge around the demo, in the new dark
}

// ---- Pictures ----------------------------------------------------------------------------------
static inline uint32_t shade_at(uint32_t x, uint32_t y) {
  return shown[(y * W + x) >> 2] >> ((x & 3u) * 8u) & 255u;
}
#if TFT_FILTER && TFT_SCALE > 1
// Bilinear reconstruction at panel-pixel centers; clamp at the art border and
// interpolate luma before the existing RGB565 LUT/dither. No larger buffer.
static inline uint32_t smooth_dot(uint32_t x, uint32_t y) {
  int32_t u = (int32_t)((2u*x+1u)*128u/TFT_SCALE)-128, v = (int32_t)((2u*y+1u)*128u/TFT_SCALE)-128;
  if (u < 0) u = 0;
  if (v < 0) v = 0;
  if (u > (W-1)*256) u = (W-1)*256;
  if (v > (H-1)*256) v = (H-1)*256;
  const uint32_t x0 = (uint32_t)u >> 8, y0 = (uint32_t)v >> 8, fx = (uint32_t)u & 255u, fy = (uint32_t)v & 255u;
  const uint32_t x1 = x0 + (x0+1u < W), y1 = y0 + (y0+1u < H);
  const uint32_t a = shade_at(x0,y0)*(256u-fx)+shade_at(x1,y0)*fx;
  const uint32_t b = shade_at(x0,y1)*(256u-fx)+shade_at(x1,y1)*fx;
  return (a*(256u-fy)+b*fy+32768u)>>16;
}
#endif
#if TFT_COLOR
static inline uint32_t color_dot(uint32_t across, uint32_t row_) {
#if TFT_FILTER && TFT_SCALE > 1
  int32_t u=(int32_t)((2u*across+1u)*128u/TFT_SCALE)-128;
  int32_t v=(int32_t)((2u*row_+1u)*128u/TFT_SCALE)-128;
  if(u<0)u=0;
  if(v<0)v=0;
  if(u>(W-1)*256)u=(W-1)*256;
  if(v>(H-1)*256)v=(H-1)*256;
  const uint32_t x=(uint32_t)u>>8,y=(uint32_t)v>>8,fx=(uint32_t)u&255u,fy=(uint32_t)v&255u;
  const uint32_t x1=x+(x+1u<W),y1=y+(y+1u<H);
  return rgb332_bilinear565(shade_at(x,y),shade_at(x1,y),shade_at(x,y1),shade_at(x1,y1),fx,fy);
#else
  return rgb332_to565(shade_at(across/TFT_SCALE,row_/TFT_SCALE));
#endif
}
#endif
static inline uint32_t dot(uint32_t across, uint32_t row_, uint32_t t) {
  const uint32_t x = across / TFT_SCALE, y = row_ / TFT_SCALE;
#if TFT_COLOR
  if (full_color) {
    if(y<16u) return top[y*4u+(x>>5)]>>(31u-(x&31u))&1u ? words : 0;
#if COLOR_ART
    if (full_color == 2) {
      const unsigned i = (y-16)*W+x;
      const uint32_t c = (shown[i>>1] >> (16*(i&1))) & 65535u;
      return ((c&255u)<<8) | (c>>8);
    }
#endif
    const uint32_t p=color_dot(across,row_-16u*TFT_SCALE);
    return (p>>8 | (p&255u)<<8)&65535u;
  }
#endif
  if (y < 16u) return top[y * 4u + (x >> 5)] >> (31u - (x & 31u)) & 1u ? words : dark;
#if TFT_FILTER && TFT_SCALE > 1
  const uint32_t v = smooth_dot(across, row_-16u*TFT_SCALE);
#else
  const uint32_t v = shade_at(x,y-16u);
#endif
#if COLOR_ART
  static const uint32_t rank[4] = {1,5,7,3};
  return colour(looks[tft_look][0],looks[tft_look][1],v,rank[t]);
#else
  return lut[t][v >> 1] >> ((v & 1u) * 16u) & 0xFFFFu;
#endif
}
static void begin(uint32_t picture) {
  if (clear) { clear = 0; window(0, 0, TFT_W, TFT_H); left = TFT_W * TFT_H * 2u; }
  else { window(X0, Y0, 128u * TFT_SCALE, 64u * TFT_SCALE); row = 0; }
  then = picture; sending = 1;
}
#if TLFS_FIELD_RENDERER
#if SCENE_STRIPS
// The producer packs one row while demo_poll feeds the other to HSPI.
// IRAM is word-only. Each row is a whole number of 64-byte FIFO loads.
_Static_assert(PANEL_W%32==0,"scanline must fit whole FIFO bursts");
static uint32_t lines[2][PANEL_W/2] SPARE;
static unsigned writing, line_words;
static const uint32_t *line_read;
#endif
HOT void tft_poll(void) {                               // 32 dots of the panel: 16 words
  static uint32_t across;
  if (!sending || (SPI_CMD & SPI_BUSY)) return;
  volatile uint32_t *fifo = SPI_FIFO;
#if SCENE_STRIPS
  if (line_words) {
    for (unsigned i=0;i<16;++i) fifo[i]=line_read[i];
    line_read+=16;
    go(64);
    if (!(line_words-=16)) sending=0;
    return;
  }
#endif
#else
HOT void tft_poll(void) {                               // 32 dots of the panel: 16 words
  static uint32_t across;
#if DOUBLE_ART && ILI_BATCH_STRIPS
  if(ili_words) {
    if(SPI_CMD & SPI_BUSY)return;
    for(unsigned i=0;i<16;++i)SPI_FIFO[i]=*ili_wire++;
    go(64);ili_words-=16;return;
  }
#endif
  if (!sending || (SPI_CMD & SPI_BUSY)) return;
  volatile uint32_t *fifo = SPI_FIFO;
#endif
#if TFT_NATIVE
  if (native_words) {
    // 320 pixels is divisible by the 32-pixel FIFO payload; even a
    // one-row strip needs no special tail. RGB565 host-order pairs.
    for (uint32_t i=0;i<16u;++i) {
      const uint32_t p=shown[native_at++];
      fifo[i]=((p&0x00FF00FFu)<<8)|((p&0xFF00FF00u)>>8);
    }
    go(64);
    if (!(native_words-=16u)) sending=0;
    return;
  }
#endif
  if (left) {
    const uint32_t bytes = left < 64u ? left : 64u;
    uint32_t edge=dark;
#if TFT_COLOR
    if(full_color) edge=0;
#endif
    for (uint32_t i = 0; i < 16u; ++i) fifo[i] = edge | edge << 16;
    go(bytes);
    if (!(left -= bytes)) { if (then) begin(1); else sending = 0; }
    return;
  }
#if MOVIE_DOUBLE
  if (big_picture && row >= 32u) {                        // below the words: a dot for each dot of the panel, once its strip is there
    if (row - 32u >= big_end) return;
    if (big_field && !across) {                           // each row has its own place. The columns are still those of begin()
      const uint32_t y = Y0 + 32u + (row - 32u) * 2u + big_field - 1u + TFT_Y_OFF; const uint8_t page[4] = {(uint8_t)(y >> 8), (uint8_t)y, (uint8_t)(y >> 8), (uint8_t)y};
      command(0x2B, page, 4); command(0x2C, 0, 0); idle();
    }
    const uint32_t *p = shown + (row - 32u + 24u - big_end) * 128u + (across >> 1);
    for (uint32_t i = 0; i < 16u; ++i) { const uint32_t c = *p++; fifo[i] = (c & 0x00FF00FFu) << 8 | (c >> 8 & 0x00FF00FFu); }
    across += 32u;
  } else {
#endif
  const uint32_t t = (row & 1u) << 1;
  for (uint32_t i = 0; i < 16u; ++i, across += 2u)
    fifo[i] = dot(across, row, t) | dot(across + 1u, row, t | 1u) << 16;
#if MOVIE_DOUBLE
  }
#endif
  go(64);
#if TLFS_FIELD_RENDERER
  if (across >= 128u * TFT_SCALE) {
    across = 0;
#if MOVIE_DOUBLE
    if (++row >= (big_picture && big_field ? 32u + 48u : 64u * TFT_SCALE)) {
#else
    if (++row >= 64u * TFT_SCALE) {
#endif
      sending = 0;
      ++tft_shown;
#if ST_STRIPS
      ++tft_updates;
#endif
    }
  }
}
uint32_t tft_busy(void) { return sending; }
#if TFT_NATIVE
static void native_drain(void) {
  // Keep sound serviced even during the last physical SPI transaction.
  while (sending || (SPI_CMD & SPI_BUSY)) demo_poll();
}
uint32_t tft_native_begin(void) {
  if (native_frame) return 0;
  native_drain();
  window(0,0,TFT_NATIVE_W,TFT_NATIVE_H);
  native_frame=NATIVE_PROGRESSIVE; native_y=0; native_at=0; native_words=0;
  // A later legacy frame must restore its margins and LUT background.
  clear=1;
  return 1;
}
static void native_copy(const uint32_t *pairs,uint32_t rows) {
  const uint32_t n=TFT_NATIVE_W*rows/2u;
  for (uint32_t i=0;i<n;++i) shown[i]=pairs[i];
  native_at=0; native_words=n; sending=1;
}
uint32_t tft_native_strip(const uint32_t *pairs,uint32_t y,uint32_t rows) {
  if (native_frame!=NATIVE_PROGRESSIVE || !pairs || ((uintptr_t)pairs&3u) || y!=native_y ||
      !rows || rows>TFT_NATIVE_ROWS || rows>TFT_NATIVE_H-native_y) return 0;
  native_drain();
  native_copy(pairs,rows);
  native_y+=rows;
  return 1;
}
uint32_t tft_native_end(void) {
  if (native_frame!=NATIVE_PROGRESSIVE || native_y!=TFT_NATIVE_H) return 0;
  native_drain();
  field_reset(&schedule,1);
  native_frame=NATIVE_IDLE; ++tft_shown;
  return 1;
}

void tft_native_cancel(void) {
  native_drain();
  native_frame=NATIVE_IDLE;
  field_reset(&schedule,0);
}

uint32_t tft_field_config(uint32_t policy, uint32_t first_parity) {
  if (native_frame || first_parity>1u ||
      (policy!=FIELD_COHERENT && policy!=FIELD_TEMPORAL)) return 0;
  schedule.policy=policy;
  schedule.first=first_parity;
  field_reset(&schedule,0);
  return 1;
}

uint32_t tft_field_begin(uint32_t parity,uint32_t audio_tick,uint32_t *snapshot_tick) {
  if (native_frame || !field_select(&schedule,parity,audio_tick,snapshot_tick)) return 0;
  native_frame=NATIVE_FIELD;
  native_y=parity;
  clear=1;
  return 1;
}

uint32_t tft_field_row(const uint32_t *pairs,uint32_t y) {
  if (native_frame!=NATIVE_FIELD || !pairs || ((uintptr_t)pairs&3u) ||
      y!=native_y || y>=TFT_NATIVE_H) return 0;
  native_drain();
  field_window(0,y,TFT_NATIVE_W,y<2u);
  native_copy(pairs,1);
  native_y+=2u;
  return 1;
}

uint32_t tft_field_end(void) {
  if (native_frame!=NATIVE_FIELD || native_y<TFT_NATIVE_H) return 0;
  native_drain();
  native_frame=NATIVE_IDLE;
  ++tft_fields;
  tft_pairs+=field_commit(&schedule);
  return 1;
}
#endif
#if COLOR_ART
uint32_t tft_dither = 1;
static inline uint32_t finish_pixel(uint32_t c, unsigned x, unsigned y) {
  return tft_dither ? rgb888_bayer565(c,x,y) : rgb888_to565(c);
}
// Anchor to the completed artwork before panel scaling. Both ILI passes
// share a 256x96 Bayer grid, including pixels saved for later interleaving.
static void pack_picture(const uint32_t *src, unsigned step, unsigned phase) {
  for (unsigned y=0; y<H; ++y) for (unsigned x=0; x<W; x+=2) {
    const unsigned i = y*W+x, v = step*y+phase;
    shown[i/2] = finish_pixel(src[i],step*x,v) |
                 ((uint32_t)finish_pixel(src[i+1],step*(x+1),v) << 16);
  }
}
#endif
#else
  if (across >= 128u * TFT_SCALE) { across = 0; if (++row >= 64u * TFT_SCALE) { sending = 0; ++tft_shown; } }
}
uint32_t tft_busy(void) {
#if DOUBLE_ART && ILI_BATCH_STRIPS
  return sending || ili_words;
#else
  return sending;
#endif
}
#if TFT_NATIVE
static void native_drain(void) {
  // Keep sound serviced even during the last physical SPI transaction.
  while (sending || (SPI_CMD & SPI_BUSY)) demo_poll();
}
uint32_t tft_native_begin(void) {
  if (native_frame) return 0;
  native_drain();
  window(0,0,TFT_NATIVE_W,TFT_NATIVE_H);
  native_frame=NATIVE_PROGRESSIVE; native_y=0; native_at=0; native_words=0;
  // A later legacy frame must restore its margins and LUT background.
  clear=1;
  return 1;
}
static void native_copy(const uint32_t *pairs,uint32_t rows) {
  const uint32_t n=TFT_NATIVE_W*rows/2u;
  for (uint32_t i=0;i<n;++i) shown[i]=pairs[i];
  native_at=0; native_words=n; sending=1;
}
uint32_t tft_native_strip(const uint32_t *pairs,uint32_t y,uint32_t rows) {
  if (native_frame!=NATIVE_PROGRESSIVE || !pairs || ((uintptr_t)pairs&3u) || y!=native_y ||
      !rows || rows>TFT_NATIVE_ROWS || rows>TFT_NATIVE_H-native_y) return 0;
  native_drain();
  native_copy(pairs,rows);
  native_y+=rows;
  return 1;
}
uint32_t tft_native_end(void) {
  if (native_frame!=NATIVE_PROGRESSIVE || native_y!=TFT_NATIVE_H) return 0;
  native_drain();
  field_reset(&schedule,1);
  native_frame=NATIVE_IDLE; ++tft_shown;
  return 1;
}

void tft_native_cancel(void) {
  native_drain();
  native_frame=NATIVE_IDLE;
  field_reset(&schedule,0);
}

uint32_t tft_field_config(uint32_t policy, uint32_t first_parity) {
  if (native_frame || first_parity>1u ||
      (policy!=FIELD_COHERENT && policy!=FIELD_TEMPORAL)) return 0;
  schedule.policy=policy;
  schedule.first=first_parity;
  field_reset(&schedule,0);
  return 1;
}

uint32_t tft_field_begin(uint32_t parity,uint32_t audio_tick,uint32_t *snapshot_tick) {
  if (native_frame || !field_select(&schedule,parity,audio_tick,snapshot_tick)) return 0;
  native_frame=NATIVE_FIELD;
  native_y=parity;
  clear=1;
  return 1;
}

uint32_t tft_field_row(const uint32_t *pairs,uint32_t y) {
  if (native_frame!=NATIVE_FIELD || !pairs || ((uintptr_t)pairs&3u) ||
      y!=native_y || y>=TFT_NATIVE_H) return 0;
  native_drain();
  // No intervening window commands within a field. RAMWR restarts at
  // the retained column origin after each single-row page selection.
  if (y<2u) window(0,y,TFT_NATIVE_W,1);
  else {
    const uint32_t page=y+TFT_Y_OFF;
    const uint8_t rows[4]={page>>8,(uint8_t)page,page>>8,(uint8_t)page};
    command(0x2B,rows,4);
    command(0x2C,0,0);
  }
  native_copy(pairs,1);
  native_y+=2u;
  return 1;
}

uint32_t tft_field_end(void) {
  if (native_frame!=NATIVE_FIELD || native_y<TFT_NATIVE_H) return 0;
  native_drain();
  native_frame=NATIVE_IDLE;
  ++tft_fields;
  tft_pairs+=field_commit(&schedule);
  return 1;
}
#endif
#if COLOR_ART
uint32_t tft_dither = 1;
static inline uint32_t finish_pixel(uint32_t c, unsigned x, unsigned y) {
#if DOUBLE_ART && ILI_BATCH_STRIPS
  const unsigned bias=tft_dither?rgb888_bayer_bias(x,y):127;
  return rgb888_quantize565(c,bias);
#else
  return tft_dither ? rgb888_bayer565(c,x,y) : rgb888_to565(c);
#endif
}
// Anchor to the completed artwork before panel scaling. Both ILI passes
// share a 256x96 Bayer grid, including pixels saved for later interleaving.
static void pack_picture(const uint32_t *src, unsigned step, unsigned phase) {
  for (unsigned y=0; y<H; ++y) for (unsigned x=0; x<W; x+=2) {
    const unsigned i = y*W+x, v = step*y+phase;
    shown[i/2] = finish_pixel(src[i],step*x,v) |
                 ((uint32_t)finish_pixel(src[i+1],step*(x+1),v) << 16);
  }
}
#endif
#endif
static void submit_picture(const uint8_t *px, uint32_t rows[16][4], uint32_t color) {
  while (sending) demo_poll();
#if MOVIE_DOUBLE
  big_picture = 0;
#endif
#if TFT_NATIVE
  // Explicit legacy submission abandons any incomplete native frame.
  // It does not increment the native frame counter.
  field_reset(&schedule,0);
  native_frame=NATIVE_IDLE; native_words=0;
#endif
#if TFT_COLOR
  if(full_color!=color){full_color=color;clear=1;}
#else
  (void)color;
#endif
  const uint32_t *from = (const uint32_t *)(const void *)px;   // px is aligned to 4
#if COLOR_ART
  if (color == 2) pack_picture(from,1,0);
  else
#endif
  for (unsigned i=0; i<W*H/4; ++i) shown[i]=from[i];
  for (uint32_t i = 0; i < 64u; ++i) top[i] = rows[i >> 2][i & 3u];
  begin(1);
}
void tft_show(const uint8_t *px, uint32_t rows[16][4]) { submit_picture(px,rows,0); }
#if MOVIE_DOUBLE
// A picture of 256 x 96 dots, in four strips. Strip k is packed while nothing of `shown` is needed any more, and sent while the next one is drawn
void tft_big_begin(uint32_t rows[16][4], uint32_t field) {
  while (sending) demo_poll();
  if (full_color != 2u) { full_color = 2u; clear = 1; }
  for (uint32_t i = 0; i < 64u; ++i) top[i] = rows[i >> 2][i & 3u];
  big_picture = 1; big_end = 0; big_field = field; begin(1);
}
void tft_big_strip(const uint32_t *px, uint32_t strip) {
  while (strip && (left || row < 32u + strip * 24u)) demo_poll();
  for (uint32_t y = 0; y < 24u; ++y) {
    uint32_t bias[4], *to = shown + y * 128u;
    for (uint32_t x = 0; x < 4u; ++x) bias[x] = tft_dither ? rgb888_bayer_bias(x, big_field ? y * 2u + big_field - 1u : y) : 127u;
    for (uint32_t x = 0; x < 256u; x += 4u, px += 4, to += 2) {
      to[0] = rgb888_quantize565(px[0], bias[0]) | rgb888_quantize565(px[1], bias[1]) << 16;
      to[1] = rgb888_quantize565(px[2], bias[2]) | rgb888_quantize565(px[3], bias[3]) << 16;
      if ((x & 127u) == 0u) demo_poll();
    }
  }
  big_end = strip * 24u + 24u;
}
#endif
#if TFT_COLOR
#if COLOR_ART
void tft_show_rgb888(const uint32_t *px, uint32_t rows[16][4]) {
  submit_picture((const uint8_t *)(const void *)px, rows, 2);
}
#endif
void tft_show_rgb332(const uint8_t *px, uint32_t rows[16][4]) { submit_picture(px,rows,1); }
#endif

#if TLFS_FIELD_RENDERER
#if SCENE_STRIPS
unsigned tft_updates;
int strip_field=-1;
static unsigned next_field, last_mode=~0u;
void tft_scan_begin(unsigned mode,int refresh) {
  strip_field=(mode&2u) && !refresh && mode==last_mode ? (int)next_field : -1;
  last_mode=mode;
}
static void queue_line(unsigned left,unsigned top,unsigned y,unsigned width,int first) {
  // Finish feeding the previous row before changing the address or reusing
  // its storage. The final burst already belongs to the hardware FIFO.
  while (sending) demo_poll();
  if (strip_field>=0) field_window(left,top+y,width,first);
  line_read=lines[writing];
  writing^=1;
  line_words=width/2;
  sending=1;
  tft_poll();
}
static void scan_end(void) {
  while (sending || (SPI_CMD & SPI_BUSY)) demo_poll();
  ++tft_updates;
  if (strip_field!=0) ++tft_shown;
  next_field=strip_field==0;
}
// The line buffers are independent of the effect maps in shown[].
uint8_t *tft_masks(void) { return (uint8_t *)shown; }
#endif

#if ST_STRIPS
_Static_assert(TFT_W==160 && TFT_H==128 && TFT_SCALE==1,"ST strip output needs a landscape 160x128 panel");
unsigned st_full;
static unsigned caption_color;
static int caption_valid;

static unsigned caption_dot(uint32_t rows[16][4],unsigned x,unsigned y) {
  return x<128 && y<16 && ((rows[y][x>>5]>>(31-(x&31)))&1u);
}

// Compact mode updates the separate caption only when its pixels change.
static void caption_update(uint32_t rows[16][4]) {
  int changed=!caption_valid || caption_color!=words;
  for (unsigned i=0;i<64;++i) {
    unsigned v=rows[i/4][i%4];
    changed |= top[i]!=v;
    top[i]=v;
  }
  if (!changed) return;
  caption_valid=1;
  caption_color=words;
  window(16,32,128,16);
  for (unsigned y=0;y<16;++y) for (unsigned x=0;x<128;x+=32) {
    uint8_t b[64];
    for (unsigned k=0;k<32;++k) {
      unsigned c=caption_dot(rows,x+k,y)?words:0;
      b[2*k]=c; b[2*k+1]=c>>8;
    }
    send(b,64); demo_poll();
  }
}

// Queue the original 128x64 picture (caption plus canvas). submit_picture
// drains the previous transfer only after the next canvas has been drawn.
// Returning to strips drains it before reusing shown[] for effect masks.
void tft_st_classic(const uint32_t *px,uint32_t rows[16][4]) {
  if (st_full) clear=1;
  st_full=0;
  strip_field=-1;
  last_mode=0;
  next_field=0;
  caption_valid=0;
  tft_show_rgb888(px,rows);
}

// Latch before planning. A mode change or restart replaces both fields.
void tft_st_begin(unsigned mode,int refresh,uint32_t rows[16][4]) {
  while (sending) demo_poll();
  st_full=mode&1u;
  if (!st_full && (last_mode&1u)) {
    window(0,0,160,128);
    for (int i=0;i<160*128/32;++i) {
      idle();
      for (int k=0;k<16;++k) SPI_FIFO[k]=0;
      go(64); demo_poll();
    }
    caption_valid=0;
  }
  tft_scan_begin(mode,refresh);
  if (!st_full) caption_update(rows);
  idle();
}

static inline uint32_t st_pixel(uint32_t rgb,uint32_t rows[16][4],unsigned x,unsigned y) {
  if (st_full) {
#if TFT_MONITOR
    if (y>=2 && y<10 && x>=16 && x<144 && ((monitor_columns[x-16]>>(y-2))&1)) return 65535;
#endif
    if (y>=109 && y<=126) {
      unsigned u=x-16,v=y-110;
      if (caption_dot(rows,u,v)) return (words>>8)|((words&255)<<8);
      if (caption_dot(rows,u-1,v)||caption_dot(rows,u+1,v)||
          caption_dot(rows,u,v-1)||caption_dot(rows,u,v+1)) return 0;
    }
  }
  return finish_pixel(rgb,x,y);
}

// A canvas fallback still uses the selected camera and field parity.
void tft_st_strip(uint32_t *px,uint32_t rows[16][4],unsigned first,int canvas) {
  const unsigned width=STRIP_WIDTH, height=STRIP_HEIGHT;
  const unsigned left=st_full?0:16, top_y=st_full?0:48;
  if (!first && strip_field<0) window(left,top_y,width,height);
#if ST_BATCH_STRIPS
  if (!canvas && !st_full && strip_field<0) {
    // Native compact mode has unused words after the two transition
    // strips. Keep a whole wire-order strip there, rather than waiting
    // at each row boundary. The next compositor never touches it.
    _Static_assert(ST_COMPACT_WORDS+ST_BATCH_WORDS<=STRIP_WORDS,"compact wire strip fits");
    while(sending) demo_poll();
    uint32_t *out=px+ST_COMPACT_WORDS;
    for(unsigned j=0;j<STRIP_ROWS;++j) {
      const uint32_t *src=px+j*W;
      const unsigned y=first+j;
      for(unsigned x=0;x<W;x+=2) {
        const unsigned a=finish_pixel(src[x],x,y), b=finish_pixel(src[x+1],x+1,y);
        *out++=((a&255)<<8)|(a>>8)|(b<<24)|((b&0xff00)<<8);
        if(!(x&31))demo_poll();
      }
    }
    line_read=px+ST_COMPACT_WORDS;
    line_words=ST_BATCH_WORDS; sending=1; tft_poll();
    if(first+STRIP_ROWS==height)scan_end();
    return;
  }
#endif
  for (unsigned j=0;j<STRIP_ROWS;++j) {
    unsigned y=strip_first(first)+(j<<(strip_field>=0));
    uint32_t *out=lines[writing];
    const uint32_t *line=canvas ? px+W*(st_full?(6*y+3)/16:y) : px+j*width;
    for (unsigned x=0;x<width;x+=32) {
      for (unsigned k=0;k<32;k+=2) {
        unsigned u=x+k;
        unsigned a=st_pixel(line[canvas && st_full ? ST_VIEW_X+(6*u+3)/16 : u],rows,u,y);
        unsigned b=st_pixel(line[canvas && st_full ? ST_VIEW_X+(6*u+9)/16 : u+1],rows,u+1,y);
        *out++=((a&255)<<8)|(a>>8)|(b<<24)|((b&0xff00)<<8);
      }
      demo_poll();
    }
    queue_line(left,top_y,y,width,y<2);
  }
  if (first+strip_span()==height) scan_end();
}
#endif

#if DOUBLE_ART

#if ILI_FULLSCREEN
// Draw the caption as a transparent panel-pixel overlay, not a letterbox.
static unsigned caption_at(uint32_t rows[16][4], int x, int y) {
  if (x<32 || x>=288 || y<204 || y>=236) return 0;
  unsigned u=(x-32)/2, v=(y-204)/2;
  return (rows[v][u>>5] >> (31-(u&31))) & 1u;
}
static uint16_t fullscreen_overlay(uint16_t c, uint32_t rows[16][4], unsigned x, unsigned y) {
  if (caption_at(rows,x,y)) return ((words & 255)<<8)|(words>>8);
  if (caption_at(rows,(int)x-1,(int)y) || caption_at(rows,(int)x+1,(int)y) ||
      caption_at(rows,(int)x,(int)y-1) || caption_at(rows,(int)x,(int)y+1)) return 0;
#if TFT_MONITOR
  if (y>=8 && y<24 && x>=32 && x<288 &&
      ((monitor_columns[(x-32)/2] >> ((y-8)/2)) & 1)) return 65535;
#endif
  return c;
}
#endif

// Direct native strip transfer. The caption and monitor only need one
// refresh per frame. Margins remain black after the initial screen clear.
void tft_strip(const uint32_t *px, uint32_t rows[16][4], unsigned first) {
#if ILI_FULLSCREEN
  const unsigned top=0;
  if (!first && strip_field<0) window(0,0,320,STRIP_HEIGHT);
#else
  uint32_t fifo[16];
  const unsigned top=80;
  if (!first) {
    if (strip_field<0) window(0,0,320,80);
    for (unsigned y=strip_first(0); y<80; y+=1+(strip_field>=0)) {
      if (strip_field>=0) field_window(0,y,320,y<2);
      for (unsigned x=0; x<320; x+=32) {
        uint32_t pair=0;
        for (unsigned k=0; k<32; ++k) {
          unsigned col=x+k, c=0;
          if (y>=40) {
            unsigned u=col*2/5, v=(y-40)*2/5;
            if ((rows[v][u>>5] >> (31-(u&31))) & 1) c=((words & 255)<<8)|(words>>8);
          } else if (y>=12 && y<28 && col>=32 && col<288) {
            if ((monitor_columns[(col-32)/2] >> ((y-12)/2)) & 1) c=65535;
          }
          c=((c&255)<<8)|(c>>8);
          if (k&1) fifo[k>>1]=pair|(c<<16);
          else pair=c;
        }
        idle();
        for (int i=0; i<16; ++i) SPI_FIFO[i]=fifo[i];
        go(64);
        demo_poll();
      }
    }
    if (strip_field<0) window(0,top,320,STRIP_HEIGHT);
  }
#endif
  const unsigned count=strip_count(first);
  for (unsigned j=0; j<count; ++j) {
    unsigned y=strip_first(first)+(j<<(strip_field>=0));
    uint32_t *out=lines[writing];
    for (unsigned x=0; x<320; x+=32) {
      for (unsigned k=0; k<32; k+=2) {
        unsigned a=finish_pixel(*px++,x+k,y);
        unsigned b=finish_pixel(*px++,x+k+1,y);
#if ILI_FULLSCREEN
        a=fullscreen_overlay(a,rows,x+k,y);
        b=fullscreen_overlay(b,rows,x+k+1,y);
#endif
        *out++=((a&255)<<8)|(a>>8)|(b<<24)|((b&0xff00)<<8);
      }
      demo_poll();
    }
    queue_line(0,top,y,320,top+y<2);
  }
  if (first+strip_span()>=STRIP_HEIGHT) scan_end();
}

// Reuse transfer storage for the first phase. No pending asynchronous transfer
// can own it here: the double renderer drains the panel before returning.
void tft_save_phase(const uint32_t *px, unsigned phase) {
  pack_picture(px,2,phase);
}

// Two horizontal phases fit at once. Select the destination rows belonging
// to this source parity after fitting the 256x96 artwork to 320x120.
// The second pass completes the same frozen picture.
void tft_show_double(const uint32_t *px, uint32_t rows[16][4], unsigned phase) {
  for (unsigned y=0; y<240; ++y) {
#if ILI_FULLSCREEN
    // Compatibility for effects the command planner cannot yet record.
    // Same cover crop and caption layout, but low-resolution sample phases.
    unsigned v=(2*y+1)/5;
#else
    unsigned v = y>=80 && y<200 ? ((y-80)*4+2)/5 : y;
#endif
    if ((v & 1) != phase) continue;
    window(0,y,320,1);
    for (unsigned x=0; x<320; x+=32) {
      uint8_t bytes[64];
      for (unsigned k=0; k<32; ++k) {
        unsigned col=x+k, c=0;
#if ILI_FULLSCREEN
        const unsigned u=2*ILI_VIEW_X+(2*col+1)/5, i=(v>>1)*W+(u>>1);
        c=(u&1) ? finish_pixel(px[i],u,v) : (shown[i>>1] >> (16*(i&1))) & 65535u;
        c=fullscreen_overlay(c,rows,col,y);
#else
        if (y>=80 && y<200) {
          const unsigned u=(col*4+2)/5, i=(v>>1)*W+(u>>1);
          c=(u&1) ? finish_pixel(px[i],u,v) : (shown[i>>1] >> (16*(i&1))) & 65535u;
        } else if (y>=40 && y<80) {
          unsigned u=col*2/5, v=(y-40)*2/5;
          if ((rows[v][u>>5] >> (31-(u&31))) & 1) c=((words & 255)<<8)|(words>>8);
        } else if (y>=12 && y<28 && col>=32 && col<288) {
          if ((monitor_columns[(col-32)/2] >> ((y-12)/2)) & 1) c=65535;
        }
#endif
        bytes[2*k]=c>>8;
        bytes[2*k+1]=c;
      }
      send(bytes,64);
      demo_poll();
    }
  }
  idle();
  if (phase) { ++tft_shown; ++tft_updates; }
}
#endif
#else
#if DOUBLE_ART
// The synchronous ILI path has no pending DMA or queued transfer.
uint8_t *tft_masks(void) { return (uint8_t *)shown; }

#if ILI_FULLSCREEN && !ILI_STAGE
// Draw the caption as a transparent panel-pixel overlay, not a letterbox.
static unsigned caption_at(uint32_t rows[16][4], int x, int y) {
  if (x<32 || x>=288 || y<204 || y>=236) return 0;
  unsigned u=(x-32)/2, v=(y-204)/2;
  return (rows[v][u>>5] >> (31-(u&31))) & 1u;
}
static uint16_t fullscreen_overlay(uint16_t c, uint32_t rows[16][4], unsigned x, unsigned y) {
  if (caption_at(rows,x,y)) return ((words & 255)<<8)|(words>>8);
  if (caption_at(rows,(int)x-1,(int)y) || caption_at(rows,(int)x+1,(int)y) ||
      caption_at(rows,(int)x,(int)y-1) || caption_at(rows,(int)x,(int)y+1)) return 0;
#if TFT_MONITOR
  if (y>=8 && y<24 && x>=32 && x<288 &&
      ((monitor_columns[(x-32)/2] >> ((y-8)/2)) & 1)) return 65535;
#endif
  return c;
}
#endif

#if ILI_BATCH_STRIPS
static void ili_drain(void){while(ili_words || (SPI_CMD & SPI_BUSY))demo_poll();}
static void ili_queue(const uint32_t *pairs,unsigned words_){
  ili_drain();ili_wire=pairs;ili_words=words_;tft_poll();
}
static inline uint32_t wire_pair(unsigned a,unsigned b){
  return ((a&255)<<8)|(a>>8)|(b<<24)|((b&0xff00)<<8);
}
#endif

#if ILI_STAGE
// A real 256x96 address window; no scaling or writes to unused margins.
// In field mode retain CASET and select just one physical row at a time.
static void stage_row(unsigned y,unsigned first) {
  if(first<2u) window(EXT_X0,EXT_Y0+y,STRIP_WIDTH,1);
  else {
    unsigned page=EXT_Y0+y+TFT_Y_OFF;
    const uint8_t bounds[4]={page>>8,page,page>>8,page};
    command(0x2B,bounds,4);command(0x2C,0,0);
  }
}
void tft_stage_strip(uint32_t *px,unsigned first,unsigned step) {
#if ILI_BATCH_STRIPS
  // 2048 RGB888 words + 256 transition scratch words leave 256 words
  // for two packed RGB565 rows. No extra framebuffer or static arena.
  _Static_assert(STRIP_WIDTH*(STRIP_ROWS+2)<=320*STRIP_STORAGE_ROWS,"stage wire rows fit");
  uint32_t *wire=px+STRIP_WIDTH*(STRIP_ROWS+1);
  if(step==1 && !first){ili_drain();window(EXT_X0,EXT_Y0,STRIP_WIDTH,STRIP_HEIGHT);}
  for(unsigned j=0;j<STRIP_ROWS;++j){
    unsigned y=first+j*step;
    uint32_t *out=wire+(j&1)*STRIP_WIDTH/2;
    // Previous row can transmit while this row is quantized.
    for(unsigned x=0;x<STRIP_WIDTH;x+=2){
      out[x/2]=wire_pair(finish_pixel(px[j*STRIP_WIDTH+x],x,y),
                         finish_pixel(px[j*STRIP_WIDTH+x+1],x+1,y));
      if(!(x&31))demo_poll();
    }
    if(step==2){ili_drain();stage_row(y,y);}
    ili_queue(out,STRIP_WIDTH/2);
  }
  if(first+STRIP_ROWS*step>=STRIP_HEIGHT){ili_drain();++tft_shown;}
#else
  uint32_t fifo[16];
  if(step==1 && !first)window(EXT_X0,EXT_Y0,STRIP_WIDTH,STRIP_HEIGHT);
  for(unsigned j=0;j<STRIP_ROWS;++j){
    unsigned y=first+j*step;
    if(step==2)stage_row(y,first+j*step);
    for(unsigned x=0;x<STRIP_WIDTH;x+=32){
      for(unsigned k=0;k<32;k+=2){
        unsigned a=finish_pixel(*px++,x+k,y),b=finish_pixel(*px++,x+k+1,y);
        fifo[k>>1]=((a&255)<<8)|(a>>8)|(b<<24)|((b&0xff00)<<8);
      }
      idle();for(unsigned k=0;k<16;++k)SPI_FIFO[k]=fifo[k];
      go(64);demo_poll();
    }
  }
  idle();
  if(first+STRIP_ROWS*step>=STRIP_HEIGHT)++tft_shown;
#endif
}
// Captions retain their exact 2x artwork in a separate 256x32 region.
// Only write changed logical rows. The stage counter excludes caption/HUD.
void tft_stage_caption(uint32_t rows[16][4]){
#if ILI_BATCH_STRIPS
  ili_drain();
#endif
  static uint32_t old_words;
  for(unsigned y=0;y<16;++y){
    unsigned changed=old_words!=words;
    for(unsigned i=0;i<4;++i)changed|=top[y*4+i]!=rows[y][i];
    if(!changed)continue;
    for(unsigned i=0;i<4;++i)top[y*4+i]=rows[y][i];
    window(EXT_X0,204+2*y,STRIP_WIDTH,2);
    for(unsigned j=0;j<2;++j)for(unsigned x=0;x<STRIP_WIDTH;x+=32){
      uint32_t fifo[16];
      for(unsigned k=0;k<16;++k){
        unsigned u=x/2+k,c=(rows[y][u>>5]>>(31-(u&31)))&1u?words:0;
        fifo[k]=c|(c<<16);
      }
      idle();for(unsigned k=0;k<16;++k)SPI_FIFO[k]=fifo[k];go(64);demo_poll();
    }
  }
  idle();old_words=words;
}
void tft_strip(uint32_t *px,uint32_t rows[16][4],unsigned first) {
  (void)rows;tft_stage_strip(px,first,1);
}
#else
// Direct native strip transfer. The caption and monitor only need one
// refresh per frame. Margins remain black after the initial screen clear.
void tft_strip(uint32_t *px, uint32_t rows[16][4], unsigned first) {
#if !ILI_FULLSCREEN || !ILI_BATCH_STRIPS
  uint32_t fifo[16];
#endif
#if ILI_FULLSCREEN
  if (!first) {
#if ILI_BATCH_STRIPS
    ili_drain();
#endif
    window(0,0,320,STRIP_HEIGHT);
  }
#else
  if (!first) {
    window(0,0,320,80);
    for (unsigned y=0; y<80; ++y) for (unsigned x=0; x<320; x+=32) {
      uint32_t pair=0;
      for (unsigned k=0; k<32; ++k) {
        unsigned col=x+k, c=0;
        if (y>=40) {
          unsigned u=col*2/5, v=(y-40)*2/5;
          if ((rows[v][u>>5] >> (31-(u&31))) & 1) c=((words & 255)<<8)|(words>>8);
        } else if (y>=12 && y<28 && col>=32 && col<288) {
          if ((monitor_columns[(col-32)/2] >> ((y-12)/2)) & 1) c=65535;
        }
        c=((c&255)<<8)|(c>>8);
        if (k&1) fifo[k>>1]=pair|(c<<16);
        else pair=c;
      }
      idle();
      for (int i=0; i<16; ++i) SPI_FIFO[i]=fifo[i];
      go(64);
      demo_poll();
    }
  }
#if ILI_BATCH_STRIPS
  ili_drain();
#endif
  window(0,80+first,320,STRIP_ROWS);
#endif
#if ILI_BATCH_STRIPS
  for(unsigned y=0;y<STRIP_ROWS;++y){
    uint32_t *out=ili_lines[y&1];
    for(unsigned x=0;x<320;x+=2){
      unsigned a=finish_pixel(*px++,x,first+y),b=finish_pixel(*px++,x+1,first+y);
#if ILI_FULLSCREEN
      a=fullscreen_overlay(a,rows,x,first+y);
      b=fullscreen_overlay(b,rows,x+1,first+y);
#endif
      out[x/2]=wire_pair(a,b);
      if(!(x&31))demo_poll();
    }
    ili_queue(out,320/2);
  }
  if(first+STRIP_ROWS==STRIP_HEIGHT){ili_drain();++tft_shown;}
#else
  for (unsigned y=0; y<STRIP_ROWS; ++y) for (unsigned x=0; x<320; x+=32) {
    for (unsigned k=0; k<32; k+=2) {
      unsigned a=finish_pixel(*px++,x+k,first+y);
      unsigned b=finish_pixel(*px++,x+k+1,first+y);
#if ILI_FULLSCREEN
      a=fullscreen_overlay(a,rows,x+k,first+y);
      b=fullscreen_overlay(b,rows,x+k+1,first+y);
#endif
      fifo[k>>1]=((a&255)<<8)|(a>>8)|(b<<24)|((b&0xff00)<<8);
    }
    idle();
    for (int i=0; i<16; ++i) SPI_FIFO[i]=fifo[i];
    go(64);
    demo_poll();
  }
  idle();
  if (first+STRIP_ROWS==STRIP_HEIGHT) ++tft_shown;
#endif
}

#endif // !ILI_STAGE

// Reuse transfer storage for the first phase. No pending asynchronous transfer
// can own it here: the double renderer drains the panel before returning.
void tft_save_phase(const uint32_t *px, unsigned phase) {
  pack_picture(px,2,phase);
}

// Two horizontal phases fit at once. Select the destination rows belonging
// to this source parity after fitting the 256x96 artwork to 320x120.
// The second pass completes the same frozen picture.
void tft_show_double(const uint32_t *px, uint32_t rows[16][4], unsigned phase) {
#if ILI_STAGE
  for(unsigned v=phase;v<STRIP_HEIGHT;v+=2){
    window(EXT_X0,EXT_Y0+v,STRIP_WIDTH,1);
    for(unsigned x=0;x<STRIP_WIDTH;x+=32){
      uint32_t fifo[16];
      for(unsigned k=0;k<32;k+=2){
        unsigned i=(v>>1)*W+(x+k)/2;
        unsigned a=(shown[i>>1]>>(16*(i&1)))&65535u,b=finish_pixel(px[i],x+k+1,v);
        fifo[k>>1]=((a&255)<<8)|(a>>8)|(b<<24)|((b&0xff00)<<8);
      }
      idle();for(unsigned k=0;k<16;++k)SPI_FIFO[k]=fifo[k];go(64);demo_poll();
    }
  }
  idle();if(INTERLACE||phase)++tft_shown;
  (void)rows;
#else
  for (unsigned y=0; y<240; ++y) {
#if ILI_EXTENDED
    unsigned v=y>=EXT_Y0&&y<EXT_Y0+2*H ? y-EXT_Y0 : y;
#elif ILI_FULLSCREEN
    // Compatibility for effects the command planner cannot yet record.
    // Same cover crop and caption layout, but low-resolution sample phases.
    unsigned v=(2*y+1)/5;
#else
    unsigned v = y>=80 && y<200 ? ((y-80)*4+2)/5 : y;
#endif
    if ((v & 1) != phase) continue;
    window(0,y,320,1);
    for (unsigned x=0; x<320; x+=32) {
      uint8_t bytes[64];
      for (unsigned k=0; k<32; ++k) {
        unsigned col=x+k, c=0;
#if ILI_EXTENDED
        if(col>=EXT_X0&&col<EXT_X0+2*W&&y>=EXT_Y0&&y<EXT_Y0+2*H){
          const unsigned u=col-EXT_X0,i=(v>>1)*W+(u>>1);
          c=(u&1)?finish_pixel(px[i],u,v):(shown[i>>1]>>(16*(i&1)))&65535u;
        }
        c=fullscreen_overlay(c,rows,col,y);
#elif ILI_FULLSCREEN
        const unsigned u=2*ILI_VIEW_X+(2*col+1)/5, i=(v>>1)*W+(u>>1);
        c=(u&1) ? finish_pixel(px[i],u,v) : (shown[i>>1] >> (16*(i&1))) & 65535u;
        c=fullscreen_overlay(c,rows,col,y);
#else
        if (y>=80 && y<200) {
          const unsigned u=(col*4+2)/5, i=(v>>1)*W+(u>>1);
          c=(u&1) ? finish_pixel(px[i],u,v) : (shown[i>>1] >> (16*(i&1))) & 65535u;
        } else if (y>=40 && y<80) {
          unsigned u=col*2/5, v=(y-40)*2/5;
          if ((rows[v][u>>5] >> (31-(u&31))) & 1) c=((words & 255)<<8)|(words>>8);
        } else if (y>=12 && y<28 && col>=32 && col<288) {
          if ((monitor_columns[(col-32)/2] >> ((y-12)/2)) & 1) c=65535;
        }
#endif
        bytes[2*k]=c>>8;
        bytes[2*k+1]=c;
      }
      send(bytes,64);
      demo_poll();
    }
  }
  idle();
  if (phase) ++tft_shown;
#endif
}
#endif
#endif

void tft_start(void) {
  REG(0x80C) = 2u << 4; REG(0x808) = 2u << 4;           // GPIO14 HSPI clock, GPIO13 HSPI MOSI
  REG(0x810) = 3u << 4;                                 // GPIO15 as a plain pin: CS, low all the time
  REG(PIN_MUX(TFT_DC)) = PIN_FN(TFT_DC) << 4;
#if TFT_RST >= 0
  REG(PIN_MUX(TFT_RST)) = PIN_FN(TFT_RST) << 4;
#endif
  static const uint32_t pins[] = {13u, 14u, 15u, TFT_DC, TFT_RST};
  for (uint32_t i = 0; i < sizeof pins / 4u; ++i) {
    const uint32_t p = pins[i];
    if (p > 15u) continue;                              // no RST
    REG(0x328 + 4u * p) &= 0xFu << 7;                   // push-pull
    REG(0x310) = 1u << p;                               // drive it
  }
  pin(15, 0); pin(TFT_DC, 1);
  REG(0x800) &= ~(1u << 9);
  SPI_CTRL = 0; SPI_CTRL1 = 0; SPI_CTRL2 = 0; SPI_PIN = 0;   // most significant bit first, clock low when idle: mode 0
  SPI_CLOCK = (TFT_SPI_DIV - 1u) << 12 | TFT_SPI_DIV / 2u;
  SPI_USER = 1u << 27; SPI_USER1 = 0; SPI_USER2 = 0;    // MOSI only
#if TFT_RST >= 0
  pin(TFT_RST, 1); sleep_ms(5); pin(TFT_RST, 0); sleep_ms(20); pin(TFT_RST, 1); sleep_ms(150);
#endif
  command(0x01, 0, 0); sleep_ms(150);                   // reset
  command(0x11, 0, 0); sleep_ms(TFT == TFT_ST7735 ? 255u : 120u);   // awake
#if TFT == TFT_ILI9341
  static const uint8_t power1[] = {0x23}, power2[] = {0x10}, vcom1[] = {0x3E, 0x28}, vcom2[] = {0x86}, frame[] = {0x00, 0x18}, scan[] = {0x08, 0x82, 0x27};
  command(0xC0, power1, 1); command(0xC1, power2, 1); command(0xC5, vcom1, 2); command(0xC7, vcom2, 1);
  command(0xB1, frame, 2);                              // 79 pictures a second
  command(0xB6, scan, 3);
#else
  static const uint8_t frame[] = {0x01, 0x2C, 0x2D};
  command(0xB1, frame, 3);
#endif
  static const uint8_t bits16[] = {TFT == TFT_ST7735 ? 0x05 : 0x55}, mad[] = {(uint8_t)(TFT_MADCTL ^ (TFT_FLIP ? 0xC0u : 0u) ^ (TFT_RGB ? 0x08u : 0u))};
  command(0x3A, bits16, 1);                             // 16 bits a dot
  command(0x36, mad, 1);
  command(TFT_INVERT ? 0x21 : 0x20, 0, 0);
  command(0x13, 0, 0);
  tft_set_look(tft_look);
#if TLFS_FIELD_RENDERER
#else
#if ILI_STAGE
  full_color=2; // black margins on first clear
#endif
#endif
  begin(0); while (sending) tft_poll();                 // all dark
  command(0x29, 0, 0); sleep_ms(20);                    // on
}

#if MOVIE_COPY
// ---- Before the show: what the player is loading -------------------------------------------------
// Sent right away, in small windows, with nothing but the stack: the picture buffers are somebody else's now.
static void loading_row(uint32_t y, const uint8_t columns[128], uint32_t rgb565) {      // 8 rows of dots, one byte a column
  window(X0, Y0 + y * TFT_SCALE, 128u * TFT_SCALE, 8u * TFT_SCALE);
  for (uint32_t j = 0; j < 8u * TFT_SCALE; ++j) for (uint32_t x = 0; x < 128u * TFT_SCALE; x += 32u) {
    uint8_t pixels[64];
    for (uint32_t i = 0; i < 32u; ++i) {
      const uint32_t c = columns[(x + i) / TFT_SCALE] >> (j / TFT_SCALE) & 1u ? rgb565 : 0u;
      pixels[2u * i] = (uint8_t)(c >> 8); pixels[2u * i + 1u] = (uint8_t)c;
    }
    send(pixels, sizeof pixels);
  }
  idle();
}
void tft_loading(const char *title, const char *name, uint32_t part) {
  static const char *shown_title;
  if (title != shown_title) {                             // everything black, also around the 128 x 64
    window(0, 0, TFT_W, TFT_H);
    const uint8_t black[64] = {0};
    for (uint32_t i = 0; i < TFT_W * TFT_H * 2u; i += 64u) send(black, 64);
    idle(); shown_title = title;
  }
  if (!title) { begin(0); while (sending) tft_poll(); return; }
  uint8_t columns[128];
  loading_columns(columns, title, 0); loading_row(LOADING_TITLE_Y, columns, 0xFEA0u);    // the yellow of the words in the show
  for (uint32_t x = 0; x < 128u; ++x) columns[x] = loading_bar(x, part);
  loading_row(LOADING_BAR_Y, columns, 0xFD20u);
  loading_columns(columns, name, 1); loading_row(LOADING_NAME_Y, columns, 0xBDF7u);
}
#endif
