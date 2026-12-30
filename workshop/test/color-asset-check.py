import numpy as np
from color_asset import palette16, rgb565
rgb=np.array([[[255,0,0],[0,255,0],[0,0,255],[255,255,255]]],np.uint8)
a=np.array([[15,15,8,0]],np.uint8)
i,p,h=palette16(rgb,a)
assert p[i[0,0]]==0xf800 and p[i[0,1]]==0x07e0 and p[i[0,2]]==0x001f
assert (a<<4|i)[0,2]>>4==8
assert len(p)==16 and h==p
i2,p2,h2=palette16(rgb,a)
assert np.array_equal(i,i2) and p==p2 and h==h2
print('Palette codec preserves RGB primaries, A4 coverage and determinism')

from rgba_art import BASE, RgbaArt
bank=RgbaArt()
values=np.arange(256,dtype=np.uint8).reshape(16,16)
colors=np.stack([values,255-values,values//2],axis=2)
assert bank.store(colors,values)==BASE
assert bank.store(colors,values)==BASE and len(bank.data)==4*256
for a,pixel in enumerate(np.frombuffer(bank.data,dtype='<u4')):
    assert pixel == ((a<<24)|(a<<16)|((255-a)<<8)|(a//2) if a else 0)
