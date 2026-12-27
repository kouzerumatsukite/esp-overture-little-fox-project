# Tiles, things, backdrops and poses for the studio, in colour, cut out of the sheets. A dot of the demo is 3 dots here, so a tile is 48 x 48.
import base64,io,json,os
import cv2,numpy as np
from PIL import Image
here=os.path.dirname(os.path.abspath(__file__)); S=lambda n:cv2.imread(f'{here}/../sheets/{n}.png'); K,T=3,48; out=[]
def bgof(a): e=np.concatenate([a[:3].reshape(-1,3),a[-3:].reshape(-1,3),a[:,:3].reshape(-1,3),a[:,-3:].reshape(-1,3)]); return np.median(e,0)
def away(a,tol=15,holes=350):                           # background: like the edge, and connected to it, or a hole big enough to see through
    m=(np.abs(a.astype(int)-bgof(a)).max(2)<=tol).astype(np.uint8); n,l,st,_=cv2.connectedComponentsWithStats(m,connectivity=4); edge=set(np.unique(np.concatenate([l[0],l[-1],l[:,0],l[:,-1]]))); gone=[q for q in range(1,n) if q in edge or st[q,4]>holes]; return (~np.isin(l,gone)).astype(np.float32)
def shrink(a,k,w,h):                                    # smaller, without a dark rim
    k3=k[...,None]; c=cv2.resize(a.astype(np.float32)*k3,(w,h),interpolation=cv2.INTER_AREA); q=cv2.resize(k,(w,h),interpolation=cv2.INTER_AREA); return np.dstack([(c/np.maximum(q[...,None],1e-3)).clip(0,255),(q>.45)*255]).astype(np.uint8)
def add(id,group,name,p,**o):                           # p: BGRA
    ys,xs=np.where(p[...,3]>0); p=p.copy(); p[p[...,3]==0]=0
    if not o.pop('whole',False): p=p[ys.min():ys.max()+1,xs.min():xs.max()+1]
    im=Image.fromarray(p[...,[2,1,0,3]].copy(),'RGBA').quantize(64 if p.shape[1]<400 else 40,method=Image.Quantize.FASTOCTREE); f=io.BytesIO(); im.save(f,'PNG',optimize=True); out.append({'id':id,'group':group,'name':name,'png':base64.b64encode(f.getvalue()).decode(),**o})
# ---- Ground: `top` is how high the ground is at the left and right edge of the tile, 0 = full. `letter` is its letter in world.txt ----
D=S('forest-tiles-day'); full=np.ones((T,T),np.float32)
def ground(x0,y0,x1,y1): return cv2.resize(D[round(y0):round(y1),round(x0):round(x1)],(T,T),interpolation=cv2.INTER_AREA)
opaque=lambda a:np.dstack([a,np.full(a.shape[:2],255,np.uint8)]).astype(np.uint8)
grass=[ground(X+k*85.3,98,X+(k+1)*85.3,183) for X in(317,612) for k in range(3)]; earth=[ground(24+k*84.4,268+r*78,24+(k+1)*84.4,346+r*78) for r in(0,1) for k in range(3)]; stone=[ground(320+k*84,268+r*78,320+(k+1)*84,346+r*78) for r in(0,1) for k in range(3)]; roots=[ground(614+k*84,266+r*78,614+(k+1)*84,344+r*78) for r in(0,1) for k in range(3)]
for i,g in enumerate(grass): add(f'grass-{i+1}','Ground',f'Grass {i+1}',opaque(g),whole=True,top=[0,0],letter='G')
for i,g in enumerate(earth): add(f'earth-{i+1}','Ground',f'Earth {i+1}',opaque(g),whole=True,top=[0,0],letter='#')
for i,g in enumerate(stone):
    if i<3: q=g.copy(); m=grass[i].astype(int); green=(m[...,1]>m[...,2]*1.04)&(m[...,1]>m[...,0]*1.1); green[30:]=False; q[green]=grass[i][green]; add(f'stonegrass-{i+1}','Ground',f'Mossy stone {i+1}',opaque(q),whole=True,top=[0,0],letter='S')
for i,g in enumerate(stone): add(f'stone-{i+1}','Ground',f'Stone {i+1}',opaque(g),whole=True,top=[0,0],letter='s')
for i,g in enumerate(roots): add(f'roots-{i+1}','Ground',f'Roots {i+1}',opaque(g),whole=True,top=[0,0],letter='#')
def hill(x0,x1,down):                                   # three tiles long, one high, and the row below it
    a=D[30:211,x0:x1].copy(); h,w=a.shape[:2]; big=np.zeros((T*2+34,T*3,3),np.uint8); s=T/98.; r=cv2.resize(a,(T*3,round(h*s)),interpolation=cv2.INTER_AREA); under=np.concatenate([np.concatenate(earth[:3],1),np.concatenate(earth[3:],1),np.concatenate(earth[:3],1)]); y0=round((52-30)*s); rows=np.concatenate([r,under[:T*3-len(r)+y0]])[y0:y0+2*T]; k=np.ones(rows.shape[:2],np.uint8)
    for x in range(T*3):
        f=(x+.5)/(T*3); k[:round(T*(f if down else 1-f)),x]=0
    return rows,k
