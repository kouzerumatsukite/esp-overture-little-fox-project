"""Verify independent 2x palette generation using tiny lossless Studio sheets."""
from pathlib import Path
from tempfile import TemporaryDirectory

import cv2
import numpy as np

from double_art import BASE, MAPPED_END, DoubleArt

with TemporaryDirectory() as tmp:
    here = Path(tmp)/'overture'
    full = here.parent/'studio/full'
    full.mkdir(parents=True)
    # Four different subpixels, including opaque black and fractional alpha.
    # The small PNG and its palette deliberately disagree with all four.
    def source(name, colors):
        bgra = np.array(colors, dtype='<u4').reshape(2, 2).view(np.uint8).reshape(2, 2, 4)
        image = bgra.repeat(4, axis=0).repeat(4, axis=1)
        assert cv2.imwrite(str(full/(name+'.webp')), image, [cv2.IMWRITE_WEBP_QUALITY, 101])

    original = [0xff000000, 0xff112233, 0x3800ff00, 0x80fe0001]
    alternate = [0xff996655, 0x0400aabb, 0x77000000, 0]
    source('stage', original)
    source('sky', original)
    source('head', original)
    source('her-head', alternate)
    art = dict(name='stage', frames=1, boxes=[0, 0, 0], palette=[0xffabcdef])
    sky = dict(art, name="sky")
    part = dict(name='head', frames=[None])
    bank = DoubleArt()
    bank.compile(dict(arts=[art, sky], parts=[part]), here, lambda _: (np.zeros((1, 1)),), [])
    assert sky['palette'] is None and len(sky['data']) == 4
    assert sky['detail_boxes'] == art['detail_boxes']
    assert art['palette'] == [0xffabcdef]
    addr, across, down = art['detail_boxes']
    assert across == down == 1 << 16

    def decode(start, palette):
        return [palette[i] for i in bank.data[start-BASE:start-BASE+4]]

    assert decode(addr, art['detail_palette']) == original
    start = part['frames'][0]['detail']
    assert decode(start, part['palette']) == original
    assert decode(start+4, part['her']) == alternate
    bank.write(tmp)
    assert len(bank.data) % 128 == 0

bank = DoubleArt()
bank.data.extend(bytes(MAPPED_END - BASE - 4))
assert bank.store(bytes(8)) == MAPPED_END
assert bank.store(bytes(8)) == MAPPED_END
