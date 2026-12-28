// Checks engine/tft.c on the PC, without the chip: plays the panel's part, rebuilds the picture it would show and compares it.
//   gcc -O2 -DTFT=1 -Iengine -Iplayer workshop/test/tft-check.c engine/tft.c -o out/tft && out/tft out/tft.ppm
// With -DTFT=2 for an ST7735. It draws a picture of every shade and a pattern of words, sends it twice in every look and checks
// every dot of the panel: the border, the words, and that the 2 x 2 pattern of each shade averages to the shade.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "tft.h"
volatile uint32_t test_registers[0x1000 / 4];
uint32_t cycles(void) { static uint32_t c; return c += 997u; }
void demo_poll(void) { tft_poll(); }

#if TFT == TFT_ST7735
enum { PW = 160, PH = 128, S = 1 };
#else
enum { PW = 320, PH = 240, S = 2 };
#endif
static uint16_t panel[PH][PW];
static uint32_t command, got, param[4], xs, xe, ys, ye, x, y, writing, commands, dots, outside;
void tft_wire(const uint8_t *b, uint32_t count, uint32_t data) {
  if (!data) { command = b[0]; got = 0; writing = command == 0x2C; ++commands; if (writing) { x = xs; y = ys; } return; }
  for (uint32_t i = 0; i < count; ++i) {
    if (command == 0x2A || command == 0x2B) {
      if (got < 4) param[got++] = b[i];
      if (got == 4) { if (command == 0x2A) { xs = param[0] << 8 | param[1]; xe = param[2] << 8 | param[3]; } else { ys = param[0] << 8 | param[1]; ye = param[2] << 8 | param[3]; } }
    } else if (writing) {
      static uint32_t high, half;
      if (!half) { high = b[i]; half = 1; continue; }
      half = 0;
      if (x < PW && y < PH) panel[y][x] = (uint16_t)(high << 8 | b[i]); else ++outside;
      ++dots;
      if (++x > xe) { x = xs; if (++y > ye) y = ys; }
    }
  }
}
__attribute__((unused)) static double light(uint16_t p, int c) { return c == 0 ? (p >> 11) / 31.0 : c == 1 ? (p >> 5 & 63) / 63.0 : (p & 31) / 31.0; }
static const uint32_t ends[3][2] = {{0x0A0314u, 0xFFF0DAu}, {0x000000u, 0x85D9FFu}, {0x000000u, 0xFFFFFFu}};

