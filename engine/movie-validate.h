// The movie checker: every rule that a .tlfsmovie must pass before the player may point at it. Shared by the two ways of
// reading a movie: words that lie in memory or mapped flash (movie_open()), and a bounded reader of up to 256 bytes at a time
// (movie_check_source(), for a file on LittleFS before anything is copied). Both run the same code below, through rd(): an
// offset in the file, never a pointer that came from the package. A read outside the file or a failed read is sticky and
// refuses the movie (MOVIE_BAD_READ); it never counts as a zero. No allocation; the only scratch is the caller's 256 bytes.
typedef struct { uint32_t start, end, count, stride, table, payload; } Sec;   // byte offsets in the file
typedef struct {
  const uint32_t *w;                 // the words, when they lie in memory; else 0 and src reads them
  const TlfsSource *src; uint8_t *cache; uint32_t cache_at;   // a bounded reader and one 256-byte window of it
  uint32_t bytes, sections, failed, reads, line;              // reads: calls of src; line: where it was refused
  uint32_t near, solid;                                       // near: how far w reaches, behind it far_at() reads. solid: where the section DOTS begins
} In;
typedef struct { Sec meta, arts, part, role, wrld, time, stry, scen, play, song, cues, dots; uint32_t songs_many; } Layout;

static uint32_t rd(In *m, uint32_t off) {
  if ((off & 3u) || off >= m->bytes) { m->failed = 1; return 0; }
  if (m->w) return off < m->near ? m->w[off >> 2] : far_at(off);
  const uint32_t base = off & ~(TLFS_READ_CHUNK - 1u);
  if (base != m->cache_at) {
    const uint32_t n = m->bytes - base < TLFS_READ_CHUNK ? m->bytes - base : TLFS_READ_CHUNK;
    ++m->reads;
    if (m->failed || m->src->read_at(m->src->ctx, base, m->cache, n) != 1) { m->failed = 1; m->cache_at = MOVIE_NONE; return 0; }
    m->cache_at = base;
  }
  const uint8_t *p = m->cache + (off - base);
  return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
}
#define F(o, i) rd(m, (o) + 4u * (uint32_t)(i))                  // word i of the record or array at offset o
static uint32_t pbyte(In *m, uint32_t o, uint32_t i) { const uint32_t a = o + i; return a < o ? (m->failed = 1, 0u) : rd(m, a & ~3u) >> ((a & 3u) * 8u) & 255u; }
static uint32_t phalf(In *m, uint32_t o, uint32_t i) { const uint32_t a = o + 2u * i; return a < o ? (m->failed = 1, 0u) : rd(m, a & ~3u) >> ((a & 2u) * 8u) & 65535u; }
static int signed_range(uint32_t v, int32_t lo, int32_t hi) { return (int32_t)v >= lo && (int32_t)v <= hi; }
static int optional_index(uint32_t v, uint32_t count) { return v == MOVIE_NONE || v < count; }
static int span_ok(uint32_t start, uint32_t count, uint32_t size) { return start <= size && count <= size - start; }
#define BAD(code) (m->line = __LINE__, (uint32_t)(code))         // refuse, and remember which rule did it
#define NO (m->line = __LINE__, 0)

// CRC-32/ISO-HDLC, a word at a time: flash on the ESP8266 only gives whole words. skip: the byte offset of a word that counts as zero.
static uint32_t crc32_in(In *m, uint32_t from, uint32_t to, uint32_t skip) {
  uint32_t c = 0xFFFFFFFFu;
  for (uint32_t at = from; at < to && !m->failed; at += 4u) {
    const uint32_t v = at == skip ? 0u : rd(m, at);
    for (uint32_t k = 0; k < 4u; ++k) { c ^= v >> (k * 8u) & 255u; for (uint32_t b = 0; b < 8u; ++b) c = c & 1u ? 0xEDB88320u ^ (c >> 1) : c >> 1; }
  }
  return ~c;
}
// A section by its tag, with its prefix checked: one schema, the stride the player knows, a table inside the section.
static uint32_t find(In *m, uint32_t tag, uint32_t stride, Sec *s) {
  for (uint32_t i = 0; i < m->sections; ++i) {
    const uint32_t e = MOVIE_HEADER_BYTES + i * MOVIE_DIR_STRIDE;
    if (rd(m, e) != tag) continue;
    if (rd(m, e + 4u) != (tag != MOVIE_TAG('C','U','E','S'))) return BAD(MOVIE_BAD_DIRECTORY);
    s->start = rd(m, e + 8u); s->end = s->start + rd(m, e + 12u);
    if (rd(m, s->start) != 1u || rd(m, s->start + 4u) != stride) return BAD(MOVIE_BAD_SECTION);
    s->count = rd(m, s->start + 8u); s->stride = stride; s->table = rd(m, s->start + 12u);
    if (s->count != rd(m, e + 16u)) return BAD(MOVIE_BAD_SECTION);
    if (!s->count) { s->table = s->payload = s->start + MOVIE_PREFIX_BYTES; return MOVIE_OK; }
    if (s->table != s->start + MOVIE_PREFIX_BYTES || s->count > (s->end - s->table) / stride) return BAD(MOVIE_BAD_SECTION);
    s->payload = s->table + s->count * stride;
    return MOVIE_OK;
  }
  return MOVIE_MISSING_SECTION;
}
// An array inside the words of a section: `many` items of `stride` bytes at `at`. 0 items may be anywhere, or 0.
static int inside(const Sec *s, uint32_t at, uint32_t many, uint32_t stride) {
  if (!many) return 1;
  if (at & 3u || at < s->payload || at >= s->end || many > (s->end - at) / stride) return 0;
  return 1;
}
static uint32_t rec(const Sec *s, uint32_t i) { return s->table + i * s->stride; }   // offset of record i

