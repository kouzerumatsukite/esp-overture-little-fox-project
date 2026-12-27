# Fills the rig studio: cuts the parts out of the sheets in full colour, and writes them with some rigs to start from into parts.js.
import base64,io,json,os,sys
from PIL import Image
here=os.path.dirname(os.path.abspath(__file__)); os.chdir(here+'/../workshop/cut'); sys.dont_write_bytecode=True
KIT=open('kit.py').read(); exec(KIT[:KIT.index("p,a,bodies=walk('kouzy-trot'")]); exec(KIT[KIT.index('# ---- The runs'):KIT.index('RUN=3')])
parts=[]; rigs=[]
def add(id,who,name,a,mask,joint):                      # joint: the point it turns around, in the cell of the sheet
    ys,xs=np.where(mask>0)
    if not len(xs): return None
    x0,y0,x1,y1=[int(v) for v in(xs.min(),ys.min(),xs.max()+1,ys.max()+1)]; m=mask[y0:y1,x0:x1]>0; rgb=a[y0:y1,x0:x1,::-1].clip(0,255).astype(np.uint8)
    im=Image.fromarray(np.dstack([rgb*m[...,None],(m*255).astype(np.uint8)]),'RGBA').quantize(48,method=Image.Quantize.FASTOCTREE); f=io.BytesIO(); im.save(f,'PNG',optimize=True)
    parts.append({'id':id,'who':who,'name':name,'w':x1-x0,'h':y1-y0,'pv':[round(float(joint[0]-x0),1),round(float(joint[1]-y0),1)],'png':base64.b64encode(f.getvalue()).decode()}); return id
def at(x,y,**o): return {'x':round(float(x),1),'y':round(float(y),1),'r':0,'sx':1,'sy':1,'o':1,**o}
ROOT=(217,300)                                          # the body turns around this point, everything else hangs on the body
def rig(name,layers,frames,fps=10): rigs.append({'name':name,'fps':fps,'loop':True,'layers':layers,'frames':frames})
L4=[{'id':'tail','name':'Tail','parent':'body'},{'id':'body','name':'Body','parent':None},{'id':'head','name':'Head','parent':'body'},{'id':'halo','name':'Halo','parent':'head'}]
L5=L4[:2]+[{'id':'scarf','name':'Scarf','parent':'body'}]+L4[2:]
def rel(p,q): return p[0]-q[0],p[1]-q[1]
# ---- Trots ----
NECK,TAIL,HALO=(262,262),(152,262),(283,70)
for who,sheet in(('kouzy','kouzy-trot'),('cutiedot','cutiedot-trot')):
    C=load(sheet); a0,k0=C[REF]; heads=[find(a,a0[95:300,170:395],170,95) for a,k in C]; tails=[find(a,a0[180:300,35:120],35,180) for a,k in C]; p=split(a0,k0,(0,0),(0,0)); tip=(xx>=98)&(xx<130)&(yy>=298)&(yy<316)&~scarf(a0); p['tail']=np.where(tip,k0,p['tail']); W='Kouzy' if who=='kouzy' else 'CutieDot'
    add(who+'-head',W,'Head, happy',a0,p['head'],NECK); add(who+'-tail',W,'Tail',a0,p['tail'],TAIL); add(who+'-halo',W,'Halo',a0,p['halo'],HALO); fr=[]
    for i,((a,k),h,t) in enumerate(zip(C,heads,tails)):
        body=split(a,k,h,t)['body']; n,l,st,ce=cv2.connectedComponentsWithStats(((a.max(2)>62)&(body>0)&~scarf(a)).astype(np.uint8),connectivity=4)      # crumbs of the tail go away
        crumbs=np.isin(l,[q for q in range(1,n) if st[q,4]<700 and ce[q][0]<190 and ce[q][1]<325]); crumbs|=(xx-t[0]<168)&(yy-t[1]<np.where(xx-t[0]<130,318,301))&(a.max(2)>62)&~scarf(a)&(body>0); near=cv2.dilate(crumbs.astype(np.uint8),np.ones((9,9)))>0; body=np.where(crumbs|(near&(a.max(2)<=62)),0,body)
        n,l,st,ce=cv2.connectedComponentsWithStats((body>0).astype(np.uint8),connectivity=4); body=np.where(np.isin(l,[q for q in range(1,n) if st[q,4]>250]),body,0)
        add(f'{who}-trot-{i+1}',W,f'Trot body {i+1}',a,body,ROOT); hp=(NECK[0]+h[0],NECK[1]+h[1])
        fr.append({'body':at(*ROOT,img=f'{who}-trot-{i+1}'),'tail':at(*rel((TAIL[0]+t[0],TAIL[1]+t[1]),ROOT),img=who+'-tail'),'head':at(*rel(hp,ROOT),img=who+'-head'),'halo':at(*rel(HALO,NECK),img=who+'-halo')})
    rig(W+' trots',L4,fr)
    if who=='kouzy': first=fr
# ---- Runs ----
RT,RN,RH,RS=(150,262),(262,268),(286,82),(262,282)
def tidy(a,m,scarf_):                                   # no drops of sweat among the legs, and no eye in the scarf
    n,l,st,ce=cv2.connectedComponentsWithStats((m>0).astype(np.uint8),connectivity=4); teal=lambda q:a[l==q][:,0].mean()>a[l==q][:,2].mean()+30
    return np.where(np.isin(l,[q for q in range(1,n) if st[q,4]>40 and not(teal(q) and (not scarf_ or ce[q][0]>255 and ce[q][1]<245))]),m,0)
