// Standalone little-endian N3 fixture. Immutable source of n aligned words.
// Validate once before calling n3_row. No byte accesses to mapped artwork.
#include <stdint.h>
#include <stddef.h>

int n3_validate(const volatile uint32_t *p, size_t n) {
    if (!p || ((uintptr_t)p & 3) || n < 4 || n > 782336/4 || p[0] != 0x3142334e)
        return 0;
    uint32_t w = p[1], h = p[2], palettes = p[3];
    if (!w || w > 4096 || !h || h > 240 || !palettes || palettes > 2)
        return 0;
    uint32_t dir = 4 + 8 * palettes;
    if (dir + h >= n || p[dir] != dir + h + 1 || p[dir+h] != n)
        return 0;
    for (uint32_t y = 0; y < h; ++y) {
        uint32_t a = p[dir+y], b = p[dir+y+1];
        if (b < a || b > n) return 0;
        if (a == b) continue;
        uint32_t span = p[a], x = span & 65535, len = span >> 16;
        if (!len || x + len > w || b-a != 1 + (len+3)/4) return 0;
        if ((len & 3) && (p[b-1] >> (8*(len & 3)))) return 0;
    }
    return 1;
}

// Return mapped palette pointer or NULL. Output cannot overlap source.
// Decode [left,left+width) into ceil(width/4) words, clipped to 320 texels.
const volatile uint32_t *n3_row(const volatile uint32_t *p, uint32_t variant,
        uint32_t y, uint32_t left, uint32_t width, uint32_t *out, size_t words) {
    if (!p || !out || (((uintptr_t)p | (uintptr_t)out) & 3) ||
        !width || width > 320 || words < (width+3)/4 ||
        y >= p[2] || variant >= p[3] || left >= p[1] || width > p[1]-left)
        return NULL;
    for (uint32_t i = 0; i < (width+3)/4; ++i) out[i] = 0;
    uint32_t d = 4 + p[3]*8 + y, a = p[d];
    if (a != p[d+1]) {
        uint32_t span = p[a], x = span & 65535, end = x + (span >> 16);
        if (end > left+width) end = left+width;
        for (uint32_t i = left > x ? left : x; i < end; ++i) {
            uint32_t src = i-x, dst = i-left;
            uint32_t t = (p[a+1+src/4] >> (8*(src%4))) & 255;
            out[dst/4] |= t << (8*(dst%4));
        }
    }
    return p + 4 + 8*variant;
}
