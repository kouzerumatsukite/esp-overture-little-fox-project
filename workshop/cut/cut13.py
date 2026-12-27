# Kouzy in the dark wood: he walks with folded ears, and he looks around. Every picture has its own face, so all 16 stay whole.
src=open('cut6.py').read(); i=src.index("sheet('kouzy-trot'"); exec(src[:i])
for f,out in(('kouzy-walk-scared','kouzy-creep'),('kouzy-look-around','kouzy-look')):
    im=P(f); save(out,[fit(cell(im,X[i][0],Y[j][0],X[i][1],Y[j][1],holes=700),48/440,48,46,1.04,2) for j in range(2) for i in range(4)])
rows=[]
for n in('kouzy-creep','kouzy-look','kouzy-walk'):
    a=cv2.imread(A+n+'.png',-1).astype(float)[-46:]; b=a[...,0]*a[...,3]/255+30*(1-a[...,3]/255); rows.append(np.pad(b[:,:384],((2,2),(2,2+384-min(384,b.shape[1])))))
cv2.imwrite('preview.png',cv2.resize(np.concatenate(rows).clip(0,255).astype(np.uint8),None,fx=4,fy=4,interpolation=0))
