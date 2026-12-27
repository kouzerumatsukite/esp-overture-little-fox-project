# Foxes in parts: one head, one tail and one halo for all pictures of a walk, and a body for each. Cut from the same sheets as before.
# Every different face is kept: heads are only shared between pictures with the same expression.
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
joints={}; steps=lambda d:[int(round(d[0]*SC)),int(np.floor(d[1]*SC*2+.5))]          # whole dots across, half dots down
def walk(sheet,name,hi):
    C=load(sheet); a0,k0=C[REF]; heads=[find(a,a0[95:300,170:395],170,95) for a,k in C]; tails=[find(a,a0[180:300,35:120],35,180) for a,k in C]
    joints[name]={'head':[steps(h) for h in heads],'tail':[steps(t) for t in tails]}
    return split(a0,k0,(0,0),(0,0)),a0,[(a,split(a,k,h,t)['body']) for (a,k),h,t in zip(C,heads,tails)]
p,a,bodies=walk('kouzy-trot','kouzy-trot',1.04)
for n in('head','tail','halo'): save('kouzy-'+n,twice(a,p[n],1.04))
kb=[small(*b,1.04) for b in bodies]; save('kouzy-trot-body',kb)
p,a,bodies=walk('cutiedot-trot','cutiedot-trot',.93); save('cutiedot-head',twice(a,p['head'],.93))
# She trots exactly like him, so his parts are hers in other shades: for each of his 16, the one that fits her best
cb=[small(*b,.93) for b in bodies]; n4=lambda q:np.round(np.clip(q,0,1)*15).astype(int); v,k,w,l=[np.concatenate([n4(f[q]).ravel() for f in s]) for s,q in((kb,0),(kb,1),(cb,0),(cb,1))]
m=(k>7)&(l>7); joints['cutiedot-shades']=[int(round(np.median(w[m&(v==q)]))) if (m&(v==q)).any() else 15 for q in range(16)]; print(joints); del joints['cutiedot-trot']
# ---- The runs: three sheets, one set of legs. In these the pieces are separate islands of colour: every dot goes to the nearest one.
def islands(a,k,knife=None):                            # knife: a line where two pieces touch
    c=(a.max(2)>62).astype(np.uint8)
    if knife: cv2.line(c,*knife,0,5)
    c=c>0; g=(a[...,1]>a[...,2]+4)&(a[...,1]>a[...,0]-14)&(yy>150)&(a[...,1]<215); g=cv2.morphologyEx((g&c).astype(np.uint8),cv2.MORPH_OPEN,np.ones((3,3),np.uint8))>0
    n,l,st,ce=cv2.connectedComponentsWithStats(((c&~g)).astype(np.uint8),connectivity=4); rest=[q for q in range(1,n) if st[q,4]>60]; face=max(rest,key=lambda q:st[q,4] if ce[q][0]>220 and ce[q][1]>120 else 0); hx,hy,hw,hh=st[face,:4]
    g=g&~((xx>hx+hw*.4)&(yy<hy+hh*.8))                    # her eyes are as teal as her scarf
    who={'halo':[],'head':[face],'tail':[],'legs':[],'drops':[]}; tail=max(rest,key=lambda q:st[q,4] if ce[q][0]<130 and ce[q][1]<260 else 0); who['tail'].append(tail)
    for q in rest:
        if q in(face,tail): continue
        x,y=ce[q]; inside=st[q,0]>=hx-6 and st[q,0]+st[q,2]<=hx+hw+6 and st[q,1]>=hy-40 and st[q,1]+st[q,3]<=hy+hh+2
        if y<hy+6: who['halo'].append(q)
        elif a[l==q].min()>205 and st[q,4]<700 or (st[q,0]>hx+hw-14 and y<hy+hh+8 and st[q,4]<400 and y<285 and a[l==q][:,0].mean()>150): who['drops'].append(q)       # sweat
        elif inside: who['head'].append(q)
        elif x<140 and y<st[tail,1]+st[tail,3]: who['tail'].append(q)
        else: who['legs'].append(q)
    wet=((a.min(2)>222)&(yy>hy+hh*.45)).astype(np.uint8); n2,l2,s2,_=cv2.connectedComponentsWithStats(wet)          # drops on his cheek touch the face
    m={n_:np.isin(l,q) for n_,q in who.items()}; tear=np.isin(l2,[q for q in range(1,n2) if s2[q,4]>110]); m['drops']|=tear; m['head']&=~tear; m['scarf']=g&(xx<330); names=list(m); d=np.stack([cv2.distanceTransform((~m[n_]).astype(np.uint8),cv2.DIST_L2,5) if m[n_].any() else np.full(k.shape,1e9) for n_ in names]); near=d.argmin(0); ok=d.min(0)<16; d=np.where(np.isfinite(d),d,1e9)
    def solid(q):                                       # without specks
        n,l,st,_=cv2.connectedComponentsWithStats((q>0).astype(np.uint8)); return np.isin(l,[i for i in range(1,n) if st[i,4]>200])*q
    out={n_:((near==q)&ok)*k for q,n_ in enumerate(names)}; out['head']=solid(out['head']); return out