def cut(sheet):
    C=load(sheet); I_=[islands(a,k) for a,k in C]
    for (a,k),q in zip(C,I_): q['legs']=tidy(a,q['legs'],False); q['scarf']=tidy(a,q['scarf'],True)
    return C,I_
for who,W,sheet,face,label in(('kouzy','Kouzy','kouzy-run-happy','happy','runs'),('kouzy','Kouzy','kouzy-run-scared','scared','runs away'),('cutiedot','CutieDot','cutiedot-run-scared','scared','runs away')):
    C,P_=cut(sheet); a0=C[3][0]; p=P_[3]; f={n:[find(a,a0[y0:y1,x0:x1],x0,y0) for a,k in C] for n,(x0,y0,x1,y1) in(('head',(225,150,385,280)),('tail',(35,165,105,270)),('halo',(230,50,340,115)),('scarf',(130,215,200,270)))}
    add(f'{who}-run-head-{face}',W,f'Running head, {face}',a0,p['head'],RN); add(f'{who}-run-halo-{face}',W,f'Running halo, {face}',a0,p['halo'],RH); new=face=='happy' or who=='cutiedot'
    if new:
        add(who+'-run-tail',W,'Running tail',a0,p['tail'],RT); add(who+'-run-scarf',W,'Flying scarf',a0,p['scarf'],RS)
        for i,((a,k),q) in enumerate(zip(C,P_)): add(f'{who}-run-{i+1}',W,f'Run legs {i+1}',a,q['legs'],ROOT)
    m=lambda P,d:(P[0]+d[0],P[1]+d[1]); fr=[]
    for i in range(8): h=m(RN,f['head'][i]); fr.append({'body':at(*ROOT,img=f'{who}-run-{i+1}'),'tail':at(*rel(m(RT,f['tail'][i]),ROOT),img=who+'-run-tail'),'scarf':at(*rel(m(RS,f['scarf'][i]),ROOT),img=who+'-run-scarf'),'head':at(*rel(h,ROOT),img=f'{who}-run-head-{face}'),'halo':at(*rel(m(RH,f['halo'][i]),h),img=f'{who}-run-halo-{face}')})
    rig(f'{W} {label}',L5,fr,14)
# ---- Slopes, with all their faces ----
u=KIT[KIT.index("im=P('kouzy-slopes')"):KIT.index("save('kouzy-slope-heads'")]; exec(u)
for way,o,N_,T_ in(('up',0,(262,250),(150,250)),('down',4,(262,250),(110,195))):
    a0,p=S[o][0],I[o]; bx=lambda m:(lambda ys,xs:(xs.min(),ys.min(),xs.max()+1,ys.max()+1))(*np.where(m>0)); off={}
    for n in('head','tail','halo'): x0,y0,x1,y1=bx(p[n]); off[n]=[find(a,a0[y0:y1,x0:x1],x0,y0) for a,k in S[o:o+4]]
    hb=bx(p['halo']); H_=((hb[0]+hb[2])/2,(hb[1]+hb[3])/2); add(f'kouzy-{way}-tail','Kouzy',f'Tail, {way}hill',a0,p['tail'],T_); add(f'kouzy-{way}-halo','Kouzy',f'Halo, {way}hill',a0,p['halo'],H_); add(f'kouzy-{way}-scarf','Kouzy',f'Scarf, {way}hill',a0,p['scarf'],N_); fr=[]
    for i in range(4):
        a,q=S[o+i][0],I[o+i]; m=lambda P,d:(P[0]+d[0],P[1]+d[1]); h=m(N_,off['head'][i]); add(f'kouzy-{way}-head-{i+1}','Kouzy',f'Head, {way}hill {i+1}',a,q['head'],h); add(f'kouzy-{way}-{i+1}','Kouzy',f'Legs, {way}hill {i+1}',a,q['legs'],ROOT)
        fr.append({'body':at(*ROOT,img=f'kouzy-{way}-{i+1}'),'tail':at(*rel(m(T_,off['tail'][i]),ROOT),img=f'kouzy-{way}-tail'),'scarf':at(*rel(h,ROOT),img=f'kouzy-{way}-scarf'),'head':at(*rel(h,ROOT),img=f'kouzy-{way}-head-{i+1}'),'halo':at(*rel(m(H_,off['halo'][i]),h),img=f'kouzy-{way}-halo')})
    rig(f'Kouzy walks {way}hill',L5,fr,7)
# ---- To play with: two pictures, and everything between them is calculated ----
A_=json.loads(json.dumps(first[1])); B_=json.loads(json.dumps(first[1])); A_['tail']['r']=-14; B_['tail']['r']=16; A_['head']['r']=-5; B_['head']['r']=7; B_['head']['y']+=5; A_['halo']['r']=6; B_['halo']['r']=-8; A_['halo']['y']-=4
rigs.insert(0,{'name':'Kouzy wags and nods','fps':12,'loop':True,'layers':L4,'frames':[{'p':A_,'tween':5},{'p':B_,'tween':5}]})
for r_ in rigs: r_['frames']=[f if 'p' in f else {'p':f,'tween':0} for f in r_['frames']]
open(here+'/parts.js','w').write('// Written by make-parts.py. The parts of the foxes, and rigs to start from.\nwindow.RIG_PARTS='+json.dumps(parts,separators=(',',':'))+';\nwindow.RIG_STARTS='+json.dumps(rigs,separators=(',',':'))+';\n')
print(len(parts),'parts',os.path.getsize(here+'/parts.js')//1024,'KB',[r_['name'] for r_ in rigs])
