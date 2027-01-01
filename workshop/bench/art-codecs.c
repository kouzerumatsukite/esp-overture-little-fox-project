// Which way of storing pictures can an ESP8266 draw from fastest? One program for each CODEC, built and run by art-codecs.py.
// Each draws the same pictures straight, mirrored, upside down, smaller, bigger, and turned, twice: first with nothing at hand, then once more, like
// the next frame of a show. For the emulator only: the image has made-up contents around it.
#include "board.h"
#define SPARE __attribute__((section(".spare")))
#define HOT __attribute__((noinline))
#define DATA 0x80000u                                      // the pictures: in the part that the CPU can look at
#define FAR_DATA 0x180000u                                 // the same again, where it cannot
#define ROOM 6144u                                         // words: the 24 KB that the player can lend
static uint32_t room[ROOM] SPARE, ready[256] SPARE, out[512];
static inline const uint32_t *mapped(uint32_t word) { return (const uint32_t *)flash_window(DATA) + word; }
typedef struct { uint32_t w, h, table, data, wide, bytes; } Pic;   // table, data: words from DATA; wide: of a row of tiles
static Pic pic;
#define RAW 0
#define FAR 1
#define TILE8 2
#define TILE4 3
#define RUNS 4
#define LZ256 5
#define LZ1024 6
#define LZ4096 7
#define BLOCK16 8                                          // LZ as well, but a piece is a square of the picture
#define BLOCK32 9
#define BLOCKS (CODEC >= BLOCK16)
#define LZ (CODEC >= LZ256)

#if CODEC == FAR || LZ
#if CODEC == FAR
#define PIECE 128u
#else
#define PIECE (CODEC == LZ256 || CODEC == BLOCK16 ? 256u : CODEC == LZ1024 || CODEC == BLOCK32 ? 1024u : 4096u)
#endif
#define LINE (PIECE / 4u + 1u)
#define SLOTS (CODEC == FAR ? 128u : PIECE == 256u ? 64u : PIECE == 1024u ? 16u : 4u)   // powers of two, in the same 24 KB
static uint32_t unpacks;
#if LZ
static uint32_t in[(PIECE + 64u) / 4u], dots[PIECE / 4u];
// The block format of LZ4: a token, literals, where to copy from. Byte by byte, both sides in ordinary memory
static HOT void unpack(const uint8_t *s, const uint8_t *end, uint8_t *d) {
  for (;;) {
    const uint32_t token = *s++; uint32_t n = token >> 4, b;
    if (n == 15) do { b = *s++; n += b; } while (b == 255);
    while (n--) *d++ = *s++;
    if (s >= end) return;
    const uint8_t *from = d - (s[0] | (uint32_t)s[1] << 8); s += 2;
    n = token & 15; if (n == 15) do { b = *s++; n += b; } while (b == 255);
    n += 4; while (n--) *d++ = *from++;
  }
}
#endif
static HOT void fetch(uint32_t *l, uint32_t piece) {
  ++unpacks;
#if CODEC == FAR
  uint32_t got[PIECE / 4u]; flash_read(FAR_DATA + pic.data * 4u + piece * PIECE, got, PIECE);
  const uint32_t *from = got;
#else
  const uint32_t where = mapped(pic.table)[piece], n = where >> 20, at = (where & 0xFFFFFu) * 4u;   // its length, and its first word
  flash_read(FAR_DATA + pic.data * 4u + at, in, (n + 3u) & ~3u);
  const uint32_t *from = dots;
  if (n >= PIECE) from = in; else unpack((const uint8_t *)in, (const uint8_t *)in + n, (uint8_t *)dots);
#endif
  for (uint32_t i = 0; i < PIECE / 4u; ++i) ((volatile uint32_t *)l)[1u + i] = from[i];
  l[0] = piece + 1u;
}
typedef struct { uint32_t piece; const uint32_t *l; uint32_t word, four; } At;
#define START {UINT32_MAX, 0, UINT32_MAX, 0}
#if BLOCKS
#define B (CODEC == BLOCK16 ? 4u : 5u)
static uint32_t turn;
// Any block may lie in any slot, and the oldest one goes: no direction through the picture is worse than another
static HOT const uint32_t *block(uint32_t piece) {
  for (uint32_t i = 0; i < SLOTS; ++i) if (room[i * LINE] == piece + 1u) return room + i * LINE + 1u;
  uint32_t *const l = room + turn * LINE; turn = (turn + 1u) & (SLOTS - 1u); fetch(l, piece); return l + 1u;
}
static inline uint32_t dot(At *a, uint32_t x, uint32_t y) {
  const uint32_t piece = (y >> B) * pic.wide + (x >> B), i = ((y & ((1u << B) - 1u)) << B) + (x & ((1u << B) - 1u));
  if (piece != a->piece) { a->piece = piece; a->l = block(piece); a->word = UINT32_MAX; }
  if (i >> 2 != a->word) { a->word = i >> 2; a->four = a->l[i >> 2]; }
  return a->four >> (i & 3u) * 8u & 255u;
}
#else
static inline uint32_t dot(At *a, uint32_t x, uint32_t y) {
  const uint32_t i = y * pic.w + x, word = i >> 2;
  if (word != a->word) {
    const uint32_t piece = i / PIECE; a->word = word;
    if (piece != a->piece) { uint32_t *const l = room + (piece & (SLOTS - 1u)) * LINE; if (l[0] != piece + 1u) fetch(l, piece); a->piece = piece; a->l = l + 1; }
    a->four = a->l[word & (PIECE / 4u - 1u)];
  }
  return a->four >> (i & 3u) * 8u & 255u;
}
#endif
static void forget(void) { for (uint32_t i = 0; i < SLOTS; ++i) room[i * LINE] = 0; unpacks = 0; }

