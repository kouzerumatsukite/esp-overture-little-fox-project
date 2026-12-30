"""Dither ST7735 artwork to one byte with keyed transparency or A2:index6."""
import heapq
from pathlib import Path

import numpy as np
from color_asset import read_rgb
from pack_rows import pack_rows

# Anchor coverage to each frame's origin, before cropping or mirroring.
BAYER = np.zeros((1, 1), dtype=np.int32)
for _ in range(3):
    BAYER = np.block([[4*BAYER, 4*BAYER+2], [4*BAYER+3, 4*BAYER+1]])


def centers(points, weight, limit):
    """Weighted median cut on visible RGB triples, shared across frames."""
    if len(points) <= limit:
        return points
    boxes = []

    def push(ids):
        span = np.ptp(points[ids], axis=0)
        axis = int(span.argmax())
        score = weight[ids].sum() * int(span[axis])**2
        heapq.heappush(boxes, (-score, int(ids[0]), axis, ids))

    push(np.arange(len(points)))
    while len(boxes) < limit:
        _, _, axis, ids = heapq.heappop(boxes)
        ids = ids[points[ids, axis].argsort(kind='stable')]
        mass = weight[ids].cumsum()
        cut = min(len(ids)-1, int(mass.searchsorted(mass[-1]/2))+1)
        push(ids[:cut])
        push(ids[cut:])
    return np.rint([np.average(points[b], axis=0, weights=weight[b])
                    for _, _, _, b in boxes]).astype(np.int32)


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
        # Project onto a nearby palette segment. Penalize distant endpoints
        # to avoid speckles. Use a separate threshold order from coverage.
        cost = (pal*pal).sum(axis=1, dtype=np.int32) - 2*(points @ pal.T)
        first = cost.argmin(axis=1)
        base = pal[first]
        err = points - base
        mix = np.zeros(len(points))
        second = first.copy()
        best = np.zeros(len(points))
        for candidate in np.argpartition(cost, 7, axis=1)[:, :8].T:
            delta = pal[candidate] - base
            length = (delta*delta).sum(axis=1)
            dot = (err*delta).sum(axis=1)
            t = np.clip(dot / np.maximum(length, 1), 0, 1)
            gain = t*(2*dot - t*length) - 0.12*t*(1-t)*length
            take = gain > best
            best[take], mix[take], second[take] = gain[take], t[take], candidate[take]
        rank = BAYER[(y+3*x) % 8, (x+2*y) % 8][visible]
        index[visible] = np.where(mix[inv]*64 > rank+.5, second[inv], first[inv])
    colors = [(int(r)<<16)|(int(g)<<8)|int(b) for r,g,b in pal]
    if a2:
        index |= level.astype(np.uint8) << 6
        return index, colors
    index[visible] += 1
    return index, [0] + [0xff000000 | c for c in colors]


def compile_palettes(content, here, load, report, packed, a2=False):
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
        indices, a['palette'] = indexed(rgb, alpha, width, a2)
        if a2:
            info[name].update(palette_colors=len(a['palette']), alpha_bits=2)
        else:
            info[name].update(palette_colors=len(a['palette'])-1, transparent_index=0)
        alt = read_rgb(full/('her-'+name+'.webp'), alpha.shape) if part else None
        if alt is not None:
            alt, a['her'] = indexed(alt, alpha, width, a2)
        boxes, data, offsets = [], bytearray(), {}
        for i in range(count):
            start = i * width
            frame = indices[:, start:start+width]
            ys, xs = np.nonzero(frame)
            x, y, w, h = (int(xs.min()), int(ys.min()), int(np.ptp(xs))+1,
                          int(np.ptp(ys))+1) if len(xs) else (0, 0, 0, 0)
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
            a['data'], a['boxes'] = pack_rows(bytes(data), boxes) if packed else (bytes(data), boxes)