for way,x0,x1,down,names in(('up',907,1165,0,'123'),('down',1202,1460,1,'456')):
    r,k=hill(x0,x1,down)
    for i in range(3):
        f=[i/3,(i+1)/3] if down else [1-i/3,1-(i+1)/3]; p=np.dstack([r[:T,i*T:i*T+T],k[:T,i*T:i*T+T]*255]); add(f'hill-{way}-{i+1}','Ground',f'Gently {way} {i+1}',p.astype(np.uint8),whole=True,top=[round(v,3) for v in f],letter=names[i])
        add(f'hill-{way}-base-{i+1}','Ground',f'Under gently {way} {i+1}',opaque(r[T:,i*T:i*T+T]),whole=True,top=[0,0],letter='#')
for n,c,down in(('steep-up','/',0),('steep-down','\\',1)):
    p=np.zeros((T,T,4),np.uint8)
    for x in range(T): t=x if down else T-1-x; p[t:,x,:3]=grass[1][:T-t,x]; p[t:,x,3]=255
    add(n,'Ground','Steep '+n[6:],p,whole=True,top=[0,1] if down else [1,0],letter=c)
# ---- Things: they stand in a tile and may be much bigger than it ----
def thing(id,name,sheet,box,w,h,letter=None,group='Things',**o):
    x0,y0,x1,y1=box; a=sheet[y0:y1,x0:x1]; k=away(a); ys,xs=np.where(k>0); a,k=a[ys.min():ys.max()+1,xs.min():xs.max()+1],k[ys.min():ys.max()+1,xs.min():xs.max()+1]; add(id,group,name,shrink(a,k,w*K,h*K),**({'letter':letter} if letter else {}),**o)
