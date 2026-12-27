# CutieDot's flute: she takes it out, lifts it, and plays. Every picture has its own face, so all 24 stay whole.
src=open('cut6.py').read(); i=src.index("sheet('kouzy-trot'"); exec(src[:i])
def silver(a,k):                                 # cream paws hold it, so the flute becomes white, and what is around it a little darker
    v=a.astype(int); s=((v.min(2)>95)&(v.max(2)-v.min(2)<34)).astype(np.uint8); s[:215,:]=0
    n,l,st,_=cv2.connectedComponentsWithStats(cv2.dilate(s,np.ones((9,9),np.uint8)),connectivity=8); s*=np.isin(l,[q for q in range(1,n) if (s*(l==q)).sum()>60]).astype(np.uint8)
    if s.sum()<80: return a,k
    near=cv2.dilate(s,np.ones((19,19),np.uint8))>0; a=a.copy(); a[near&(s==0)]=(a[near&(s==0)]*.62).astype(np.uint8); a[s>0]=255; return a,k
def sheet(f,out,hi):
    im=P(f); fr=[]
    for j in range(2):
        for i in range(4): fr.append(fit(silver(*cell(im,X[i][0],Y[j][0],X[i][1],Y[j][1],holes=700)),48/440,48,46,hi,2))
    save(out,fr)
for n in('pull','ready','play'): sheet('cutiedot-flute-'+n,'cutiedot-'+n,.93)
rows=[]
for n in('cutiedot-pull','cutiedot-ready','cutiedot-play','kouzy-play'):
    a=cv2.imread(A+n+'.png',-1).astype(float); rows.append(np.pad(a[...,0]*a[...,3]/255+30*(1-a[...,3]/255),2))
cv2.imwrite('preview.png',cv2.resize(np.concatenate(rows).clip(0,255).astype(np.uint8),None,fx=4,fy=4,interpolation=0))
