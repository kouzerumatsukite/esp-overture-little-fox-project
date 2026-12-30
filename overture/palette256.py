"""Dither ST7735 artwork to one byte using keyed, A2:index6 or RGBA palettes."""
import heapq
from pathlib import Path

import numpy as np
from color_asset import read_rgb
from pack_rows import pack_rows

# Anchor coverage to each frame's origin, before cropping or mirroring.
BAYER = np.zeros((1, 1), dtype=np.int32)
for _ in range(3):
    BAYER = np.block([[4*BAYER, 4*BAYER+2], [4*BAYER+3, 4*BAYER+1]])


def centers(points, weight, limit, opaque=None):
    """Weighted median cut on color coordinates shared across frames."""
    if len(points) <= limit:
        return points
    boxes = []

    def push(ids):
        span = np.ptp(points[ids], axis=0)
        axis = int(span.argmax())
        score = weight[ids].sum() * int(span[axis])**2 if len(ids) > 1 else -1
        heapq.heappush(boxes, (-score, int(ids[0]), axis, ids))

    if opaque is None:
        push(np.arange(len(points)))
    else:
        # Both groups compete for slots, but their centroids never mix.
        for mask in (opaque, ~opaque):
            if mask.any():
                push(np.flatnonzero(mask))
    while len(boxes) < limit:
        _, _, axis, ids = heapq.heappop(boxes)
        ids = ids[points[ids, axis].argsort(kind='stable')]
        mass = weight[ids].cumsum()
        cut = min(len(ids)-1, int(mass.searchsorted(mass[-1]/2))+1)
        push(ids[:cut])
        push(ids[cut:])
    return np.rint([np.average(points[b], axis=0, weights=weight[b])
                    for _, _, _, b in boxes]).astype(np.int32)


def dither(points, pal, inv, rank):
    # Project onto a nearby palette segment. Penalize distant endpoints
    # to avoid speckles. Use a separate threshold order from coverage.
    cost = (pal*pal).sum(axis=1, dtype=np.int32) - 2*(points @ pal.T)
    first = cost.argmin(axis=1)
    base = pal[first]
    err = points - base
    mix = np.zeros(len(points))
    second = first.copy()
    best = np.zeros(len(points))
    count = min(8, len(pal))
    for candidate in np.argpartition(cost, count-1, axis=1)[:, :count].T:
        delta = pal[candidate] - base
        length = (delta*delta).sum(axis=1)
        dot = (err*delta).sum(axis=1)
        t = np.clip(dot / np.maximum(length, 1), 0, 1)
        gain = t*(2*dot - t*length) - 0.12*t*(1-t)*length
        take = gain > best
        best[take], mix[take], second[take] = gain[take], t[take], candidate[take]
    return np.where(mix[inv]*64 > rank+.5, second[inv], first[inv])


