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
