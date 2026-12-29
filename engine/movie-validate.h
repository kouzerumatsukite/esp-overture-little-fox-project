// Internal validation for the mapped movie reader. No allocation, no native pointers
// from the package, and only aligned word reads (including packed byte arrays).
// Call only after the owning sections have passed their directory/prefix checks.
static const uint32_t *at(const File *f, uint32_t offset) { return f->w + ((offset < f->bytes ? offset : 0u) >> 2); }
static uint32_t packed_byte(const uint32_t *p, uint32_t i) { return p[i >> 2] >> ((i & 3u) * 8u) & 255u; }
static uint32_t packed_half(const uint32_t *p, uint32_t i) { return p[i >> 1] >> ((i & 1u) * 16u) & 65535u; }
static int signed_range(uint32_t v, int32_t lo, int32_t hi) { return (int32_t)v >= lo && (int32_t)v <= hi; }
static int optional_index(uint32_t v, uint32_t count) { return v == MOVIE_NONE || v < count; }
static int span_ok(uint32_t start, uint32_t count, uint32_t size) { return start <= size && count <= size - start; }

static int valid_art(const File *f, const Art *a) {
  const uint32_t *box = at(f, a->boxes), *data = at(f, a->data);
  for (uint32_t i = 0; i < a->frames; ++i, box += 3) {
    const uint32_t x = box[1] & 65535u, y = box[2] & 65535u, w = box[1] >> 16, h = box[2] >> 16;
    if (!span_ok(x, w, a->w) || !span_ok(y, h, a->h)) return 0;
    if (!w || !h) { if (w || h) return 0; continue; }
    if (box[0] & 0x80000000u) {
      const uint32_t start = box[0] & 0x7fffffffu;
      if (!span_ok(start, h, a->bytes / 4u)) return 0;
      for (uint32_t j = 0; j < h; ++j) {
        const uint32_t row = data[start + j], len = row >> 24;
        if (!span_ok(row >> 16 & 255u, len, w) || !span_ok(row & 65535u, len, a->bytes)) return 0;
      }
    } else if (!span_ok(box[0], w * h, a->bytes)) return 0;
  }
  return 1;
}