def rgba_indexed(rgb, alpha, width):
    """One byte selects a complete straight RGBA8888 color."""
    visible = alpha != 0
    index = np.zeros_like(alpha, np.uint8)
    # Only sheets with holes need to dedicate a slot to transparency.
    entries = [0] if not visible.all() else []
    if not visible.any():
        return index, entries
    limit = 256 - len(entries)
    samples = np.column_stack((rgb[visible], alpha[visible]))
    rgba, inv, weights = np.unique(samples, axis=0, return_inverse=True, return_counts=True)
    inv = inv.ravel()
    rgba = rgba.astype(np.int32)
    if len(rgba) <= limit:
        palette = rgba
        index[visible] = inv + len(entries)
    else:
        # Compare how colors composite on light and dark backgrounds.
        # Center premultiplied RGB on mid-gray and weight opacity separately.
        a = rgba[:, 3:]
        premul = np.rint((2*rgba[:, :3]-255)*a/255).astype(np.int32)
        points = np.column_stack((premul, 2*a))
        opaque = rgba[:, 3] == 255
        pal = centers(points, weights, limit, opaque)
        alpha8 = np.clip((pal[:, 3:]+1)//2, 1, 255)
        rgb8 = np.clip(np.rint((pal[:, :3]*255/alpha8+255)/2), 0, 255)
        palette = np.column_stack((rgb8, alpha8)).astype(np.int32)
        y, x = np.nonzero(visible)
        rank = BAYER[y % 8, (x % width) % 8]
        codes = np.empty(len(inv), np.uint8)
        for solid in (False, True):
            src = np.flatnonzero(opaque == solid)
            if not len(src):
                continue
            dst = np.flatnonzero((palette[:, 3] == 255) == solid)
            mask = opaque[inv] == solid
            local = np.searchsorted(src, inv[mask])
            codes[mask] = dst[dither(points[src], pal[dst], local, rank[mask])]
        index[visible] = codes + len(entries)
    entries.extend((int(a)<<24)|(int(r)<<16)|(int(g)<<8)|int(b) for r,g,b,a in palette)
    return index, entries


def indexed(rgb, alpha, width, a2=False):
    y, x = np.indices(alpha.shape)
    x %= width
    # Dither only the remainder between neighboring levels. Exact A2
    # levels (0, 85, 170, 255) stay uniform, even on moving silhouettes.
    limit = 64 if a2 else 255
    level, remainder = np.divmod(alpha.astype(np.int32)*(3 if a2 else 1), 255)
    level += remainder*128 > (2*BAYER[y % 8, x % 8]+1)*255
    visible = level != 0
    index = np.zeros_like(alpha, np.uint8)
    if not visible.any():
        return index, [0]
    points, inv, weight = np.unique(rgb[visible], axis=0, return_inverse=True, return_counts=True)
    inv = inv.ravel()
    points = points.astype(np.int32)
    if a2:
        weight = np.bincount(inv, weights=level[visible])
    pal = centers(points, weight, limit)
    if len(points) <= limit:
        index[visible] = inv
    else:
        rank = BAYER[(y+3*x) % 8, (x+2*y) % 8][visible]
        index[visible] = dither(points, pal, inv, rank)
    colors = [(int(r)<<16)|(int(g)<<8)|int(b) for r,g,b in pal]
    if a2:
        index |= level.astype(np.uint8) << 6
        return index, colors
    index[visible] += 1
    return index, [0] + [0xff000000 | c for c in colors]


def compile_palettes(content, here, load, report, packed, mode):
    """Replace the compiled payload only. Dialogue retains its luma decoder."""
    full = Path(here).parent/'studio/full'
    info = {r['name']: r for r in report}
    for a in content['parts'] + content['arts']:
        if a.get('palette') is None:
            continue
        name = a['name']
        luma, coverage = load(name)
        alpha = np.rint(coverage*255).astype(np.uint8)
        rgb = read_rgb(full/(name+'.webp'), alpha.shape)
        if rgb is None:
            rgb = read_rgb(Path(here)/'art'/(name+'.png'), alpha.shape)
        if rgb is None:
            rgb = np.repeat(np.rint(luma*255).astype(np.uint8)[..., None], 3, axis=2)
        part = 'boxes' not in a
        count = len(a['frames']) if part else a['frames']
        width = alpha.shape[1] // count
        def encode(colors):
            if mode == 3:
                return rgba_indexed(colors, alpha, width)
            return indexed(colors, alpha, width, a2=mode == 2)

        indices, a['palette'] = encode(rgb)
        full_frame = mode == 3 and bool(alpha.all())
        if mode == 3:
            info[name].update(palette_colors=len(a['palette']), alpha_bits=8,
                              alpha_levels=len({c >> 24 for c in a['palette']}))
        elif mode == 2:
            info[name].update(palette_colors=len(a['palette']), alpha_bits=2)
        else:
            info[name].update(palette_colors=len(a['palette'])-1, transparent_index=0)
        alt = read_rgb(full/('her-'+name+'.webp'), alpha.shape) if part else None
        if alt is not None:
            alt, a['her'] = encode(alt)
        boxes, data, offsets = [], bytearray(), {}
        for i in range(count):
            start = i * width
            frame = indices[:, start:start+width]
            ys, xs = np.nonzero(frame)
            x, y, w, h = (int(xs.min()), int(ys.min()), int(np.ptp(xs))+1,
                          int(np.ptp(ys))+1) if len(xs) else (0, 0, 0, 0)
            if full_frame:
                # Zero is a real color in fully covered sheets.
                x, y, w, h = 0, 0, width, frame.shape[0]
            raw = frame[y:y+h, x:x+w].tobytes()
            if part:
                if alt is not None:
                    raw += alt[y:y+h, start+x:start+x+w].tobytes()
                a['frames'][i] = dict(x=x, y=y, w=w, h=h, data=raw) if raw else None
            else:
                if raw not in offsets:
                    offsets[raw] = len(data)
                    data.extend(raw)
                boxes.extend([offsets[raw], x|(w<<16), y|(h<<16)])
        if not part:
            a['data'], a['boxes'] = pack_rows(bytes(data), boxes) if packed and not full_frame else (bytes(data), boxes)
