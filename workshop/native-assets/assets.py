"""Host-only N3 row fixture and native-grid comparison."""
import argparse
import struct
from pathlib import Path

import numpy as np
from PIL import Image

FULL = Path(__file__).resolve().parents[2] / "studio/full"
CAP = 782336
MAGIC = 0x3142334e
SAMPLE = ["kouzy-head", "kouzy-tail", "kouzy-halo", "kouzy-trot-body"]


def original(path, scale):
    with Image.open(path) as im:
        size = tuple((v * scale + 8) // 16 for v in im.size)
        # Filter premultiplied channels and coverage together, then unassociate.
        return im.convert("RGBa").resize(size, Image.Resampling.BOX).convert("RGBA")


def rgb565(rgb):
    q = (np.asarray(rgb, dtype=np.int64) * [31, 63, 31] + 127) // 255
    return (q @ [2048, 32, 1]).astype("<u2")


def encode(image, other):
    rgba = np.array(image)
    alpha = (rgba[:, :, 3].astype(int) + 8) // 17
    visible = alpha > 0
    rgb = rgba[:, :, :3].copy()
    rgb[~visible] = 0
    q = Image.fromarray(rgb).quantize(16, method=Image.Quantize.MEDIANCUT)
    index = np.asarray(q)
    pal = np.zeros((16, 3), dtype=int)
    colors = np.array(q.getpalette()).reshape(-1, 3)
    pal[:len(colors)] = colors
    palettes = [rgb565(pal)]
    if other is not None:
        alt = np.asarray(other, dtype=int)
        for i in range(16):
            mask = visible & (index == i)
            weight = alt[mask, 3]
            total = weight.sum()
            if total:
                pal[i] = (alt[mask, :3].T @ weight + total // 2) // total
        palettes.append(rgb565(pal))
    return np.where(visible, alpha * 16 + index, 0).astype("u1"), palettes


def pack(data, palettes):
    h, w = data.shape
    if not (1 <= w <= 4096 and 1 <= h <= 240 and len(palettes) in (1, 2)):
        raise ValueError("unsupported N3 geometry or palette count")
    raw = bytearray(struct.pack("<4I", MAGIC, w, h, len(palettes)))
    for palette in palettes:
        raw.extend(palette.tobytes())
    offsets = [len(raw) // 4 + h + 1]
    payload = bytearray()
    for row in data:
        xs = np.flatnonzero(row)
        if xs.size:
            start, end = int(xs[0]), int(xs[-1]) + 1
            payload.extend(struct.pack("<HH", start, end - start))
            payload.extend(row[start:end].tobytes())
            payload.extend(bytes(-len(payload) % 4))
        offsets.append(offsets[0] + len(payload) // 4)
    return bytes(raw + struct.pack(f"<{h+1}I", *offsets) + payload)


def error(data, palette, ref):
    # Compare premultiplied channels including coverage at native resolution.
    codes = palette[data & 15].astype(int)
    rgb = np.stack((codes >> 11, codes >> 5 & 63, codes & 31), axis=-1)
    rgb = (rgb * 255 + [15, 31, 15]) // [31, 63, 31]
    rgba = np.dstack((rgb, (data >> 4) * 17)).astype("u1")
    decoded = Image.fromarray(rgba).resize(ref.size, Image.Resampling.NEAREST)
    diff = np.asarray(decoded.convert("RGBa"), dtype=int) - np.asarray(ref.convert("RGBa"))
    return (diff ** 2).sum(), diff.size


def check_fit(size, reserved):
    if reserved < 0 or size + reserved > CAP:
        raise ValueError(f"active cache overflow: {size} artwork + {reserved} other, cap {CAP}")


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--all", action="store_true", help="measure all Studio sheets")
    parser.add_argument("--export", type=Path, help="write selected tier after cache check")
    parser.add_argument("--tier", type=int, choices=(2, 4, 5), default=5,
                        help="export scale in half-units")
    parser.add_argument("--reserved", type=int, default=0, help="other active movie bytes")
    args = parser.parse_args()
    names = SAMPLE
    if args.all:
        names = sorted(p.stem for p in FULL.glob("*.webp") if not p.name.startswith("her-"))
    for scale in (2, 4, 5):
        blobs = {}
        dense = rows = sse = count = 0
        for name in names:
            paths = [FULL / (name + ".webp")]
            alt = FULL / ("her-" + name + ".webp")
            if alt.exists():
                paths.append(alt)
            other = original(alt, scale) if alt.exists() else None
            data, palettes = encode(original(paths[0], scale), other)
            blobs[name] = pack(data, palettes)
            dense += 16 + 32 * len(palettes) + ((data.size + 3) & ~3)
            rows += len(data)
            for path, palette in zip(paths, palettes):
                err, n = error(data, palette, original(path, 5))
                sse += err
                count += n
        size = sum(map(len, blobs.values()))
        print(f"{scale/2:g}x {len(names)} sheets {rows} rows {dense} dense {size} sparse "
              f"RMSE {(sse/count)**0.5:.3f} remaining {CAP-size-args.reserved}")
        if args.export and scale == args.tier:
            check_fit(size, args.reserved)
            args.export.mkdir()
            for name, blob in blobs.items():
                (args.export / (name + ".n3")).write_bytes(blob)


if __name__ == "__main__":
    main()
