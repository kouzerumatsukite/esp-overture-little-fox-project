# Every picture of overture/art again, but in full colour and eight times as big: studio/full/NAME.webp, for the studio's "Full art" preview.
# The cutting scripts stay as they are. They run in a copy where light(), shrink() and save() are wrapped: every small dot carries, far behind
# the comma of its light, where it came from, however it is cropped, moved or sheared afterwards. save() then puts the big dots together.
import os, sys, shutil, subprocess, json
import cv2, numpy as np
K=8; UNIT=2.**-44
def premult(a,k,w,h):                                  # colour and cover of a piece of a sheet, w x h dots of K pixels
    k=np.asarray(k,np.float32).clip(0,1); a=np.asarray(a,np.float32)[...,:3]; W,H=w*K,h*K; down=a.shape[1]>W; m=cv2.INTER_AREA if down else cv2.INTER_CUBIC
    kk=cv2.resize(k,(W,H),interpolation=cv2.INTER_AREA if down else cv2.INTER_LINEAR); c=cv2.resize(a*k[...,None],(W,H),interpolation=m)/np.maximum(kk,.02)[...,None]
    kk=np.clip((kk-.25)*2.,0,1) if (k<.5).any() else kk; return np.dstack([c.clip(0,255),kk*255]).astype(np.uint8)
if __name__!='__main__':                               # inside one of the scripts
    seen=[]; src=[None]; extra={}; T='trace/'
    def wrap(g):
        light,shrink,save=g['light'],g['shrink'],g['save']
        def light_(a):
            if a.ndim==3: seen.append(np.array(a,np.float32)); del seen[:-6]
            return light(a)
        def shrink_(v,k,w,h,*o,**n):
            q,kk=shrink(v,k,w,h,*o,**n); a=next((s for s in reversed(seen) if s.shape[:2]==v.shape[:2]),None)
            if a is None: g_=np.asarray(v,np.float32)[...,None].clip(0,1); a=np.dstack([np.interp(g_[...,0],[0,.35,.62,.9],q) for q in((34,24,60,150),(10,70,160,214),(40,150,240,255))])   # only a grey sheet: his gold
            i=len(src); src.append(premult(a,k,w,h)); assert i<4096 and w<512 and h<128; y,x=np.mgrid[0:h,0:w]; return np.round(np.clip(q,0,.999)*1024)/1024+((i<<16)|(y<<9)|x)*UNIT,kk
        def save_(name,frames):
            save(name,frames); out=[]; codes=[]
            for n,(v,k) in enumerate(frames):
                if name in extra: out.append(extra[name][n]); continue
                v=np.asarray(v,np.float64); c=np.round((v*1024-np.floor(v*1024+1e-9))/1024/UNIT).astype(np.int64); out.append(big(c,np.asarray(k),src)); 
            np.savez_compressed(T+name,**{str(n):o for n,o in enumerate(out)})
        g['light'],g['shrink'],g['save']=light_,shrink_,save_; g['EXTRA']=lambda name,a,k,w,h: extra.setdefault(name,[]).append(premult(a,k,w,h)); g['BIG']=extra
    def big(c,k,src):
        h,w=k.shape; o=np.zeros((h*K,w*K,4),np.uint8); o[...,:3]=(20,4,22)
        for y in range(h):
            for x in range(w):
                q=int(c[y,x]); i=q>>16; b=o[y*K:y*K+K,x*K:x*K+K]
                if not i or i>=len(src): b[...,3]=round(float(min(k[y,x],1))*255); continue
                s=src[i][(q>>9&127)*K:(q>>9&127)*K+K,(q&511)*K:(q&511)*K+K]
                if k[y,x]<=0 and (s[...,3].mean()>90 or not (k[max(y-1,0):y+2,max(x-1,0):x+2]>0).any()): continue
                b[:]=s
        return o