#elif CODEC == RUNS
// Each row for itself: 0..127 = so many + 1 different dots follow, 128..255 = one dot, so many - 126 times. A row is unpacked as a whole
static uint32_t unpacks, slots, line;
static HOT void fetch(uint32_t *l, uint32_t y) {
  ++unpacks; const uint32_t from = mapped(pic.table)[y]; const uint32_t *s = mapped(pic.data) + (from >> 2);
  uint32_t i = from & 3u, four = *s++ >> i * 8u, now = 0, k = 0, n; volatile uint32_t *to = l + 1;
#define NEXT() ({ const uint32_t c_ = four & 255u; if (++i == 4u) { i = 0; four = *s++; } else four >>= 8; c_; })
#define PUT(c) do { now |= (c) << k * 8u; if (++k == 4u) { *to++ = now; now = k = 0; } } while (0)
  for (uint32_t left = pic.w; left;) {
    const uint32_t c = NEXT();
    if (c < 128u) { n = c + 1u; left -= n; while (n--) { const uint32_t v = NEXT(); PUT(v); } }
    else { const uint32_t v = NEXT(); n = c - 126u; left -= n; while (n--) PUT(v); }
  }
  if (k) *to = now;
  l[0] = y + 1u;
}
typedef struct { uint32_t y; const uint32_t *l; uint32_t word, four; } At;
#define START {UINT32_MAX, 0, UINT32_MAX, 0}
static inline uint32_t dot(At *a, uint32_t x, uint32_t y) {
  if (y != a->y) { uint32_t s = y; while (s >= slots) s -= slots; uint32_t *const l = room + s * line; if (l[0] != y + 1u) fetch(l, y); a->y = y; a->l = l + 1; a->word = UINT32_MAX; }
  if (x >> 2 != a->word) { a->word = x >> 2; a->four = a->l[x >> 2]; }
  return a->four >> (x & 3u) * 8u & 255u;
}
static void forget(void) { line = (pic.w + 3u) / 4u + 1u; slots = ROOM / line; for (uint32_t i = 0; i < slots; ++i) room[i * line] = 0; unpacks = 0; }

#elif CODEC == TILE8 || CODEC == TILE4
// Every tile has its own few colors. A word tells how many bits a dot has (the upper four), and where its colors and dots are, or its only color
static uint32_t unpacks;
#define S (CODEC == TILE8 ? 3u : 2u)
typedef struct { uint32_t tile, kind, pal, a, b; const uint32_t *d; } At;
#define START {UINT32_MAX, 0, 0, 0, 0, 0}
static inline uint32_t dot(At *a, uint32_t x, uint32_t y) {
  const uint32_t tile = (y >> S) * pic.wide + (x >> S);
  if (tile != a->tile) {
    const uint32_t t = mapped(pic.table)[tile]; a->tile = tile; a->kind = t >> 28; a->b = UINT32_MAX;
    if (!a->kind) a->pal = t & 255u; else { a->d = mapped(pic.data) + (t & 0xFFFFFFFu); if (a->kind < 8u) a->pal = *a->d; }
  }
  const uint32_t i = ((y & ((1u << S) - 1u)) << S) + (x & ((1u << S) - 1u));
#define WORD(n) ({ const uint32_t n_ = (n); if (n_ != a->b) { a->b = n_; a->a = a->d[n_]; } a->a; })
  switch (a->kind) {
    case 0: return a->pal;
#if CODEC == TILE4
    case 1: return (a->pal >> (16u + i) & 1u ? a->pal >> 8 : a->pal) & 255u;   // two colors and 16 bits are one word
    case 2: return a->pal >> (WORD(1) >> i * 2u & 3u) * 8u & 255u;
#else
    case 1: return a->pal >> (WORD(1u + (i >> 5)) >> (i & 31u) & 1u) * 8u & 255u;
    case 2: return a->pal >> (WORD(1u + (i >> 4)) >> (i & 15u) * 2u & 3u) * 8u & 255u;
    case 4: { const uint32_t c = WORD(4u + (i >> 3)) >> (i & 7u) * 4u & 15u; return a->d[c >> 2] >> (c & 3u) * 8u & 255u; }
#endif
    default: return WORD(i >> 2) >> (i & 3u) * 8u & 255u;
  }
}
static void forget(void) {}