// Schema 1's fixed-point renderer has a bounded coordinate/scale/time domain.
// These are format/renderer limits, not the dimensions or duration of Overture.
#define MOVIE_COORD (4096 * 256)
#define MOVIE_MS_MAX 3600000u
static int coordinate(uint32_t v) { return signed_range(v, -MOVIE_COORD, MOVIE_COORD); }
static int valid_keys(const File *f, const Sec *s, uint32_t off, uint32_t count, uint32_t rigs, int is_rig) {
  if (!count || count > 65535u || !inside(s, off, count, 52u)) return 0;
  const uint32_t *k = at(f, off);
  uint32_t last = 0;
  for (uint32_t i = 0; i < count; ++i, k += 13) {
    if (k[0] < last || k[0] > MOVIE_MS_MAX || !coordinate(k[1]) || !coordinate(k[2]) ||
        !k[3] || k[3] > 4096u || !signed_range(k[4], -32768, 32767) || !signed_range(k[5], -32768, 32767) ||
        k[6] > 255u || k[7] > 5u || k[8] > 5u || k[9] > 1u || !signed_range(k[10], -4096, 4096) ||
        k[11] > 255u || k[12] > 255u || (is_rig && k[5] >= rigs)) return 0;
    last = k[0];
  }
  return 1;
}
static int valid_args(const uint32_t *a) {
  if (a[0] > 4095u) return 0;
  for (uint32_t i = 1; i < 13; ++i) if (!signed_range(a[i], -32768, 32767)) return 0;
  // The procedural layers treat their frame parameter as a nonnegative count.
  return signed_range(a[3], 0, 1024) && signed_range(a[4], 0, 1000) &&
         signed_range(a[5], 0, 400) && signed_range(a[7], 0, 100) && a[8] <= 1u;
}
static int valid_fires(const File *f, const Sec *s, uint32_t off, uint32_t count, uint32_t triggers) {
  if (count > 65535u || !inside(s, off, count, 60u)) return 0;
  const uint32_t *r = at(f, off); uint32_t last = 0;
  for (uint32_t i = 0; i < count; ++i, r += 15) {
    if (r[0] < last || r[0] > MOVIE_MS_MAX || r[1] >= triggers || !valid_args(r + 2)) return 0;
    last = r[0];
  }
  return 1;
}
static int valid_scene(const File *f, const Sec *s, const uint32_t *r, uint32_t arts) {
  if (r[0] != W || r[1] != H || !r[2] || r[2] > 4096u || !r[3] || r[3] > MOVIE_MS_MAX ||
      r[4] > 1u || r[5] > 1u || !optional_index(r[6], r[8]) || r[16] > 255u ||
      !valid_keys(f, s, r[15], r[16], 0, 0) || !valid_fires(f, s, r[17], r[18], r[10]) ||
      (r[21] && !inside(s, r[21], r[10], 4u))) return 0;
  const uint32_t *a = at(f, r[22]);
  // Every variable-length child array of FoxArt. Palette rendering writes
  // uint16_t; Overture's logical canvas is uint8_t even on the TFT targets.
  const uint32_t strides[] = {4, 20, 4, 4, 4, 44, 8, 20, 4};
  for (uint32_t i = 0; i < 9; ++i) if (!inside(s, a[2*i], a[2*i+1], strides[i])) return 0;
  if (a[18] || a[19] || a[20] > 255u || !a[21] || a[21] > 16u || a[22] > 1u ||
      a[5] % 4u || a[9] < r[12]) return 0;
  const uint32_t *p = at(f, a[2]);
  for (uint32_t i = 0; i < a[3]; ++i, p += 5) {
    if (p[1] > 4096u || p[2] > 4096u || !signed_range(p[3], -32768, 32767) || !signed_range(p[4], -32768, 32767) ||
        (uint64_t)p[0] + p[1]*p[2] > (uint64_t)a[1] * (a[22] ? 8u : 4u)) return 0;
  }
  p = at(f, a[4]);
  for (uint32_t i = 0; i < a[5]; i += 4u) if ((p[i+3] & 65535u) >= a[3] || (p[i+3] >> 16) > 255u) return 0;
  p = at(f, a[6]); uint32_t last = 0;
  for (uint32_t i = 0; i < a[7]; ++i) { if (p[i] < last || p[i] > a[5] / 4u) return 0; last = p[i]; }
  p = at(f, r[11]); const uint32_t *rig_from = at(f, a[8]);
  for (uint32_t i = 0; i < r[12]; ++i, p += 4) {
    if (!p[0] || p[0] > 32767u || p[1] > 65535u || p[2] > 1u || p[3] > 65535u ||
        !span_ok(rig_from[i], p[0] + 1u, a[7])) return 0;
  }
  p = at(f, r[13]);
  for (uint32_t i = 0; i < r[14]; ++i, p += 4) {
    if (!p[2] || p[2] > 4096u || p[1] != p[2] || !inside(s, p[0], p[1], 12u) || !coordinate(p[3])) return 0;
    const uint32_t *col = at(f, p[0]);
    for (uint32_t j = 0; j < p[1]; ++j, col += 3)
      if (col[0] != INT32_MAX && (!coordinate(col[0]) || !coordinate(col[1]) || !signed_range(col[2], -32768, 32767))) return 0;
  }
  p = at(f, a[10]);
  for (uint32_t i = 0; i < a[11]; ++i, p += 11) {
    if (!p[4] || !p[5] || p[4] > 4096u || p[5] > 4096u || p[6] > 16u || p[7] > 1u ||
        p[8] > 255u || p[9] > 255u || p[10] > 255u || !inside(s, p[0], p[1], 4u) || !inside(s, p[2], p[3], 4u)) return 0;
    const uint32_t cells = p[4]*p[5]*p[6], bits = p[7] ? 2u : 1u;
    if ((uint64_t)cells * bits > (uint64_t)p[1]*4u) return 0;
    const uint32_t *kinds = at(f, p[2]), *data = at(f, p[0]);
    for (uint32_t j = 0; j < p[3]; ++j) if (kinds[j] >= a[3]) return 0;
    for (uint32_t j = 0; j < cells; ++j) {
      const uint32_t v = p[7] ? packed_half(data, j) : packed_byte(data, j), k = v & (p[7] ? 32767u : 127u);
      if (v && (!k || k > p[3])) return 0;
    }
  }
  p = at(f, a[12]);
  for (uint32_t i = 0; i < a[13]; ++i, p += 2) if (!optional_index(p[0], a[3]) || !coordinate(p[1])) return 0;
  p = at(f, a[14]);
  for (uint32_t i = 0; i < a[15]; ++i, p += 5) {
    if (!optional_index(p[0], a[3]) || p[1] > 65535u || p[2] > 65535u ||
        (p[0] != MOVIE_NONE && (!span_ok(p[1], p[2], a[17]) || !signed_range(p[3], 1, MOVIE_COORD) || !coordinate(p[4])))) return 0;
  }
  p = at(f, r[19]);
  for (uint32_t i = 0; i < r[20]; ++i) if (p[i] >= arts) return 0;
  p = at(f, r[9]);
  for (uint32_t i = 0; i < r[10]; ++i, p += 14) if (p[0] > MOVIE_MS_MAX || !valid_args(p+1)) return 0;
  if (r[21]) { p = at(f, r[21]); for (uint32_t i = 0; i < r[10]; ++i) if (!optional_index(p[i], SPARKLE_HOOK+1u)) return 0; }
  const uint32_t *items = at(f, r[7]); p = items;
  for (uint32_t i = 0; i < r[8]; ++i, p += 15) {
    if (p[8] > 65535u || p[9] > FOX_LAYER || !optional_index(p[3], r[8]) || !optional_index(p[4], r[10]) ||
        p[5] > 1024u || p[6] > 65535u || p[7] > 32767u || p[10] > 15u || p[11] > 1u || p[12] > 5u ||
        !signed_range(p[13], 0, MOVIE_COORD) || p[14] > 1u || !valid_keys(f, s, p[0], p[1], r[12], p[9] == FOX_RIG)) return 0;
    if (p[3] != MOVIE_NONE) {
      const uint32_t *ground = items + p[3]*15u;
      if (p[3] == i || ground[9] != FOX_MAP || ground[2] >= r[14]) return 0;
    }
    switch (p[9]) {
      case FOX_MAP: if (p[2] >= a[11]) return 0; break;
      case FOX_PICTURE: if (p[2] >= a[13]) return 0; break;
      case FOX_TEXT: if (i >= a[15]) return 0; break;
      case FOX_ART: if (p[2] >= r[20]) return 0; break;
      case FOX_LAYER: if (p[2] > CONCERT_LAYER || p[7] > 1024u) return 0; break;
      default: break; // rig index comes from its keys
    }
  }
  return 1;
}

// Story strings use packed bytes. Stop at their section boundary even when a
// tampered file has a correct CRC but no NUL terminator.
static int valid_text(const File *f, const Sec *s, uint32_t off, uint32_t lo, uint32_t hi) {
  if (!inside(s, off, 1u, 4u)) return 0;
  const uint32_t *p = at(f, off);
  for (uint32_t i = 0; i < s->end - off && i <= 256u; ++i) {
    const uint32_t c = packed_byte(p, i);
    if (!c) return 1;
    if (c < lo || c > hi) return 0;
  }
  return 0;
}