int main(int argc, char **argv) {
  static uint8_t px[W * H] __attribute__((aligned(4)));
  static uint32_t rows[16][4];
  for (int i = 0; i < W * H; ++i) px[i] = (uint8_t)((i % W) / 2 * 4 + (i / W) / 12);   // 0 to 255 across, the same in twos, a little more further down
  for (int r = 0; r < 16; ++r) for (int k = 0; k < 4; ++k) rows[r][k] = r & 1 ? 0xF0F0F0F0u : 0x0F0F0F0Fu;
  int bad = 0;
  tft_start();
  if (dots != PW * PH) { printf("the start fills %u dots, not %d\n", dots, PW * PH); bad = 1; }
  const int x0 = (PW - 128 * S) / 2, y0 = (PH - 64 * S) / 2;
#if TFT_FILTER && TFT == TFT_ILI9341
  // More contrast makes it impossible for nearest-neighbor to accidentally pass.
  for (int i=0;i<W*H;++i) px[i]=(uint8_t)((i%W)*37+(i/W)*53);
#endif
  for (uint32_t look = 0; look < TFT_LOOKS; ++look) {
    tft_set_look(look);
    dots = 0;
    for (int twice = 0; twice < 2; ++twice) { tft_show(px, rows); while (tft_busy()) tft_poll(); }
    if (dots != PW * PH + 2 * 128 * S * 64 * S || outside) { printf("look %u: %u dots, %u outside\n", look, dots, outside); bad = 1; }
    if (tft_shown != (look + 1) * 2) { printf("look %u: %u pictures shown\n", look, tft_shown); bad = 1; }
    double worst = 0;
#if TFT_FILTER && TFT == TFT_ILI9341
    static const uint32_t rank[4]={1,5,7,3};
    for (int y=0;y<48*S;++y) for (int x=0;x<128*S;++x) {
      double u=(x+.5)/S-.5,v=(y+.5)/S-.5;
      if (u<0) u=0;
      if (v<0) v=0;
      if (u>127) u=127;
      if (v>47) v=47;
      const int x1=(int)u,y1=(int)v,x2=x1<127?x1+1:x1,y2=y1<47?y1+1:y1;
      const double f=u-x1,g=v-y1,a=px[y1*W+x1]*(1-f)+px[y1*W+x2]*f,b=px[y2*W+x1]*(1-f)+px[y2*W+x2]*f;
      const int sample=(int)(a*(1-g)+b*g+.5),e=(int)rank[(x&1)|((y&1)<<1)];
      uint16_t want=0;
      for (int c=0;c<3;++c) {
        const int sh=16-8*c,levels=c==1?63:31,from=(ends[look][0]>>sh)&255,to=(ends[look][1]>>sh)&255;
        const int q=(8*(from*255+(to-from)*sample)*levels+e*65025)/(8*65025);
        want|=(uint16_t)((q>levels?levels:q)<<(c==0?11:c==1?5:0));
      }
      if (panel[y0+16*S+y][x0+x]!=want) ++bad;
    }
    if (bad) printf("Filtered pixel mismatch: %d\n",bad);
#else
    for (int sy = 0; sy < 48; ++sy) for (int sx = 0; sx < 128; sx += S == 1 ? 2 : 1) {   // one dot of the demo: its 2 x 2 dots on the panel
      const uint32_t v = px[sy * W + sx];
      for (int c = 0; c < 3; ++c) {
        const int sh = 16 - 8 * c; const double from = (ends[look][0] >> sh & 255) / 255.0, to = (ends[look][1] >> sh & 255) / 255.0;
        const double want = from + (to - from) * v / 255.0;
        double sum = 0;
        if (S == 1) {                                 // two dots of the same shade only in pairs across; take rows in pairs too
          if (sy & 1 || px[sy * W + sx + 1] != v || px[(sy + 1) * W + sx] != v) continue;
          for (int j = 0; j < 4; ++j) sum += light(panel[y0 + 16 + sy + j / 2][x0 + sx + j % 2], c);
        } else for (int j = 0; j < 4; ++j) sum += light(panel[y0 + (16 + sy) * 2 + j / 2][x0 + sx * 2 + j % 2], c);
        const double off = sum / 4 - want, steps = c == 1 ? 63 : 31;
        if (off * steps > worst) worst = off * steps;
        if (-off * steps > worst) worst = -off * steps;
      }
    }
#endif
    // words: on for x of 4 to 7 of every 8 in even rows, 0 to 3 in odd ones
    uint32_t wrong = 0;
    for (int r = 0; r < 16; ++r) for (int k = 0; k < 128; ++k) {
      const int on = (r & 1) ? (k & 4) == 0 : (k & 4) != 0;
      const uint16_t p = panel[y0 + r * S][x0 + k * S];
      if (on != (p != panel[0][0])) ++wrong;
    }
    printf("look %u (%s): worst shade %.3f of a step of RGB565, %u wrong dots of words, border 0x%04x\n", look, tft_look_names[look], worst, wrong, panel[0][0]);
    if (worst > 0.51 || wrong) bad = 1;
    if (look == 0 && argc > 1) {
      FILE *f = fopen(argv[1], "wb"); fprintf(f, "P6 %d %d 255\n", PW, PH);
      for (int j = 0; j < PH; ++j) for (int i = 0; i < PW; ++i) { const uint16_t p = panel[j][i]; fputc((p >> 11) * 255 / 31, f); fputc((p >> 5 & 63) * 255 / 63, f); fputc((p & 31) * 255 / 31, f); }
      fclose(f);
    }
  }
  printf("%u commands, %s\n", commands, bad ? "FAILED" : "all right");
  return bad;
}