static int valid_art(In *m, uint32_t a) {                // a: offset of an Art record {data, bytes, boxes, w, h, frames}
  const uint32_t data = F(a, 0), bytes = F(a, 1), aw = F(a, 3), ah = F(a, 4), frames = F(a, 5);
  for (uint32_t i = 0, box = F(a, 2); i < frames; ++i, box += 12u) {
    const uint32_t b0 = F(box, 0), b1 = F(box, 1), b2 = F(box, 2);
    const uint32_t x = b1 & 65535u, y = b2 & 65535u, w = b1 >> 16, h = b2 >> 16;
    if (!span_ok(x, w, aw) || !span_ok(y, h, ah)) return NO;
    if (!w || !h) { if (w || h) return NO; continue; }
    if (b0 & 0x80000000u) {
      const uint32_t start = b0 & 0x7fffffffu;
      if (!span_ok(start, h, bytes / 4u)) return NO;
      for (uint32_t j = 0; j < h; ++j) {
        const uint32_t row = F(data, start + j), len = row >> 24;
        if (!span_ok(row >> 16 & 255u, len, w) || !span_ok(row & 65535u, len, bytes)) return NO;
      }
    } else if (!span_ok(b0, w * h, bytes)) return NO;
  }
  return 1;
}

// Schema 1's fixed-point renderer has a bounded coordinate/scale/time domain.
// These are format/renderer limits, not the dimensions or duration of Overture.
#define MOVIE_COORD (4096 * 256)
#define MOVIE_MS_MAX 3600000u
static int coordinate(uint32_t v) { return signed_range(v, -MOVIE_COORD, MOVIE_COORD); }
static int valid_keys(In *m, const Sec *s, uint32_t off, uint32_t count, uint32_t rigs, int is_rig) {
  if (!count || count > 65535u || !inside(s, off, count, 52u)) return NO;
  uint32_t last = 0;
  for (uint32_t i = 0, k = off; i < count; ++i, k += 52u) {
    const uint32_t k0 = F(k, 0), k5 = F(k, 5);
    if (k0 < last || k0 > MOVIE_MS_MAX || !coordinate(F(k, 1)) || !coordinate(F(k, 2)) ||
        !F(k, 3) || F(k, 3) > 4096u || !signed_range(F(k, 4), -32768, 32767) || !signed_range(k5, -32768, 32767) ||
        F(k, 6) > 255u || F(k, 7) > 5u || F(k, 8) > 5u || F(k, 9) > 1u || !signed_range(F(k, 10), -4096, 4096) ||
        F(k, 11) > 255u || F(k, 12) > 255u || (is_rig && k5 >= rigs)) return NO;
    last = k0;
  }
  return 1;
}
static int valid_args(In *m, uint32_t a) {               // 13 words
  if (F(a, 0) > 4095u) return NO;
  for (uint32_t i = 1; i < 13; ++i) if (!signed_range(F(a, i), -32768, 32767)) return NO;
  // The procedural layers treat their frame parameter as a nonnegative count.
  if (!(signed_range(F(a, 3), 0, 1024) && signed_range(F(a, 4), 0, 1000) &&
        signed_range(F(a, 5), 0, 400) && signed_range(F(a, 7), 0, 100) && F(a, 8) <= 1u)) return NO;
  return 1;
}
static int valid_fires(In *m, const Sec *s, uint32_t off, uint32_t count, uint32_t triggers) {
  if (count > 65535u || !inside(s, off, count, 60u)) return NO;
  uint32_t last = 0;
  for (uint32_t i = 0, r = off; i < count; ++i, r += 60u) {
    const uint32_t r0 = F(r, 0);
    if (r0 < last || r0 > MOVIE_MS_MAX || F(r, 1) >= triggers || !valid_args(m, r + 8u)) return NO;
    last = r0;
  }
  return 1;
}
static int valid_scene(In *m, const Sec *s, uint32_t r, uint32_t arts, uint32_t dots, uint32_t squares) {   // dots: words of far pictures; r: offset of a scene record (24 words)
  if (F(r, 0) != W || F(r, 1) != H || !F(r, 2) || F(r, 2) > 4096u || !F(r, 3) || F(r, 3) > MOVIE_MS_MAX ||
      F(r, 4) > 1u || F(r, 5) > 1u || !optional_index(F(r, 6), F(r, 8)) || F(r, 16) > 255u ||
      !valid_keys(m, s, F(r, 15), F(r, 16), 0, 0) || !valid_fires(m, s, F(r, 17), F(r, 18), F(r, 10)) ||
      (F(r, 21) && !inside(s, F(r, 21), F(r, 10), 4u))) return NO;
  const uint32_t a = F(r, 22);
  uint32_t A[23];
  for (uint32_t i = 0; i < 23u; ++i) A[i] = F(a, i);
  // Every variable-length child array of FoxArt. Palette rendering writes
  // uint16_t; Overture's logical canvas is uint8_t even on the TFT targets.
  static const uint8_t strides[] = {4, 20, 4, 4, 4, 44, 8, 20, 4};
  for (uint32_t i = 0; i < 9; ++i) if (!inside(s, A[2*i], A[2*i+1], strides[i])) return NO;
#if COLOR_ART
  if (A[18] ? !A[19] || A[19] > 256u || !inside(s, A[18], A[19], 4u) || m->solid - A[18] < 1024u : A[19]) return NO;   // RGB565, a word each
#else
  if (A[18] || A[19]) return NO;
#endif
  if (A[20] > 255u || !A[21] || A[21] > 16u || A[22] > 1u ||
      A[5] % 4u || A[9] < F(r, 12)) return NO;
  for (uint32_t i = 0, p = A[2]; i < A[3]; ++i, p += 20u) {
    const uint32_t p0 = F(p, 0), p1 = F(p, 1), p2 = F(p, 2), here = p0 & FOX_FAR_AT ? dots : A[1];   // in the scene, or far away
    if (p0 & FOX_SQUARE_AT) {                              // or in squares: each of them must lie in DOTS
      const uint32_t at = p0 & ~FOX_SQUARE_AT, many = ((p1 + 31u) >> 5) * ((p2 + 31u) >> 5);
      if (p0 & FOX_FAR_AT || A[22] || !A[19] || !squares || p1 > 4096u || p2 > 4096u || at > A[1] || many > A[1] - at) return NO;
      for (uint32_t k = 0; k < many; ++k) { const uint32_t t = rd(m, A[0] + (at + k) * 4u), n = t >> 20; if (t && (!n || n > 1024u || (t & 0xFFFFFu) > dots || (n + 3u) / 4u > dots - (t & 0xFFFFFu))) return NO; }
      continue;
    }
    if (p1 > 4096u || p2 > 4096u || !signed_range(F(p, 3), -32768, 32767) || !signed_range(F(p, 4), -32768, 32767) ||
        (uint64_t)(p0 & ~FOX_FAR_AT) + p1*p2 > (uint64_t)here * (A[22] ? 8u : 4u)) return NO;
  }
  for (uint32_t i = 0; i < A[5]; i += 4u) { const uint32_t v = F(A[4], i + 3u); if ((v & 65535u) >= A[3] || (v >> 16) > 255u) return NO; }
  uint32_t last = 0;
  for (uint32_t i = 0; i < A[7]; ++i) { const uint32_t v = F(A[6], i); if (v < last || v > A[5] / 4u) return NO; last = v; }
  for (uint32_t i = 0, p = F(r, 11); i < F(r, 12); ++i, p += 16u) {
    const uint32_t p0 = F(p, 0);
    if (!p0 || p0 > 32767u || F(p, 1) > 65535u || F(p, 2) > 1u || F(p, 3) > 65535u ||
        !span_ok(F(A[8], i), p0 + 1u, A[7])) return NO;
  }
  for (uint32_t i = 0, p = F(r, 13); i < F(r, 14); ++i, p += 16u) {
    const uint32_t p0 = F(p, 0), p1 = F(p, 1), p2 = F(p, 2);
    if (!p2 || p2 > 4096u || p1 != p2 || !inside(s, p0, p1, 12u) || !coordinate(F(p, 3))) return NO;
    for (uint32_t j = 0, col = p0; j < p1; ++j, col += 12u)
      if (F(col, 0) != INT32_MAX && (!coordinate(F(col, 0)) || !coordinate(F(col, 1)) || !signed_range(F(col, 2), -32768, 32767))) return NO;
  }
  for (uint32_t i = 0, p = A[10]; i < A[11]; ++i, p += 44u) {
    uint32_t P[11];
    for (uint32_t k = 0; k < 11u; ++k) P[k] = F(p, k);
    if (!P[4] || !P[5] || P[4] > 4096u || P[5] > 4096u || P[6] > 16u || P[7] > 1u ||
        P[8] > 255u || P[9] > 255u || P[10] > 255u || !inside(s, P[0], P[1], 4u) || !inside(s, P[2], P[3], 4u)) return NO;
    const uint32_t cells = P[4]*P[5]*P[6], bits = P[7] ? 2u : 1u;
    if ((uint64_t)cells * bits > (uint64_t)P[1]*4u) return NO;
    for (uint32_t j = 0; j < P[3]; ++j) if (F(P[2], j) >= A[3]) return NO;
    for (uint32_t j = 0; j < cells; ++j) {
      const uint32_t v = P[7] ? phalf(m, P[0], j) : pbyte(m, P[0], j), k = v & (P[7] ? 32767u : 127u);
      if (v && (!k || k > P[3])) return NO;
    }
  }
  for (uint32_t i = 0, p = A[12]; i < A[13]; ++i, p += 8u) if (!optional_index(F(p, 0), A[3]) || !coordinate(F(p, 1))) return NO;
  for (uint32_t i = 0, p = A[14]; i < A[15]; ++i, p += 20u) {
    const uint32_t p0 = F(p, 0);
    if (!optional_index(p0, A[3]) || F(p, 1) > 65535u || F(p, 2) > 65535u ||
        (p0 != MOVIE_NONE && (!span_ok(F(p, 1), F(p, 2), A[17]) || !signed_range(F(p, 3), 1, MOVIE_COORD) || !coordinate(F(p, 4))))) return NO;
  }
  for (uint32_t i = 0; i < F(r, 20); ++i) if (F(F(r, 19), i) >= arts) return NO;
  for (uint32_t i = 0, p = F(r, 9); i < F(r, 10); ++i, p += 56u) if (F(p, 0) > MOVIE_MS_MAX || !valid_args(m, p + 4u)) return NO;
  if (F(r, 21)) for (uint32_t i = 0; i < F(r, 10); ++i) if (!optional_index(F(F(r, 21), i), SPARKLE_HOOK+1u)) return NO;
  const uint32_t items = F(r, 7), many = F(r, 8);
  for (uint32_t i = 0, p = items; i < many; ++i, p += 60u) {
    uint32_t P[15];
    for (uint32_t k = 0; k < 15u; ++k) P[k] = F(p, k);
    if (P[8] > 65535u || P[9] > FOX_LAYER || !optional_index(P[3], many) || !optional_index(P[4], F(r, 10)) ||
        P[5] > 1024u || P[6] > 65535u || P[7] > 32767u || P[10] > 15u || P[11] > 1u || P[12] > 5u ||
        !signed_range(P[13], 0, MOVIE_COORD) || P[14] > 1u || !valid_keys(m, s, P[0], P[1], F(r, 12), P[9] == FOX_RIG)) return NO;
    if (P[3] != MOVIE_NONE) {
      const uint32_t ground = items + P[3] * 60u;
      if (P[3] == i || F(ground, 9) != FOX_MAP || F(ground, 2) >= F(r, 14)) return NO;
    }
    switch (P[9]) {
      case FOX_MAP: if (P[2] >= A[11]) return NO; break;
      case FOX_PICTURE: if (P[2] >= A[13]) return NO; break;
      case FOX_TEXT: if (i >= A[15]) return NO; break;
      case FOX_ART: if (P[2] >= F(r, 20)) return NO; break;
      case FOX_LAYER: if (P[2] > CONCERT_LAYER || P[7] > 1024u) return NO; break;
      default: break; // rig index comes from its keys
    }
  }
  return 1;
}