else:
    here=os.path.dirname(os.path.abspath(__file__)); top=here+'/../..'; tmp=sys.argv[1] if len(sys.argv)>1 else '/tmp/full-art'; shutil.rmtree(tmp,ignore_errors=True)
    shutil.copytree(here,tmp+'/workshop/cut',ignore=shutil.ignore_patterns('*.png','__pycache__')); shutil.copytree(top+'/overture',tmp+'/overture'); cut=tmp+'/workshop/cut/'; os.makedirs(cut+'trace')
    def edit(f,*l):
        s=open(cut+f).read()
        for a,b in l: assert s.count(a)>=1,(f,a); s=s.replace(a,b)
        open(cut+f,'w').write(s)
    edit('cutall.py',("fox('walk',48,'kouzy-walk'","import full; full.wrap(globals())\nfox('walk',48,'kouzy-walk'"))
    edit('cut4.py',("fr.append((np.clip(v*1.15,0,1),np.clip(kk*1.4,0,1)*(kk>.18)))","fr.append((np.clip(v*1.15,0,1),np.clip(kk*1.4,0,1)*(kk>.18))); EXTRA('effects',b,m,20,20)"),("w,h=44,43; kk=","w,h=44,43; EXTRA('hider',a*1.25,k,w,h); kk="))
    edit('cut6.py',("(np.clip(v*1.3,0,1),k*","(v,k*"),("m=on(x0,y0,x1,y1); a=im[y0:y1,x0:x1].astype(np.float32); kk=","m=on(x0,y0,x1,y1); a=im[y0:y1,x0:x1].astype(np.float32); EXTRA('frame-face',a,m,46,43); kk="))
    edit('cut7.py',("def shine(a,k):","def shine(a,k):\n    return a,k\ndef unused(a,k):")); edit('cut12.py',("def silver(a,k):","def silver(a,k):\n    return a,k\ndef unused(a,k):"))   # in colour nobody has to help the clarinet
    edit('cut5.py',("V=np.zeros((CH,CW));","EX[name]=(src,sc,w);"  "V=np.zeros((CH,CW));"),("CW,CH=22,18; G={}","CW,CH=22,18; G={}; EX={}"))
    open(cut+'cut5.py','a').write('''
big=[]
for c in order:
    o=np.zeros((CH*8,CW*8,4),np.uint8)
    if c in EX:
        m,sc,w=EX[c]; w=min(w,CW-2); q=cv2.resize(m,(w*8,16*8),interpolation=cv2.INTER_AREA).clip(0,1); f=np.zeros((CH*8,CW*8),np.float32); f[8:17*8,8:8+w*8]=q; rim=cv2.GaussianBlur(cv2.dilate(f,cv2.getStructuringElement(cv2.MORPH_ELLIPSE,(15,15))),(0,0),1); yy=np.linspace(0,1,CH*8)[:,None,None]; col=(1-yy)*np.array([214,246,255])+yy*np.array([110,196,255]); o[...,:3]=col*f[...,None]+np.array([52,14,44])*(1-f[...,None]); o[...,3]=np.maximum(f,rim).clip(0,1)*255
    big.append(o)
np.savez_compressed('trace/letters',**{str(i):o for i,o in enumerate(big)})
''')
    # her own legs, where a sheet has them
    edit('kit.py',("p,a,bodies=walk('cutiedot-trot','cutiedot-trot',.93);","p,a,bodies=walk('cutiedot-trot','cutiedot-trot',.93); save('her-kouzy-trot-body',[small(*b,.93) for b in bodies]); [save('her-kouzy-'+n,twice(a,p[n],.93)) for n in('tail','halo')];"),
      ("a,p,_,drops=run('cutiedot-run-scared','cutiedot-run',.93);","a,p,her,drops=run('cutiedot-run-scared','cutiedot-run',.93); save('her-kouzy-run-legs',[small(*q,.93) for q in her]); [save('her-kouzy-run-'+n,twice(a,p[n],.93)) for n in('tail','scarf','halo')];"))
    env={**os.environ,'SHEETS':os.path.abspath(top+'/sheets'),'PYTHONDONTWRITEBYTECODE':'1','PYTHONPATH':cut}
    keep={}; load=lambda n:[v for _,v in sorted(np.load(f'{cut}trace/{n}.npz').items(),key=lambda q:int(q[0]))]
    for n in 'cutall cut2 cut3 cut4 cut5 cut6 cut7 cut8 cut9 cut10 cut11 cut12 cut13 cut14 cut15 kit'.split():
        r=subprocess.run([sys.executable,n+'.py'],cwd=cut,env=env,capture_output=True,text=True); print(n,'ok' if not r.returncode else r.stderr[-1500:]); 
        if r.returncode: sys.exit(1)
        if n=='cutall': keep={q:load(q) for q in('tiles','kouzy-faces')}
        if n=='cut2': f=load('kouzy-faces'); f[:8]=[q[9*K:48*K,5*K:47*K] for q in keep['kouzy-faces']]; np.savez_compressed(cut+'trace/kouzy-faces',**{str(i):q for i,q in enumerate(f)})
        if n=='cut8':                                  # gentle slopes, out of the straight grass
            t=load('tiles'); t[7],t[8]=keep['tiles'][7:9]; g=np.concatenate(t[:2],1)
            for down in(0,1):
                for k in range(3):
                    o=np.zeros((16*K,16*K,4),np.uint8)
                    for u in range(16*K): a=(k*16*K+u+.5)/3; s=int(round(a if down else 16*K-a)); o[s:,u]=g[:16*K-s,(k*16*K+u)%(32*K)]
                    t.append(o)
            np.savez_compressed(cut+'trace/tiles',**{str(i):q for i,q in enumerate(t)})
    out=top+'/studio/full'; os.makedirs(out,exist_ok=True); names=sorted(f[:-4] for f in os.listdir(top+'/overture/art') if f.endswith('.png')); sys.path.insert(0,top); total=0; missing=[]; sizes={}
    def hers(im):                                          # gold fur to cream, the green scarf to teal, a golden halo to cyan
        h=cv2.cvtColor(im[...,:3],cv2.COLOR_BGR2HSV); H,S,V=[h[...,i].astype(np.float32) for i in range(3)]; v=(V/255)[...,None]; o=im.astype(np.float32); fur=(H<27)&(S>60)&(V>120); green=(H>=27)&(H<75)&(S>50)
        cream=np.array([176,150,236])*(1-v)+np.array([214,236,255])*v; pale=np.clip((v-.62)/.3,0,1); cream=np.array([190,170,238])*(1-pale)+np.array([212,234,254])*pale; o[...,:3][fur]=cream[fur]; o[...,:3][green]=(np.array([176,170,20])*(v*1.5).clip(0,1.2)).clip(0,255)[green]; return o.astype(np.uint8)
    for n in('kouzy-up-tail','kouzy-up-scarf','kouzy-up-halo','kouzy-down-tail','kouzy-down-scarf','kouzy-down-halo','kouzy-slope-legs'):
        f=[hers(q) for q in load(n)]
        if 'halo' in n:
            for q in f: g=q[...,:3].max(2,keepdims=True)/255.; q[...,:3]=(np.array([250,240,90])*g).astype(np.uint8)
        np.savez_compressed(f'{cut}trace/her-{n}',**{str(i):q for i,q in enumerate(f)})
    f=load('cutiedot-asleep'); g=f[0][...,:3].astype(np.float32).max(2,keepdims=True)/255; f[0][...,:3]=np.where(g>.45,np.array([190,170,238])*(1-(g-.45)/.55)+np.array([220,240,255])*((g-.45)/.55),f[0][...,:3]); np.savez_compressed(cut+'trace/cutiedot-asleep',**{'0':f[0]})
    for n in names+sorted(f[:-4] for f in os.listdir(cut+'trace') if f.startswith('her-')):
        if n in('frame-text','curtains'): continue
        if not os.path.exists(f'{cut}trace/{n}.npz'): missing.append(n); continue
        f=load(n); im=np.concatenate(f,1); im[...,:3][im[...,3]<3]=0
        ok,b=cv2.imencode('.webp',im,[cv2.IMWRITE_WEBP_QUALITY,86]); open(f'{out}/{n}.webp','wb').write(b.tobytes()); total+=len(b); sizes[n]=(im.shape[1]//K//len(f),im.shape[0]//K,len(f),len(b))
    print(len(sizes),'pictures,',total//1024,'KB; without a drawing:',missing); json.dump(sizes,open(tmp+'/sizes.json','w'))
