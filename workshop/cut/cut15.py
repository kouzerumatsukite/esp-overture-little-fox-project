# The curtain of the theatre, from closed to tied back. Its two sides are the same, so only the left half is kept: 56 x 48, eight times.
src=open('cut6.py').read(); i=src.index("sheet('kouzy-trot'"); exec(src[:i])
im=P('curtains-opening'); SC=112/543; fr=[]
for j in range(4):
    for i in range(2):
        a=im[j*313+3:j*313+311,i*627+4:i*627+624]; bg=np.median(np.concatenate([a[:20].reshape(-1,3),a[-20:].reshape(-1,3)]),0); m=(np.abs(a.astype(int)-bg).max(2)<=13).astype(np.uint8)
        n,l,st,_=cv2.connectedComponentsWithStats(m,connectivity=4); k=(~np.isin(l,[q for q in range(1,n) if q in set(l[0])|set(l[-1])|set(l[:,0])|set(l[:,-1]) or st[q,4]>900])).astype(np.float32)
        w=round(56/SC); x1=round(314.5-4); y0=37; h=round(48/SC); q=a[y0:y0+h,x1-w:x1]; kk=k[y0:y0+h,x1-w:x1]; fr.append(shrink(L(q),kk,56,48,.06,.86))
save('stage',fr); z=[np.pad(np.concatenate([v*k*255+30*(1-k),(v*k*255+30*(1-k))[:,::-1]],1),2) for v,k in fr]
cv2.imwrite('preview.png',cv2.resize(np.concatenate([np.concatenate(z[q:q+4],1) for q in(0,4)]).clip(0,255).astype(np.uint8),None,fx=3,fy=3,interpolation=0))
