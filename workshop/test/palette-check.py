"""Tests for ST7735 baked palette and binary coverage."""
import numpy as np
from palette256 import indexed

# Each of 255 unique colors is exact, including opaque black.
ramp = np.arange(255, dtype=np.uint8)
rgb = np.stack((ramp, ramp, ramp), axis=1)[None]
i, pal = indexed(rgb, np.full((1, 255), 255, np.uint8), 255)
assert i.dtype == np.uint8 and i.nbytes == 255
assert len(pal) == 256 and pal[0] == 0
assert set(i.ravel()) == set(range(1, 256))
assert pal[i[0, 0]] == 0xff000000 and pal[i[0, -1]] == 0xfffefefe

# A whole Bayer cell approximates alpha to within half a coverage step.
# Reset the pattern on every frame even for non-multiple-of-eight widths.
rgb = np.full((8, 18, 3), 128, np.uint8)
for alpha in range(256):
    i, pal = indexed(rgb, np.full((8, 18), alpha, np.uint8), 9)
    assert np.array_equal(i[:, :9], i[:, 9:])
    assert abs(np.count_nonzero(i[:, :8]) - alpha*64/255) <= .5
    assert pal[0] == 0 and all(c >> 24 == 255 for c in pal[1:])

# More source colors than slots. Flat patches can use two neighboring
# entries, and repeated frames get exactly the same dither pattern.
y, x = np.indices((128, 160))
rgb = np.stack((x//8*12, y//8*16, (x//8+y//8)*6), axis=2).astype(np.uint8)
rgb = np.tile(rgb, (1, 2, 1))
i, pal = indexed(rgb, np.full(rgb.shape[:2], 255, np.uint8), 160)
assert len(pal) == 256 and i.min() >= 1
assert np.array_equal(i[:, :160], i[:, 160:])
assert np.ptp(i.reshape(16, 8, 40, 8), axis=(1, 3)).any()
print("Palette colors, transparent index, coverage and stable color dithering passed")

# A2:index6 keeps all 64 indices, including zero, at every nonzero level.
rgb = np.repeat(np.arange(64, dtype=np.uint8).reshape(8, 8, 1), 3, axis=2)
for level in range(1, 4):
    i, pal = indexed(rgb, np.full((8, 8), 85*level, np.uint8), 8, a2=True)
    assert len(pal) == 64 and i.nbytes == 64
    assert np.all(i >> 6 == level)
    assert np.array_equal(i & 63, rgb[..., 0])
    assert pal[0] == 0 and pal[63] == 0x3f3f3f

for alpha in range(256):
    i, _ = indexed(rgb, np.full((8, 8), alpha, np.uint8), 8, a2=True)
    levels = i >> 6
    assert np.ptp(levels) <= 1
    assert abs(int(levels.sum()) - alpha*64/85) <= .5
    assert not i[levels == 0].any()
print("A2:index6 levels, dithering and all 64 colors passed")

from palette256 import rgba_indexed

# The same color at every possible opacity fits exactly, including holes.
levels = np.arange(256, dtype=np.uint8).reshape(16, 16)
solid = np.full((16, 16, 3), [23, 48, 192], np.uint8)
i, pal = rgba_indexed(solid, levels, 16)
decoded = np.array(pal, np.uint32)[i]
assert len(pal) == 256 and pal[0] == 0 and i.nbytes == 256
assert np.array_equal(decoded >> 24, levels)
assert np.all((decoded[levels > 0] & 0xffffff) == 0x1730c0)

# Opaque sheets can use all 256 colors, including opaque index zero.
gray = np.repeat(levels[..., None], 3, axis=2)
i, pal = rgba_indexed(gray, np.full_like(levels, 255), 16)
assert len(pal) == 256 and np.array_equal(i, levels) and pal[0] == 0xff000000

# Many low-opacity colors can collapse onto identical premultiplied points.
# Keep exact holes and opaque areas separate even under quantization.
y, x = np.indices((32, 32))
rgb = np.stack([x*7, y*7, (x+y)*3], axis=2).astype(np.uint8)
for alpha in (np.ones_like(x, np.uint8), np.where(x < 2, 0, np.minimum(255, y*16))):
    i, pal = rgba_indexed(np.tile(rgb,(1,2,1)), np.tile(alpha,(1,2)), 32)
    assert len(pal) <= 256 and np.array_equal(i[:, :32], i[:, 32:])
    got = np.array(pal, np.uint32)[i[:, :32]] >> 24
    assert np.array_equal(got == 0, alpha == 0)
    assert np.array_equal(got == 255, alpha == 255)
print("RGBA8888 palettes preserve exact colors, alpha endpoints and frame alignment")
