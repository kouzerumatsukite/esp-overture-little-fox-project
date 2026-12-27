# Foxes in parts: one head, one tail and one halo for all pictures of a walk, and a body for each. Cut from the same sheets as before.
# Head, tail and halo are cut twice, the second time half a small dot lower, so that they can move by half dots.
# Writes art/kouzy-{head,tail,halo,trot-body}.png, art/cutiedot-head.png and ../../overture/joints.json
import json
src=open('cut6.py').read(); exec(src[:src.index("sheet('kouzy-trot'")])
SC=48/440; REF=1; CW,CH=434,432                         # small dots per dot of the sheet, the picture that gives its head, size of a cell
def load(n): im=P(n); return [tuple(q[:CH,:CW] for q in cell(im,X[i][0],Y[j][0],X[i][1],Y[j][1],holes=700)) for j in(0,1) for i in range(4)]
def small(a,k,hi):
    v,kk=shrink(L(a),k.astype(np.float32),round(CW*SC),round(CH*SC),.1,hi); return v,kk
yy,xx=np.mgrid[0:CH,0:CW]
def scarf(a): g=a[...,1]>a[...,2]+4 if (a[:92,:,1]<=a[:92,:,2]+18).mean()>.99 else (a[...,1]>a[...,2]+18)&(yy>250); g=g&(a[...,1]>a[...,0]-12); return cv2.morphologyEx(g.astype(np.uint8),cv2.MORPH_CLOSE,np.ones((9,9),np.uint8))>0
def split(a,k,h,t):                                     # h, t: where head and tail are, against the picture REF
    x,y,tx,ty=xx-h[0],yy-h[1],xx-t[0],yy-t[1]; g=scarf(a); halo=(y<92)&(x>205)&(x<350)&~((x<232)&(y>88))&~((x>330)&(y>84))
    head=~halo&(x>163)&(y<np.where(x<232,276,284))&~g; tail=((tx<150)&(ty<np.where(tx<100,330,300))|(tx<168)&(ty<258))&~g&~head&~halo&(xx<165)
    return {'halo':halo*k,'head':head*k,'tail':tail*k,'body':(~halo&~head&~tail&(y>240))*k}
def find(c,t,x,y): p=cv2.minMaxLoc(cv2.matchTemplate(c.astype(np.uint8),t.astype(np.uint8),cv2.TM_SQDIFF))[2]; return p[0]-x,p[1]-y
def twice(a,k,hi):
    M=np.float32([[1,0,0],[0,1,.5/SC]]); return [small(a,k,hi),small(cv2.warpAffine(a,M,(CW,CH),borderValue=(22,4,20)),cv2.warpAffine(k.astype(np.float32),M,(CW,CH)),hi)]
joints={}
def walk(sheet,name,hi):
    C=load(sheet); a0,k0=C[REF]; heads=[find(a,a0[95:300,170:395],170,95) for a,k in C]; tails=[find(a,a0[180:300,35:120],35,180) for a,k in C]
    steps=lambda d:[int(round(d[0]*SC)),int(np.floor(d[1]*SC*2+.5))]          # whole dots across, half dots down
    joints[name]={'head':[steps(h) for h in heads],'tail':[steps(t) for t in tails]}
    return split(a0,k0,(0,0),(0,0)),a0,[(a,split(a,k,h,t)['body']) for (a,k),h,t in zip(C,heads,tails)]
p,a,bodies=walk('kouzy-trot','kouzy-trot',1.04)
for n in('head','tail','halo'): save('kouzy-'+n,twice(a,p[n],1.04))
kb=[small(*b,1.04) for b in bodies]; save('kouzy-trot-body',kb)
p,a,bodies=walk('cutiedot-trot','cutiedot-trot',.93); save('cutiedot-head',twice(a,p['head'],.93))
# She trots exactly like him, so his parts are hers in other shades: for each of his 16, the one that fits her best
cb=[small(*b,.93) for b in bodies]; n4=lambda q:np.round(np.clip(q,0,1)*15).astype(int); v,k,w,l=[np.concatenate([n4(f[q]).ravel() for f in s]) for s,q in((kb,0),(kb,1),(cb,0),(cb,1))]
m=(k>7)&(l>7); joints['cutiedot-shades']=[int(round(np.median(w[m&(v==q)]))) if (m&(v==q)).any() else 15 for q in range(16)]; print(joints); del joints['cutiedot-trot']
json.dump(joints,open('../../overture/joints.json','w'))
