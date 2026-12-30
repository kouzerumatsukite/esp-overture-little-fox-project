"""Store cropped ST7735 frames as aligned 0xAARRGGBB flash words."""
from pathlib import Path

import numpy as np
from color_asset import read_rgb

BASE = 0x50000
LIMIT = 0x3f8000


# Frequent cache misses in a full Overture host replay, especially on
# scrolling layers. Placement is a hint only, never a residency guarantee.
MAPPED_FIRST = {
    'ground', 'sky-night', 'wood-mid', 'trees-pink', 'near', 'woodland-stage',
    'frame-face', 'wood-gate', 'hills-day', 'wood-trees', 'twilight-bay',
    'mountains', 'heavens', 'hill', 'tiles', 'wood-far', 'logo', 'wood-floor',
}


class RgbaArt:
    def __init__(self):
        self.data = bytearray()
        self.seen = {}

    def store(self, rgb, alpha):
        pixels = np.empty((*alpha.shape, 4), np.uint8)
        pixels[..., :3] = rgb[..., ::-1]
        pixels[..., 3] = alpha
        pixels[alpha == 0] = 0
        raw = pixels.tobytes()
        if raw not in self.seen:
            if BASE + len(self.data) + len(raw) > LIMIT:
                raise ValueError("RGBA artwork exceeds 4 MiB flash budget")
            self.seen[raw] = BASE + len(self.data)
            self.data.extend(raw)
        return self.seen[raw]

    def compile(self, content, here, load, out):
        # Replace only the firmware payload, after exporting the normal movie.
        full = Path(here).parent/'studio/full'
        assets = content['parts'] + content['arts']
        for a in sorted(assets, key=lambda item: item['name'] not in MAPPED_FIRST):
            if a.get('palette') is None:  # dialogue or shared frame data
                continue
            name = a['name']
            luma, coverage = load(name)
            alpha = np.rint(coverage*255).astype(np.uint8)
            rgb = read_rgb(full/(name+'.webp'), alpha.shape)
            if rgb is None:
                rgb = read_rgb(Path(here)/'art'/(name+'.png'), alpha.shape)
            if rgb is None:
                rgb = np.repeat(np.rint(luma*255).astype(np.uint8)[..., None], 3, axis=2)
            a['palette'] = None
            if 'boxes' in a:
                boxes = a['boxes']
                for i in range(a['frames']):
                    across, down = boxes[3*i+1:3*i+3]
                    x = i*a['w'] + (across & 65535)
                    y = down & 65535
                    tile = np.s_[y:y+(down>>16), x:x+(across>>16)]
                    # Bit 30 distinguishes bank addresses from dialogue offsets.
                    boxes[3*i] = 0x40000000 | self.store(rgb[tile], alpha[tile])
                a['data'] = bytes(4)  # raw rows use the physical box address
            else:
                alt = read_rgb(full/('her-'+name+'.webp'), alpha.shape)
                a['her'] = None
                width = alpha.shape[1] // len(a['frames'])
                for i, frame in enumerate(a['frames']):
                    if not frame:
                        continue
                    x, y = i*width + frame['x'], frame['y']
                    tile = np.s_[y:y+frame['h'], x:x+frame['w']]
                    base = self.store(rgb[tile], alpha[tile])
                    other = self.store(alt[tile], alpha[tile]) if alt is not None else base
                    frame['data'] = np.array([base, other], dtype='<u4').tobytes()
        self.data.extend(bytes(-len(self.data) % 128))
        (Path(out)/'rgba.bin').write_bytes(self.data)
        print(f'RGBA bank: {len(self.seen)} distinct crops, {len(self.data)} bytes')