// Story strings use packed bytes. Stop at their section boundary even when a
// tampered file has a correct CRC but no NUL terminator.
static int valid_text(In *m, const Sec *s, uint32_t off, uint32_t lo, uint32_t hi) {
  if (!inside(s, off, 1u, 4u)) return NO;
  for (uint32_t i = 0; i < s->end - off && i <= 256u; ++i) {
    const uint32_t c = pbyte(m, off, i);
    if (!c) return 1;
    if (c < lo || c > hi) return NO;
  }
  return NO;
}
typedef struct { In *m; uint32_t at; } SongIn;          // one ESPTB container, as the tracker's validator reads it
static int read_song(void *ctx, uint32_t i, uint32_t *out) { SongIn *g = ctx; *out = rd(g->m, g->at + 4u * i); return !g->m->failed; }

#if COLOR_ART
// 256 words of colours, as many as a byte can choose, whatever the picture needs: no texel can then read outside the movie.
static int valid_palette(const In *m, const Sec *s, uint32_t off) { return !off || (inside(s, off, 1u, 4u) && m->solid - off >= 1024u); }
#endif

// Every check, in the order of the file's meaning. Returns MOVIE_OK and fills L, or a code and leaves L half-made.
static uint32_t check(In *m, Layout *L) {
  const uint32_t bytes = m->bytes;
  if (bytes < MOVIE_HEADER_BYTES || (bytes & 3u)) return BAD(MOVIE_BAD_SIZE);
  uint32_t h[16];
  for (uint32_t i = 0; i < 16u; ++i) h[i] = F(0, i);
  if (h[0] != MOVIE_MAGIC) return BAD(MOVIE_BAD_MAGIC);
  if ((h[1] & 0xFFFFu) != MOVIE_MAJOR || (h[1] >> 16) > MOVIE_MINOR) return BAD(MOVIE_BAD_VERSION);
  if (h[2] != MOVIE_HEADER_BYTES || h[3] != bytes || h[4] != MOVIE_HEADER_BYTES || h[6] != MOVIE_DIR_STRIDE || !h[5] || h[5] > MOVIE_DIR_MAX ||
      (h[7] & ~(MOVIE_FEATURE_FAR | (MOVIE_SQUARES_TOO ? MOVIE_FEATURE_SQUARES : 0u))) != MOVIE_FEATURES || h[8] || h[9] != W || h[10] != H || h[12] != 256u || h[14] || h[15]) return BAD(MOVIE_BAD_HEADER);
  if (crc32_in(m, 0, bytes, 52u) != h[13]) return BAD(MOVIE_BAD_CHECKSUM);
  m->sections = h[5];
  uint32_t last = MOVIE_HEADER_BYTES + m->sections * MOVIE_DIR_STRIDE;
  if (last > bytes) return BAD(MOVIE_BAD_DIRECTORY);
  for (uint32_t i = 0; i < m->sections; ++i) {             // in the order of the file, one after the other, nothing outside
    const uint32_t e = MOVIE_HEADER_BYTES + i * MOVIE_DIR_STRIDE, tag = rd(m, e), flags = rd(m, e + 4u), at = rd(m, e + 8u), n = rd(m, e + 12u);
    if (flags > 1u || at < last || at > bytes || at & 3u || n & 3u || n < MOVIE_PREFIX_BYTES || n > bytes - at) return BAD(MOVIE_BAD_DIRECTORY);
    if (flags) {
      switch (tag) {
        case MOVIE_TAG('M','E','T','A'): case MOVIE_TAG('A','R','T','S'): case MOVIE_TAG('P','A','R','T'):
        case MOVIE_TAG('R','O','L','E'): case MOVIE_TAG('W','R','L','D'): case MOVIE_TAG('T','I','M','E'):
        case MOVIE_TAG('S','T','R','Y'): case MOVIE_TAG('S','C','E','N'): case MOVIE_TAG('P','L','A','Y'):
        case MOVIE_TAG('S','O','N','G'): case MOVIE_TAG('C','U','E','S'):
        case MOVIE_TAG('D','O','T','S'): break;
        default: return BAD(MOVIE_BAD_SECTION); // unknown mandatory content
      }
    }
    for (uint32_t k = 0; k < i; ++k) if (rd(m, MOVIE_HEADER_BYTES + k * MOVIE_DIR_STRIDE) == tag) return BAD(MOVIE_BAD_DIRECTORY);
    if (crc32_in(m, at, at + n, MOVIE_NONE) != rd(m, e + 20u)) return BAD(MOVIE_BAD_CHECKSUM);
    last = at + n;
    if (tag == MOVIE_TAG('D','O','T','S')) { if (i + 1u != m->sections || !(h[7] & MOVIE_FEATURE_FAR)) return BAD(MOVIE_BAD_DIRECTORY); m->solid = at; }
#if CACHE_MOVIE
    else if (last > TLFS_LAYOUT_NEAR_MAX) return BAD(MOVIE_TOO_BIG);    // all but the far dots must lie where the CPU can look at it
#endif
  }
  uint32_t e;
  if ((e = find(m, MOVIE_TAG('M','E','T','A'), 64u, &L->meta)) || (e = find(m, MOVIE_TAG('A','R','T','S'), sizeof(Art), &L->arts)) || (e = find(m, MOVIE_TAG('P','A','R','T'), sizeof(Part), &L->part)) ||
      (e = find(m, MOVIE_TAG('R','O','L','E'), 16u, &L->role)) || (e = find(m, MOVIE_TAG('W','R','L','D'), 32u, &L->wrld)) || (e = find(m, MOVIE_TAG('T','I','M','E'), 32u, &L->time)) ||
      (e = find(m, MOVIE_TAG('S','T','R','Y'), 64u, &L->stry)) || (e = find(m, MOVIE_TAG('S','C','E','N'), 96u, &L->scen)) || (e = find(m, MOVIE_TAG('P','L','A','Y'), 32u, &L->play)) ||
      (e = find(m, MOVIE_TAG('S','O','N','G'), 8u, &L->song))) return e == MOVIE_MISSING_SECTION ? BAD(e) : e;
  if ((e = find(m, MOVIE_TAG('C','U','E','S'), 12u, &L->cues)) == MOVIE_MISSING_SECTION) { L->cues.count = 0; L->cues.table = 0; }
  else if (e) return e;
  L->dots = (Sec){0, 0, 0, 0, 0, 0};
  if (h[7] & MOVIE_FEATURE_FAR) {
    if ((e = find(m, MOVIE_TAG('D','O','T','S'), 4u, &L->dots))) return e == MOVIE_MISSING_SECTION ? BAD(e) : e;
    if (L->dots.count) return BAD(MOVIE_BAD_SECTION);
  }
  const Sec *arts = &L->arts, *part = &L->part, *role = &L->role, *wrld = &L->wrld, *time = &L->time, *stry = &L->stry, *meta = &L->meta,
    *scen = &L->scen, *play = &L->play, *song = &L->song, *cues = &L->cues;
  if (meta->count != 1u || wrld->count != 1u || time->count != 1u || stry->count != 1u) return BAD(MOVIE_BAD_SECTION);
  // ---- Pictures and parts ----
  for (uint32_t i = 0; i < arts->count; ++i) {
    const uint32_t a = rec(arts, i), aw = F(a, 3), ah = F(a, 4), frames = F(a, 5), abytes = F(a, 1);
    if (!aw || !ah || !frames || aw > 4096u || ah > 4096u || frames > 4096u || !inside(arts, F(a, 2), frames * 3u, 4u) || !inside(arts, F(a, 0), abytes / 4u + (abytes % 4u != 0), 4u) || !valid_art(m, a)) return BAD(MOVIE_BAD_RECORD);
#if COLOR_ART
    if (!valid_palette(m, arts, F(a, 6))) return BAD(MOVIE_BAD_RECORD);
#endif
  }
  for (uint32_t i = 0; i < part->count; ++i) {
    const uint32_t p = rec(part, i); const int32_t pw = (int32_t)F(p, 3), ph = (int32_t)F(p, 4);
#if COLOR_ART
    const uint32_t twice = F(p, 6) ? 2u : 1u;             // his picture, then hers
    if (!valid_palette(m, part, F(p, 5)) || !valid_palette(m, part, F(p, 6))) return BAD(MOVIE_BAD_RECORD);
#else
    const uint32_t twice = 1u;
#endif
    if (pw < 0 || ph < 0 || pw > 255 || ph > 255 || !signed_range(F(p, 1), -4096, 4096) || !signed_range(F(p, 2), -4096, 4096) || (pw && ph && !inside(part, F(p, 0), ((uint32_t)(pw * ph) * twice + 3u) / 4u, 4u))) return BAD(MOVIE_BAD_RECORD);
  }
  if (role->count < MOVIE_ROLE_COUNT) return BAD(MOVIE_BAD_ROLE);
  for (uint32_t i = 0; i < role->count; ++i) if (F(rec(role, i), 3)) return BAD(MOVIE_BAD_RECORD);
  static const uint8_t kinds[MOVIE_ROLE_COUNT] = {
#define MOVIE_ROLE_KIND(id, name, text, kind) [id] = MOVIE_ROLE_##kind,
    MOVIE_ROLES(MOVIE_ROLE_KIND)
#undef MOVIE_ROLE_KIND
  };
  // Minimum frames/words of the role ABI, used by fixed animation indices.
  static const uint8_t minimum[MOVIE_ROLE_COUNT] = {
    [ROLE_cutiedot_faces] = 12,
    [ROLE_cutiedot_front] = 8,
    [ROLE_cutiedot_play] = 8,
    [ROLE_cutiedot_poses] = 12,
    [ROLE_cutiedot_pull] = 8,
    [ROLE_cutiedot_ready] = 8,
    [ROLE_cutiedot_walk] = 8,
    [ROLE_effects] = 24,
    [ROLE_frame_face] = 4,
    [ROLE_frame_text] = 3,
    [ROLE_friend_bass] = 2,
    [ROLE_friend_cello] = 2,
    [ROLE_friend_cymbal] = 2,
    [ROLE_friend_drum] = 2,
    [ROLE_friend_faces] = 16,
    [ROLE_friend_harp] = 2,
    [ROLE_friend_horn] = 2,
    [ROLE_friend_trumpet] = 2,
    [ROLE_friend_violin] = 2,
    [ROLE_gate] = 4,
    [ROLE_heavens] = 24,
    [ROLE_hider] = 8,
    [ROLE_kouzy_back] = 8,
    [ROLE_kouzy_creep] = 8,
    [ROLE_kouzy_faces] = 14,
    [ROLE_kouzy_front] = 8,
    [ROLE_kouzy_hop] = 8,
    [ROLE_kouzy_idle] = 8,
    [ROLE_kouzy_jump] = 8,
    [ROLE_kouzy_look] = 8,
    [ROLE_kouzy_play] = 8,
    [ROLE_kouzy_poses] = 12,
    [ROLE_kouzy_pull] = 8,
    [ROLE_kouzy_ready] = 8,
    [ROLE_kouzy_scare] = 8,
    [ROLE_kouzy_sights] = 8,
    [ROLE_kouzy_solo] = 8,
    [ROLE_kouzy_stroll] = 8,
    [ROLE_kouzy_walk] = 8,
    [ROLE_letters] = 74,
    [ROLE_near] = 8,
    [ROLE_stage] = 8,
    [ROLE_tiles] = 17,
    [ROLE_together] = 4,
    [ROLE_kouzy_head] = 2,
    [ROLE_kouzy_tail] = 2,
    [ROLE_kouzy_halo] = 2,
    [ROLE_kouzy_trot_body] = 8,
    [ROLE_cutiedot_head] = 2,
    [ROLE_kouzy_run_head] = 2,
    [ROLE_kouzy_run_tail] = 2,
    [ROLE_kouzy_run_halo] = 2,
    [ROLE_kouzy_run_scarf] = 2,
    [ROLE_kouzy_run_legs] = 8,
    [ROLE_kouzy_flee_head] = 2,
    [ROLE_kouzy_flee_halo] = 2,
    [ROLE_kouzy_flee_drops] = 8,
    [ROLE_cutiedot_run_head] = 2,
    [ROLE_cutiedot_run_drops] = 8,
    [ROLE_kouzy_slope_heads] = 8,
    [ROLE_kouzy_slope_legs] = 8,
    [ROLE_kouzy_up_tail] = 2,
    [ROLE_kouzy_up_scarf] = 2,
    [ROLE_kouzy_up_halo] = 2,
    [ROLE_cutiedot_up_head] = 2,
    [ROLE_kouzy_down_tail] = 2,
    [ROLE_kouzy_down_scarf] = 2,
    [ROLE_kouzy_down_halo] = 2,
    [ROLE_cutiedot_down_head] = 2,
    [ROLE_kouzy_trot_joints] = 16,
    [ROLE_cutiedot_shades] = 2,
    [ROLE_kouzy_run_joints] = 16,
    [ROLE_kouzy_flee_joints] = 16,
    [ROLE_cutiedot_run_joints] = 16,
    [ROLE_kouzy_up_joints] = 8,
    [ROLE_kouzy_down_joints] = 8,
  };
  for (uint32_t i = 1; i < MOVIE_ROLE_COUNT; ++i) {      // every role that the firmware knows, of the kind it expects
    if (!kinds[i]) continue;
    const uint32_t r = rec(role, i), kind = F(r, 0), index = F(r, 1), count = F(r, 2);
    if (kind == MOVIE_ROLE_NONE && !index && !count) continue;   // left out: this show never draws it
    if (kind != kinds[i]) return BAD(MOVIE_BAD_ROLE);
    if (kind == MOVIE_ROLE_ART && (index >= arts->count || F(rec(arts, index), 5) < minimum[i])) return BAD(MOVIE_BAD_ROLE);
    if (kind == MOVIE_ROLE_PART && (!count || count < minimum[i] || count > 255u || index >= part->count || count > part->count - index)) return BAD(MOVIE_BAD_ROLE);
    if (kind == MOVIE_ROLE_WORDS && (!count || count < minimum[i] || !inside(role, index, count, 4u))) return BAD(MOVIE_BAD_ROLE);
  }
  // Frames of the picture of a role (validated above as a picture).
#define ROLE_FRAMES(id) (F(rec(role, id), 0) ? F(rec(arts, F(rec(role, id), 1)), 5) : 0u)   // 0 if the movie left it out
  // ---- The world, time and story ----
  uint32_t q[8], t[8], s[16], mt[16];
  for (uint32_t i = 0; i < 8u; ++i) { q[i] = F(rec(wrld, 0), i); t[i] = F(rec(time, 0), i); }
  for (uint32_t i = 0; i < 16u; ++i) { s[i] = F(rec(stry, 0), i); mt[i] = F(rec(meta, 0), i); }
  if (!q[0] || !q[1] || q[0] > 4096u || q[1] > 256u || q[3] != q[0] * q[1] || !inside(wrld, q[2], (q[3] + 3u) / 4u, 4u) || !inside(wrld, q[4], q[5], 12u) ||
      q[7] != q[0] * 8u || !inside(wrld, q[6], q[7], 4u)) return BAD(MOVIE_BAD_RECORD);
  for (uint32_t i = 0; i < q[5]; ++i) if (F(q[4], i * 3u) >= arts->count) return BAD(MOVIE_BAD_RECORD);
  const uint32_t tiles = ROLE_FRAMES(ROLE_tiles);
  if (tiles) for (uint32_t i = 0; i < q[3]; ++i) if (pbyte(m, q[2], i) > tiles) return BAD(MOVIE_BAD_RECORD);   // no tiles: a show that never shows the world
  if (t[5] || t[6] || t[7]) return BAD(MOVIE_BAD_RECORD);
  if (!t[0] || t[0] > 60000u || !t[1] || !inside(time, t[2], (t[0] + 2u) / 2u, 4u) || !inside(time, t[3], t[4], 16u)) return BAD(MOVIE_BAD_RECORD);
  for (uint32_t i = 12; i < 16; ++i) if (s[i]) return BAD(MOVIE_BAD_RECORD);
  if (!s[1] || !inside(stry, s[0], s[1] / 4u + (s[1] % 4u != 0), 4u) || !inside(stry, s[2], s[3], sizeof(Say)) || !inside(stry, s[4], s[5], sizeof(Shout)) || !inside(stry, s[6], s[7], sizeof(Step)) ||
      !inside(stry, s[8], s[9], sizeof(Heaven)) || !inside(stry, s[10], s[11], sizeof(Effect))) return BAD(MOVIE_BAD_RECORD);
  for (uint32_t i = 7; i < 16; ++i) if (mt[i]) return BAD(MOVIE_BAD_RECORD);
  if (mt[1] > 80u || !inside(meta, mt[0], (mt[1] + 4u) / 4u, 4u) || mt[3] > 3u || !inside(meta, mt[5], mt[6], 4u)) return BAD(MOVIE_BAD_RECORD);
  if (!mt[2] || mt[2] > MOVIE_MS_MAX || mt[2] != h[11]) return BAD(MOVIE_BAD_RECORD);
  // META declares the exact ASCII length, including no early NUL. The final
  // word's unused bytes must be zero, not invisible extension data.
  for (uint32_t i = 0; i < ((mt[1] + 4u) & ~3u); ++i) {
    const uint32_t c = pbyte(m, mt[0], i);
    if (i < mt[1] ? (c < 32u || c > 126u) : c != 0u) return BAD(MOVIE_BAD_RECORD);
  }
  if (t[1] > 32u) return BAD(MOVIE_BAD_RECORD);
  for (uint32_t i = 1; i <= t[0]; ++i) if (phalf(m, t[2], i) <= phalf(m, t[2], i-1u)) return BAD(MOVIE_BAD_RECORD);
  if (s[1] > ROLE_FRAMES(ROLE_letters) || !s[7]) return BAD(MOVIE_BAD_RECORD);
  for (uint32_t i = 0, line = s[2]; i < s[3]; ++i, line += 32u) {
    uint32_t l[8];
    for (uint32_t k = 0; k < 8u; ++k) l[k] = F(line, k);
    const uint32_t before = i ? F(line - 32u, 5) : 0;    // the style of the line before
    if (l[0] >= l[1] || l[1] > 4000000u || l[2] > MOUSE || l[4] > 12u || (l[5] & ~(uint32_t)LOOK_ALL) ||
        (l[5] & 255u) >= TEXT_STYLES || (l[5] >> 9 & 3u) == 3u || (l[5] >> 11 & 3u) == 3u || l[6] > 15u || ((l[6] & 4u) && !i) || ((l[6] & 8u) && i+1u == s[3]) || ((l[6] & 1u) && (!i || (!(l[5] & 256u) && (before & 256u)))) || ((l[6] & 2u) && i+1u == s[3]) ||
        !valid_text(m, stry, l[7], l[5] & 256u ? 1u : 32u, l[5] & 256u ? s[1] : 126u)) return BAD(MOVIE_BAD_RECORD);
    if (l[2] >= KOUZY) {
      const uint32_t who = l[2] == KOUZY ? ROLE_kouzy_faces : l[2] == CUTIEDOT ? ROLE_cutiedot_faces : ROLE_friend_faces;
      if (l[3] >= ROLE_FRAMES(who)) return BAD(MOVIE_BAD_RECORD);
    }
  }
  for (uint32_t i = 0, line = s[4]; i < s[5]; ++i, line += 28u)
    if (F(line, 0) >= F(line, 1) || F(line, 1) > 4000000u || F(line, 2) > FLOAT_TEXT || !F(line, 3) || F(line, 3) > 4096u ||
        !coordinate(F(line, 4)) || !coordinate(F(line, 5)) || !valid_text(m, stry, F(line, 6), 1u, s[1])) return BAD(MOVIE_BAD_RECORD);
  for (uint32_t i = 0, line = s[6]; i < s[7]; ++i, line += 12u) {
    const uint32_t l0 = F(line, 0), l1 = F(line, 1), b0 = i ? F(line - 12u, 0) : 0, b1 = i ? F(line - 12u, 1) : 0;
    if (l0 > 4000000u || l1 >= q[0]*16u || F(line, 2) > FLEE || (i && l0 <= b0)) return BAD(MOVIE_BAD_RECORD);
    if (i && (uint64_t)(l0 - b0) * (l1 > b1 ? l1 - b1 : b1 - l1) > INT32_MAX) return BAD(MOVIE_BAD_RECORD);
  }
  for (uint32_t i = 0, line = t[3]; i < t[4]; ++i, line += 16u)
    if (F(line, 0) >= F(line, 1) || F(line, 1) > 4000000u || F(line, 2) > 10u || F(line, 3) > F(line, 1) - F(line, 0) ||
        (i && F(line, 0) < F(line - 16u, 1))) return BAD(MOVIE_BAD_RECORD);
  const uint32_t sky_frames = ROLE_FRAMES(ROLE_heavens);
  for (uint32_t i = 0, line = s[8]; i < s[9]; ++i, line += 36u)
    if (F(line, 0) >= F(line, 1) || F(line, 1) > 4000000u || F(line, 2) >= sky_frames || !F(line, 7) || F(line, 7) > 4096u || F(line, 8) > 256u ||
        !coordinate(F(line, 3)) || !coordinate(F(line, 4)) || !coordinate(F(line, 5)) || !coordinate(F(line, 6))) return BAD(MOVIE_BAD_RECORD);
  const uint32_t fx_frames = ROLE_FRAMES(ROLE_effects);
  for (uint32_t i = 0, line = s[10]; i < s[11]; ++i, line += 16u)
    if (F(line, 0) > 4000000u || (i && F(line, 0) < F(line - 16u, 0)) || F(line, 1) >= fx_frames ||
        (F(line, 1) < 12u && F(line, 1)+5u >= fx_frames) || !coordinate(F(line, 2)) || !coordinate(F(line, 3))) return BAD(MOVIE_BAD_RECORD);
#undef ROLE_FRAMES
  // Bound the native scene cache and every nested renderer reference before binding.
  for (uint32_t i = 0; i < scen->count; ++i) {
    const uint32_t r = rec(scen, i);
    if (F(r, 8) > MOVIE_ITEMS || F(r, 10) > 8u || F(r, 12) > MOVIE_RIGS || F(r, 14) > MOVIE_GROUNDS) return BAD(MOVIE_TOO_BIG);
    if (F(r, 23) || !F(r, 3) || !inside(scen, F(r, 7), F(r, 8), 60u) || !inside(scen, F(r, 9), F(r, 10), 56u) ||
        !inside(scen, F(r, 11), F(r, 12), 16u) || !inside(scen, F(r, 13), F(r, 14), 16u) ||
        !inside(scen, F(r, 15), F(r, 16), 52u) || !inside(scen, F(r, 17), F(r, 18), 60u) ||
        !inside(scen, F(r, 19), F(r, 20), 4u) || !inside(scen, F(r, 22), 1u, 92u)) return BAD(MOVIE_BAD_RECORD);
    const uint32_t a = F(r, 22);
    if (F(a, 11) > MOVIE_TILES) return BAD(MOVIE_TOO_BIG);
    if (!inside(scen, F(a, 10), F(a, 11), 44u) || !valid_scene(m, scen, r, arts->count, (L->dots.end - L->dots.payload) / 4u, h[7] & MOVIE_FEATURE_SQUARES)) return BAD(MOVIE_BAD_RECORD);
  }
  if (play->count != t[4]) return BAD(MOVIE_BAD_RECORD);
  for (uint32_t i = 0; i < play->count; ++i) {
    const uint32_t r = rec(play, i), sc = F(r, 0);
    if (F(r, 7) || sc >= scen->count || F(r, 3) > 1u || F(r, 4) > MOVIE_MS_MAX || F(r, 5) != F(t[3], i*4u) || F(r, 6) > 4000000u ||
        !valid_fires(m, play, F(r, 1), F(r, 2), F(rec(scen, sc), 10))) return BAD(MOVIE_BAD_RECORD);
  }
  // ---- Songs: ESPTB, each one checked as the tracker checks it ----
  if (!song->count || song->count > MOVIE_SONGS) return BAD(MOVIE_TOO_BIG);
  if (mt[3] ? mt[4] != song->count - 1u : mt[4] != MOVIE_NONE) return BAD(MOVIE_BAD_RECORD);
  for (uint32_t i = 0; i < song->count; ++i) {
    const uint32_t r = rec(song, i), at = F(r, 0), words = F(r, 1);
    SongIn g = {m, at};
    if (!inside(song, at, words, 4u) || words < 25u || !esptb_valid(read_song, &g, words)) return BAD(MOVIE_BAD_SONG);
  }
  L->songs_many = mt[3] ? song->count - 1u : song->count;
  if (!L->songs_many) return BAD(MOVIE_BAD_RECORD);
  uint32_t bank_macros = 0;
  if (mt[3]) {
    const uint32_t bank = F(rec(song, song->count - 1u), 0);
    bank_macros = F(bank, 23) & 65535u;
    if (F(bank, 11) != mt[3]) return BAD(MOVIE_BAD_RECORD); // prevent SFX voice pool overflow
  }
  for (uint32_t i = 0; i < cues->count; ++i) {
    const uint32_t r = rec(cues, i), r1 = F(r, 1), r2 = F(r, 2), id = r1 & 65535u, flags = r1 >> 16;
    if ((flags > 2u && flags != 4u && flags != 8u) || (i && F(r, 0) < F(r - 12u, 0))) return BAD(MOVIE_BAD_RECORD);
    if (flags == 1u) { if (id >= L->songs_many) return BAD(MOVIE_BAD_RECORD); }
    else if (flags == 8u) { if (id > 1u || r2) return BAD(MOVIE_BAD_RECORD); }               // the song stands still, or goes on
    else if (flags == 4u) { if (id > 256u || r2 > 4096u) return BAD(MOVIE_BAD_RECORD); }   // the song gets quieter, or comes back
    else if (!mt[3] || id >= bank_macros || (flags == 2u && (r2 & 255u) >= bank_macros) || (r2 >> 8 & 255u) > 15u) return BAD(MOVIE_BAD_RECORD);
  }
  return MOVIE_OK;
}
// Runs check() and turns any failed read into MOVIE_BAD_READ, whatever the rule that saw the zero said.
static uint32_t check_all(In *m, Layout *L) {
  const uint32_t code = check(m, L);
  if (m->failed) { m->line = __LINE__; return MOVIE_BAD_READ; }
  return code;
}