KO,PA=S('early-kouzy-colour'),S('early-pale-fox-colour'); wh=lambda b:(b[0]-4,b[1]-4,b[0]+b[2]+4,b[1]+b[3]+4)
for id,name,sh,b,w,h,c in(('tree','Round tree',KO,(1173,654,153,141),46,43,'T'),('cherry','Cherry tree',KO,(1353,651,152,143),46,43,'c'),('oak','Oak',PA,(685,706,122,142),40,46,'O'),('pine','Pine',PA,(913,703,105,149),36,50,'P'),('bush','Bush',KO,(492,723,116,72),26,16,'b'),('fern','Fern',PA,(777,839,107,61),24,14,'n'),('flower','Flowers',KO,(1025,711,108,83),22,17,'f'),('lily','Lily',PA,(444,787,62,74),13,16,'l'),('mushroom','Mushroom',PA,(527,803,60,56),13,12,'m'),('rock','Rocks',KO,(362,730,109,65),24,14,'r'),('sign','Sign',KO,(775,711,81,84),24,25,'!'),('fence','Fence',KO,(632,734,127,61),30,15,'x')): thing(id,name,sh,wh(b),w,h,c)
for id,name,b,w,h,c in(('twisted','Twisted tree',(608,452,874,672),44,37,'Y'),('boulder','Mossy boulder',(1494,280,1758,414),34,17,'R'),('bough','Fallen bough',(1494,490,1758,662),40,26,'B'),('reeds','Reeds',(620,700,860,860),28,19,'g'),('fireflies','Bush with fireflies',(1204,704,1462,860),34,21,'F'),('mushrooms','Big mushrooms',(936,734,1140,858),28,17,'M'),('log','Log',(898,272,1176,408),38,19,'L'),('stump','Stump',(1200,284,1466,410),30,16,'u'),('big-oak','Big oak',(14,450,286,672),48,40,None),('big-pine','Green pine',(330,450,560,672),40,42,None),('trunk','Old trunk',(896,450,1176,668),50,40,None),('mossy-stump','Mossy stump',(1226,540,1436,668),30,18,None),('big-fern','Big fern',(18,706,284,862),40,24,None),('big-flowers','Big flowers',(332,706,570,862),36,24,None),('boulders','Two boulders',(1494,718,1758,858),36,20,None),('cliff-left','Cliff, left end',(20,12,281,214),48,38,None),('cliff-right','Cliff, right end',(1493,12,1750,214),48,38,None)): thing(id,name,D,b,w,h,c)
N=S('forest-near-dark')
for i,(n,name) in enumerate((('trunk','Dark trunk'),('arch','Dark arched tree'),('vines','Dark vines'),('fern','Dark ferns'),('canopy','Dark canopy'),('bush','Dark bush'),('log','Dark hollow log'),('cattails','Dark cattails'))): x0,x1=((8,444),(454,890),(900,1332),(1341,1766))[i%4]; y0,y1=((10,438),(450,878))[i//4]; thing('near-'+n,name,N,(x0,y0,x1,y1),64,62,None,'Close and dark')
# ---- The sky ----
Y=S('sun-moon-sky'); gx=((12,260),(266,513),(519,766),(773,1019),(1026,1272),(1279,1525)); gy=((14,259),(266,509),(516,745),(752,1001))
for i,n in enumerate('New moon,Half moon,Waxing moon,Full moon,Waning moon,Old moon,Little cloud,Cloud,Big cloud,Streaks,Dark cloud,Wisp,Star,Blue star,Red star,Constellation,Comet,Night moon,Sun,Sunset,Eclipse,Moon in clouds,Ringed planet,Aurora'.split(',')):
    x0,x1=gx[i%6]; y0,y1=gy[i//6]; a=Y[y0+3:y1-3,x0+3:x1-3]; k=away(a,20,1e9); ys,xs=np.where(k>0); s=30*K/max(x1-x0,y1-y0); thing('sky-'+n.lower().replace(' ','-'),n,Y,(x0+3,y0+3,x1-3,y1-3),max(1,round((xs.max()-xs.min()+1)*s/K)),max(1,round((ys.max()-ys.min()+1)*s/K)),None,'Sky')
# ---- Backdrops: they repeat to the left and right ----
L=S('forest-layers')
for id,name,y0,y1,h in(('wood-far','Far forest',72,139,13),('wood-mid','Forest behind',176,296,23),('wood-trees','Forest trees',312,488,33),('wood-floor','Forest floor',513,624,21),('wood-gate','Old trees',641,881,46)):
    a=L[y0:y1,5:1769]; b=np.median(L[20:50,300:1400].reshape(-1,3),0); m=(np.abs(a.astype(int)-b).max(2)<=14).astype(np.uint8); n,l,st,_=cv2.connectedComponentsWithStats(m,connectivity=4); k=(~np.isin(l,[q for q in range(1,n) if st[q,4]>300])).astype(np.float32); add(id,'Backdrops',name,shrink(a,k,336*K,h*K),whole=True)
# ---- Poses: whole foxes for scenes ----
for who,W,names in(('kouzy','Kouzy','calm,laughing,surprised,smug,scared,angry,curious,crying,excited,shy,sleepy,jumping'),('cutiedot','CutieDot','waving,laughing,surprised,loving,curious,worried,winking,determined,starry,shy,sleepy,jumping')):
    P=S(who+'-poses'); h,w=P.shape[:2]
    for i,n in enumerate(names.split(',')):
        cw,ch=w/4,h/3; x0,y0=round(i%4*cw)+9,round(i//4*ch)+9; x1,y1=round((i%4+1)*cw)-9,round((i//4+1)*ch)-9; a=P[y0:y1,x0:x1]; k=away(a,15,500); ys,xs=np.where(k>0); s=46/cw; thing(f'{who}-pose-{n}',f'{W}, {n}',P,(x0,y0,x1,y1),round((xs.max()-xs.min()+1)*s),round((ys.max()-ys.min()+1)*s),None,'Poses')
open(here+'/tiles-data.js','w').write('// Written by make-tiles.py: tiles, things, sky, backdrops and poses.\nwindow.STUDIO_TILES='+json.dumps(out,separators=(',',':'))+';\nwindow.STUDIO_WORLD='+json.dumps(open(here+'/../overture/world.txt').read())+';\n'); print(len(out),os.path.getsize(here+'/tiles-data.js')//1024,'KB')
# a sheet to look at
W_=1500; rows=[];r=[];x=0
for o in out:
    p=cv2.imdecode(np.frombuffer(base64.b64decode(o['png']),np.uint8),-1); p=p if p.shape[2]==4 else np.dstack([p,np.full(p.shape[:2],255,np.uint8)]); a=p[...,3:]/255.; q=(p[...,:3]*a+70*(1-a)).astype(np.uint8)
    if x+q.shape[1]+6>W_: rows.append(r); r=[]; x=0
    r.append((x,q)); x+=q.shape[1]+6
rows.append(r); o=[]
for r in rows: h=max(q.shape[0] for _,q in r); c=np.full((h+6,W_,3),70,np.uint8); [c.__setitem__((slice(h-q.shape[0],h),slice(x,x+q.shape[1])),q) for x,q in r]; o.append(c)
if os.environ.get('LOOK'): cv2.imwrite(os.environ['LOOK'],np.concatenate(o))
