"""Build independent RGBA8888 palettes and phase-major ILI9341 textures."""
from pathlib import Path
import os

import cv2
import numpy as np

from palette256 import rgba_indexed

BASE = 0x80000 if os.environ.get("ILI_FULLSCREEN") == "1" else 0x78000
MAPPED_END = 0x100000
# First in the mapped window by observed flash fills across a host replay.
HOT = ('heavens', 'sky-night', 'wood-gate', 'wood-mid', 'ground', 'trees-pink',
       'gate', 'kouzy-back', 'wood-trees', 'together', 'hills-day', 'mountains',
       'frame-face', 'woodland-stage', 'tiles', 'near')
# Direct, single-resolution sampling outside filtered_image in scenes.c.
ROW_SHEETS = {'stage', 'ground', 'hills-day'}
LIMIT = 0x3f8000


def source_sheet(path, width, height, frames):
    """Downsample Studio's original 8x sheet directly to 2x in premultiplied space."""
    src = cv2.imread(str(path), cv2.IMREAD_UNCHANGED)
    if src is None or src.shape[:2] != (height*8, width*frames*8):
        raise ValueError(f'Unexpected source dimensions for {path}')
    mass = src[:, :, 3].astype(np.float32)/255 if src.shape[2] == 4 else np.ones(src.shape[:2], np.float32)
    size = (2*width*frames, 2*height)
    area = cv2.resize(mass, size, interpolation=cv2.INTER_AREA)
    rgb = cv2.resize(src[:, :, 2::-1]*mass[:, :, None], size, interpolation=cv2.INTER_AREA)
    rgb /= np.maximum(area[:, :, None], 1e-6)
    alpha = np.rint(area*255).astype(np.uint8)
    pixels, palette = rgba_indexed(np.rint(rgb).clip(0, 255).astype(np.uint8), alpha, width*2)
    return pixels, palette, alpha


def phase_bytes(tile):
    h, w = tile.shape
    return tile.reshape(h//2, 2, w//2, 2).transpose(1, 3, 0, 2).tobytes()


class DoubleArt:
    def __init__(self):
        self.data = bytearray()
        self.seen = {}
        self.frames = 0

    def store(self, raw):
        if raw not in self.seen:
            # Never split a crop across the hardware window boundary.
            pos = BASE + len(self.data)
            if pos < MAPPED_END < pos + len(raw):
                self.data.extend(bytes(MAPPED_END-pos))
            self.seen[raw] = BASE + len(self.data)
            self.data.extend(raw)
            self.data.extend(bytes(-len(raw) % 4))
        self.frames += 1
        return self.seen[raw]

    def compile(self, content, here, load, report):
        full = Path(here).parent/'studio/full'
        info = {r['name']: r for r in report}
        priority = {name: i for i, name in enumerate(HOT)}
        assets = content['parts'] + content['arts']
        for a in sorted(assets, key=lambda a: priority.get(a['name'], len(HOT))):
            name = a['name']
            path = full/(name+'.webp')
            if name in ('letters', 'frame-text') or not path.exists():
                continue
            part = 'boxes' not in a and 'same' not in a
            height, total = load(name)[0].shape
            if 'same' in a:
                count = next(s['frames'] for s in content['arts'] if s['name'] == a['same'])
            else:
                count = len(a['frames']) if part else a['frames']
            width = total // count
            indices, palette, coverage = source_sheet(path, width, height, count)
            alt = None
            if part:
                # Double mode always samples parts through the phase renderer.
                # Keep only the 2x data for these parts, including actor variants.
                a['palette'], a['her'] = palette, None
                other = full/('her-'+name+'.webp')
                if other.exists():
                    alt, a['her'], other_alpha = source_sheet(other, width, height, count)
                    coverage = np.maximum(coverage, other_alpha)
            else:
                a['detail_palette'], a['detail_boxes'] = palette, []
                # Other sheets have a dedicated 2x path for every draw. Keep
                # authored dimensions, but omit unreachable low-res payloads.
                if name not in ROW_SHEETS and 'boxes' in a:
                    a['data'], a['boxes'], a['palette'] = bytes(4), [0]*len(a['boxes']), None
            if name in info:
                info[name].update(detail_source=path.name, detail_colors=len(palette),
                                  detail_alpha_levels=len({c >> 24 for c in palette}))
            for i in range(count):
                start = i*2*width
                # Round bounds outwards to include all four subpixels of an
                # authored pixel. Index zero can be opaque, so use source alpha.
                ys, xs = np.nonzero(coverage[:, start:start+2*width])
                if not len(xs):
                    if part:
                        a['frames'][i] = None
                    else:
                        a['detail_boxes'].extend([0, 0, 0])
                    continue
                x, y = int(xs.min())//2, int(ys.min())//2
                w, h = int(xs.max())//2+1-x, int(ys.max())//2+1-y
                tile = np.s_[2*y:2*(y+h), start+2*x:start+2*(x+w)]
                raw = phase_bytes(indices[tile])
                if alt is not None:
                    raw += phase_bytes(alt[tile])
                base = self.store(raw)
                if part:
                    a['frames'][i] = dict(x=x, y=y, w=w, h=h, detail=base)
                else:
                    a['detail_boxes'].extend([base, x|(w<<16), y|(h<<16)])

    def write(self, out):
        self.data.extend(bytes(-len(self.data)%128))
        if BASE + len(self.data) > LIMIT:
            raise ValueError(f'Double artwork exceeds 4 MiB flash budget: {len(self.data)} bytes')
        (Path(out)/'double.bin').write_bytes(self.data)
        print(f'2x bank: {self.frames} frames, {len(self.seen)} distinct, {len(self.data)} bytes')
