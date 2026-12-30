"""Build a separate flash bank of frame-cropped 2x source artwork."""
from pathlib import Path
import cv2
import numpy as np

BASE = 0x100000
LIMIT = 0x3f8000


class DoubleArt:
    def __init__(self):
        self.data = bytearray()
        self.offsets = {}
        self.seen = {}

    def add(self, name, alpha, frames, palette, crops):
        if palette is None:
            return
        path = Path(__file__).resolve().parents[1] / 'studio/full' / (name + '.webp')
        if not path.exists():
            return
        src = cv2.imread(str(path), cv2.IMREAD_UNCHANGED)
        h, w = alpha.shape
        if src is None or src.shape[:2] != (h*8, w*8):
            raise ValueError(f'Unexpected source dimensions for {name}')
        mass = src[:, :, 3].astype(np.float32)/255 if src.shape[2] == 4 else np.ones(src.shape[:2], np.float32)
        size = (2*w, 2*h)
        area = cv2.resize(mass, size, interpolation=cv2.INTER_AREA)
        rgb = cv2.resize(src[:, :, 2::-1]*mass[:, :, None], size, interpolation=cv2.INTER_AREA)
        rgb /= np.maximum(area[:, :, None], 1e-6)
        # Reuse the film's 16-color palette and alternate actor indices.
        best = np.full(area.shape, np.inf, np.float32)
        index = np.zeros_like(area, np.uint8)
        for i, c in enumerate(palette):
            target = np.array([(c>>11)*255/31, ((c>>5)&63)*255/63, (c&31)*255/31], np.float32)
            distance = ((rgb-target)**2).sum(axis=2)
            index[distance < best] = i
            np.minimum(best, distance, out=best)
        pixels = np.where(area >= 1/30, np.rint(area*15).astype(np.uint8)*16 | index, 0)
        for frame, (x, y, width, height) in enumerate(crops):
            if not width or not height:
                continue
            left = 2*(frame*(w//frames)+x)
            tile = pixels[2*y:2*(y+height), left:left+2*width]
            assert tile.shape == (2*height, 2*width)
            # Store each phase contiguously for sequential flash reads.
            raw = tile.reshape(height, 2, width, 2).transpose(1, 3, 0, 2).tobytes()
            opaque = np.all(tile >= 240)
            if opaque:
                a = np.frombuffer(raw, np.uint8)
                raw = ((a[::2]&15) | (a[1::2]<<4)).tobytes()
            key = (opaque, raw)
            if key not in self.seen:
                self.seen[key] = BASE + len(self.data) | (0x80000000 if opaque else 0)
                self.data.extend(raw)
                self.data.extend(bytes(-len(self.data)%4))
            self.offsets[name, frame] = self.seen[key]

    def write(self, out):
        self.data.extend(bytes(-len(self.data)%128))
        if BASE + len(self.data) > LIMIT:
            raise ValueError("Double artwork exceeds 4 MiB flash budget")
        (Path(out)/'double.bin').write_bytes(self.data)
        print(f'2x bank: {len(self.offsets)} frames, {len(self.seen)} distinct, {len(self.data)} bytes')