RUN=3
def run(sheet,name,hi):
    C=load(sheet); parts=[islands(a,k) for a,k in C]; a0=C[RUN][0]; j={}
    for n,(x0,y0,x1,y1) in (('head',(225,150,385,280)),('tail',(35,165,105,270)),('halo',(230,50,340,115)),('scarf',(130,215,200,270))): j[n]=[steps(find(a,a0[y0:y1,x0:x1],x0,y0)) for a,k in C]
    joints[name]=j; return a0,parts[RUN],[(a,p['legs']) for (a,k),p in zip(C,parts)],[(a,p['drops']) for (a,k),p in zip(C,parts)]
a,p,legs,_=run('kouzy-run-happy','kouzy-run',1.04)
for n in('head','tail','scarf','halo'): save('kouzy-run-'+n,twice(a,p[n],1.04))
save('kouzy-run-legs',[small(*q,1.04) for q in legs])
a,p,_,drops=run('kouzy-run-scared','kouzy-flee',1.04); save('kouzy-flee-drops',[small(*q,1.04) for q in drops]); save('kouzy-flee-head',twice(a,p['head'],1.04)); save('kouzy-flee-halo',twice(a,p['halo'],1.04))
a,p,_,drops=run('cutiedot-run-scared','cutiedot-run',.93); save('cutiedot-run-drops',[small(*q,.93) for q in drops]); save('cutiedot-run-head',twice(a,p['head'],.93))
# ---- The slopes: four pictures up, four down. All eight faces are different, so all eight heads stay. The purple line goes away first.
im=P('kouzy-slopes'); c=im.astype(int); b,g,r=c[...,0],c[...,1],c[...,2]
line=((b>r-10)&(r>42)&(g<r-14)).astype(np.uint8); line=cv2.dilate(line,np.ones((3,3),np.uint8))&((c.max(2)<175)&(b>r-22)).astype(np.uint8); im[line>0]=np.median(im[20:60,20:60].reshape(-1,3),0)
S=[tuple(q[:CH,:CW] for q in cell(im,X[i][0],Y[j][0],X[i][1],Y[j][1],holes=700)) for j in(0,1) for i in range(4)]; knives={0:((148,320),(170,294)),1:((146,308),(168,282)),2:((150,304),(172,284))}; I=[islands(a,k,knives.get(i)) for i,(a,k) in enumerate(S)]
save('kouzy-slope-heads',[small(a,p['head'],1.04) for (a,k),p in zip(S,I)]); save('kouzy-slope-legs',[small(a,p['legs'],1.04) for (a,k),p in zip(S,I)])
def box(m): ys,xs=np.where(m>0); return xs.min(),ys.min(),xs.max()+1,ys.max()+1
flat=load('cutiedot-trot'); fa,fk=flat[REF]; fh=split(fa,fk,(0,0),(0,0))['head']; fx0,fy0,fx1,fy1=box(fh)
for way,at,turn in(('up',0,12),('down',4,-13)):
    a0,p0=S[at][0],I[at]; j={}
    for n in('tail','scarf','halo','head'):
        x0,y0,x1,y1=box(p0[n]); piece=a0[y0:y1,x0:x1]; j[n]=[steps(find(a,piece,x0,y0)) for a,k in S[at:at+4]]
        if n!='head': save(f'kouzy-{way}-{n}',twice(a0,p0[n],1.04))
    j['scarf']=j['head']; joints['kouzy-'+way]=j;       # the scarf is around his neck x0,y0,x1,y1=box(p0['head'])
    # CutieDot has no slopes yet. Her level head is turned at full size, where nothing is lost, and put where his is.
    M=cv2.getRotationMatrix2D(((fx0+fx1)/2,(fy0+fy1)/2),turn,1.); M[:,2]+=[(x0+x1-fx0-fx1)/2,(y0+y1-fy0-fy1)/2]
    save(f'cutiedot-{way}-head',twice(cv2.warpAffine(fa,M,(CW,CH),flags=cv2.INTER_AREA,borderValue=(22,4,20)),cv2.warpAffine(fh.astype(np.float32),M,(CW,CH)),.93))
json.dump(joints,open('../../overture/joints.json','w'))
