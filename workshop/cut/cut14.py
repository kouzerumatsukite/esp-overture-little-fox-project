# Kouzy walks upright: calm, and sightseeing. Both sheets have the same legs, so of the second one only the heads are kept: eight faces that look around.
src=open('cut6.py').read(); i=src.index("sheet('kouzy-trot'"); exec(src[:i])
NECK=27                                          # from this row on it is body
def frames(f): im=P(f); return [fit(cell(im,X[i][0],Y[j][0],X[i][1],Y[j][1],holes=700),48/440,48,46,1.04,2) for j in range(2) for i in range(4)]
calm=frames('kouzy-walk-calm')
save('kouzy-stroll',calm)
# The older upright walk name now uses the preferred calm style, including in full.py.
save('kouzy-walk',calm)
heads=frames('kouzy-walk-sightseeing')
for v,k in heads: k[NECK:]=0
save('kouzy-sights',heads)
rows=[]
for n in('kouzy-stroll','kouzy-sights'):
    a=cv2.imread(A+n+'.png',-1).astype(float); rows.append(np.pad(a[...,0]*a[...,3]/255+30*(1-a[...,3]/255),2))
b=rows[0].copy(); h=rows[1]; b[:NECK+2]=h[:NECK+2]; rows.append(b)      # any head on any legs
cv2.imwrite('preview.png',cv2.resize(np.concatenate(rows).clip(0,255).astype(np.uint8),None,fx=4,fy=4,interpolation=0))