#else
static uint32_t unpacks;
typedef struct { uint32_t word, four; } At;
#define START {UINT32_MAX, 0}
static inline uint32_t dot(At *a, uint32_t x, uint32_t y) {
  const uint32_t i = y * pic.w + x; if (i >> 2 != a->word) { a->word = i >> 2; a->four = mapped(pic.data)[i >> 2]; }
  return a->four >> (i & 3u) * 8u & 255u;
}
static void forget(void) {}
#endif

// The loop of the player, one look for a dot. Gives how many dots it looked at; sum: of what it saw, the same for every codec
static uint32_t sum;
static HOT uint32_t draw(int32_t du, int32_t dv, int32_t wide, int32_t high) {
  const int32_t eu = -dv, ev = du; uint32_t seen = 0, s = 0; const int32_t flip = ev;
  for (int32_t y = 0; y < high; ++y) {
    int32_t u = (int32_t)(pic.w << 15) + (1 - wide) * (du / 2) + (2 * y + 1 - high) * (eu / 2), v = (int32_t)(pic.h << 15) + (1 - wide) * (dv / 2) + (2 * y + 1 - high) * (flip / 2);
    At a = START; uint32_t *to = out;
    for (int32_t n = wide; n; --n, u += du, v += dv, ++to) {
      if ((uint32_t)u >= pic.w << 16 || (uint32_t)v >= pic.h << 16) continue;
      const uint32_t c = dot(&a, (uint32_t)u >> 16, (uint32_t)v >> 16); ++seen; s = s * 31u + c; if (c) *to = ready[c];
    }
  }
  sum += s; return seen;
}
static HOT uint32_t mirror(void) {                         // only the rows: a flipped background
  uint32_t seen = 0, s = 0;
  for (uint32_t y = 0; y < pic.h; ++y) { At a = START; uint32_t *to = out; for (uint32_t x = pic.w; x--; ++to) { const uint32_t c = dot(&a, x, y); ++seen; s = s * 31u + c; if (c) *to = ready[c]; } }
  sum += s; return seen;
}
static void wait(void) { while (uart_waiting()) uart_pump(); }
void main_loop(void) {
  // how it is moved: steps in the picture for a dot to the right, 65536 = one
  static const int32_t ways[][2] = {{65536, 0}, {0, 0}, {-65536, 0}, {87381, 0}, {43691, 0}, {64540, 11380}, {46341, 46341}, {0, 65536}};
  for (uint32_t i = 0; i < 256; ++i) ((volatile uint32_t *)ready)[i] = i * 0x10203u;
  const uint32_t many = *mapped(0);
  for (uint32_t p = 0; p < many; ++p) {
    const uint32_t *q = mapped(1u + p * 6u); pic = (Pic){q[0], q[1], q[2], q[3], q[4], q[5]};
    for (uint32_t k = 0; k < sizeof ways / sizeof *ways; ++k) {
      const int32_t du = ways[k][0], dv = ways[k][1]; int32_t wide = (int32_t)pic.w, high = (int32_t)pic.h;
      if (k == 4) { wide = wide * 3 / 2; high = high * 3 / 2; }
      if (k == 3) { wide = wide * 3 / 4; high = high * 3 / 4; }
      if (k >= 5) wide = high = (wide > high ? wide : high) * 5 / 4;
      uint32_t t[2], n = 0, u[2]; sum = 0; forget();
      uint32_t nothing[8]; flash_read(0, nothing, 32);     // the cache of the chip forgets, too
      for (uint32_t twice = 0; twice < 2; ++twice) { const uint32_t was = unpacks, from = cycles(); n = k == 1 ? mirror() : draw(du, dv, wide, high); t[twice] = cycles() - from; u[twice] = unpacks - was; }
      print("R "); print_number(CODEC, 1); print(" "); print_number(p, 1); print(" "); print_number(k, 1); print(" "); print_number(n, 1);
      for (uint32_t i = 0; i < 2; ++i) { print(" "); print_number(t[i], 1); print(" "); print_number(u[i], 1); }
      print(" "); print_number(sum, 1); print("\r\n"); wait();
    }
  }
  print("DONE\r\n"); for (;;) uart_pump();
}
