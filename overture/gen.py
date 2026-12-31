#!/usr/bin/env python3
# Turns art/ and world.txt into C. Every picture is a PNG in art/ (grey and transparent; frames stand side by side).
# If one of PLACEHOLDERS has no PNG there, it gets a blank box with its name on it: draw art/NAME.png and it is in the demo.
# First it makes the content (pictures, parts, joints, the world, the beats) as plain numbers and bytes, then the C from that.
# OUT/movie/art.json is the same content for studio/export-movie.mjs, which packs a movie (.espmovie) without any C.
import cv2, json, math, os, re, sys
import numpy as np
from pack_rows import pack_rows
from color_asset import encode as color_encode
COLOR=os.environ.get('COLOR_ART','0')=='1'
RGBA=os.environ.get('ST_RGBA')=='1'
PALETTE=int(os.environ.get('ART_PALETTE',os.environ.get('ST_PALETTE','0')))
color_report=[]
double = None
if os.environ.get('DOUBLE_ART') == '1':
    from double_art import DoubleArt
    double = DoubleArt()
def texels(n,v,k):
    if COLOR:
        b,pal,her=color_encode(n,here,v,k,color_report)
        if RGBA and pal is not None:
            # Preserve even the faintest nonzero A8 edges in crop bounds.
            b[(k>0) & (b<16)] |= 16
        return b,pal,her
    return (np.round(k*15).astype(int)<<4|np.round(v*15).astype(int)).astype(np.uint8),None,None
here=os.path.dirname(os.path.abspath(__file__)); out_dir=sys.argv[1]
PARTS={'kouzy-head':2,'kouzy-tail':2,'kouzy-halo':2,'kouzy-trot-body':8,'cutiedot-head':2,
  'kouzy-run-head':2,'kouzy-run-tail':2,'kouzy-run-halo':2,'kouzy-run-scarf':2,'kouzy-run-legs':8,'kouzy-flee-head':2,'kouzy-flee-halo':2,'kouzy-flee-drops':8,'cutiedot-run-head':2,'cutiedot-run-drops':8,
  'kouzy-slope-heads':8,'kouzy-slope-legs':8,'kouzy-up-tail':2,'kouzy-up-scarf':2,'kouzy-up-halo':2,'cutiedot-up-head':2,'kouzy-down-tail':2,'kouzy-down-scarf':2,'kouzy-down-halo':2,'cutiedot-down-head':2}   # pieces of a fox, stored without their empty edges. See joints.json
FRAMES={'heavens':24,'frame-text':3,'frame-face':4,'letters':74,'kouzy-walk':8,'kouzy-idle':8,'kouzy-front':8,'kouzy-back':8,'cutiedot-front':8,'kouzy-faces':14,'cutiedot-faces':12,'kouzy-poses':12,'cutiedot-poses':12,'cutiedot-walk':8,'kouzy-pull':8,'kouzy-ready':8,'kouzy-play':8,'cutiedot-pull':8,'cutiedot-ready':8,'cutiedot-play':8,'kouzy-creep':8,'kouzy-look':8,'kouzy-stroll':8,'kouzy-sights':8,'stage':8,'kouzy-solo':8,'tiles':17,'kouzy-jump':8,'kouzy-hop':8,'kouzy-scare':8,'near':8,'gate':4,'friend-faces':16,'friend-trumpet':2,'friend-harp':2,'friend-drum':2,'friend-cymbal':2,'friend-violin':2,'friend-cello':2,'friend-bass':2,'friend-horn':2,'together':4,'hider':8,'effects':24}
PLACEHOLDERS={}                                # 'name':(width,height,'LABEL') for pictures that are still to be drawn
TINY=dict(zip('ABCDEFGHIJKLMNOPQRSTUVWXYZ?()',('25755 65656 34443 65556 74647 74644 34553 55755 72227 11152 55655 44447 57755 65555 25552 65644 25563 65655 34216 72222 55557 55552 55775 55255 55222 71247 61202 12221 42224').split()))
def words(name,b):
    b=np.asarray(b,np.uint8).ravel(); b=np.pad(b,(0,-len(b)%4)); w=b.view('<u4')
    return f'static const uint32_t {name}[] FLASH = {{\n'+',\n'.join('  '+','.join(f'0x{v:x}u' for v in w[i:i+12]) for i in range(0,len(w),12))+'\n};\n',len(w)*4
def box(w,h,label):                           # a dashed frame with a name
    v=np.full((h,w),.12); k=np.ones((h,w)); 
    for i in range(w):
        for y in(0,h-1): v[y,i]=.9 if i//3%2==0 else .1
    for i in range(h):
        for x in(0,w-1): v[i,x]=.9 if i//3%2==0 else .1
    lines=label.split('|'); y=(h-len(lines)*7+2)//2
    for l in lines:
        x=(w-len(l)*4+1)//2
        for c in l:
            if c in TINY:
                for r,bits in enumerate(TINY[c]):
                    for q in range(3):
                        if int(bits)>>(2-q)&1 and 0<=y+r<h and 0<=x+q<w: v[y+r,x+q]=.95
            x+=4
        y+=7
    return v,k
def load(name):
    p=f'{here}/art/{name}.png'
    if os.path.exists(p):
        a=cv2.imread(p,cv2.IMREAD_UNCHANGED); a=a if a.ndim==3 else cv2.cvtColor(a,cv2.COLOR_GRAY2BGRA)
        if a.dtype!=np.uint8: a=(a>>8).astype(np.uint8)
        return cv2.cvtColor(a[...,:3],cv2.COLOR_BGR2GRAY)/255.,(a[...,3]/255. if a.shape[2]==4 else np.ones(a.shape[:2]))
    if name in PLACEHOLDERS: print('  placeholder:',name,'%d x %d'%PLACEHOLDERS[name][:2]); return box(*PLACEHOLDERS[name])
    raise SystemExit(f'art/{name}.png is missing')
# ======== The content: plain numbers and bytes, nothing of C yet ========
def as_bytes(b): b=np.asarray(b,np.uint8).ravel(); return b.tobytes()
content={'parts':[],'joints':[],'arts':[],'tables':{},'world':{}}
names=sorted({os.path.splitext(f)[0] for f in os.listdir(here+'/art') if f.endswith('.png')}|set(PLACEHOLDERS)); art={}
for n in PARTS:
    v,k=load(n); f=PARTS[n]; w=v.shape[1]//f; frames=[]; b,pal,her=texels(n,v,k)
    for i in range(f):
        q=b[:,i*w:(i+1)*w]; ys,xs=np.where(q>15); x0,y0,x1,y1=(xs.min(),ys.min(),xs.max()+1,ys.max()+1) if len(xs) else (0,0,0,0)
        if x1==x0: frames.append(None); continue          # no sweat in this one
        frames.append({'data':as_bytes(q[y0:y1,x0:x1]),'x':int(x0),'y':int(y0),'w':int(x1-x0),'h':int(y1-y0)})
    content['parts'].append({'name':n,'frames':frames,**({'palette':pal,'her':her} if COLOR else {})})
J=json.load(open(here+'/joints.json')); byte=lambda q:q&255
for n,j in J.items():
    if n.endswith('-shades'): content['joints'].append({'name':n,'kind':'shades','words':[sum(q<<4*i for i,q in enumerate(j[:8])),sum(q<<4*i for i,q in enumerate(j[8:]))]}); continue
    zero=[[0,0]]*len(j['head']); q=[j.get(k,j['head'] if k=='halo' else zero) for k in('tail','scarf','head','halo')]
    content['joints'].append({'name':n+'-joints','kind':'joints','words':[sum(byte(p[i][0])<<16*(s&1)|byte(p[i][1])<<16*(s&1)+8 for s,p in enumerate(two)) for i in range(len(zero)) for two in(q[:2],q[2:])]})
names=[n for n in names if n not in PARTS]
for n in names:
    # Keep the original Studio asset name, but share the preferred upright
    # stroll pixels and row directory. Both PNGs are also identical on disk.
    if n == 'kouzy-walk':
        source='kouzy-stroll'
        if open(f'{here}/art/{n}.png','rb').read()!=open(f'{here}/art/{source}.png','rb').read():
            raise SystemExit('kouzy-walk must match kouzy-stroll; run workshop/cut/cut14.py from its directory')
        content['arts'].append({'name':n,'same':source}); art[n]=art[source]; continue
    v,k=load(n); f=FRAMES.get(n,1) if n not in PLACEHOLDERS or os.path.exists(f'{here}/art/{n}.png') else 1; w=v.shape[1]//f
    if f>1 and v.shape[1]%f: raise SystemExit(f'art/{n}.png: {f} frames side by side, but it is {v.shape[1]} wide')
    b,pal,her=texels(n,v,k); cut=[]; boxes=[]; had={}; at=0
    for i in range(f):                        # nobody sees what is empty, and what is there twice is kept once
        q=b[:,i*w:(i+1)*w]; ys,xs=np.where(q>0); x0,y0,x1,y1=(xs.min(),ys.min(),xs.max()+1,ys.max()+1) if len(xs) else (0,0,0,0); q=q[y0:y1,x0:x1]; key=(q.shape,q.tobytes())
        if key not in had: had[key]=at; cut.append(q.ravel()); at+=q.size
        boxes+=[had[key],int(x0)|int(x1-x0)<<16,int(y0)|int(y1-y0)<<16]
    b=np.concatenate(cut)
    if os.environ.get('PACK_ROWS','1') != '0' and not (RGBA and pal is not None):
        packed,boxes=pack_rows(b.tobytes(),boxes)
        b=np.frombuffer(packed,np.uint8)
    content['arts'].append({'name':n,'w':int(w),'h':int(v.shape[0]),'frames':int(f),'boxes':[int(q) for q in boxes],'data':as_bytes(b),**({'palette':pal} if COLOR else {})}); art[n]=(w,v.shape[0])
T=content['tables']
T['sine_words']=as_bytes(np.round(np.sin(np.arange(1024)*2*math.pi/1024)*16384).astype('<i2').view(np.uint8))
yy,xx=(np.mgrid[0:64,0:64]-np.array([36,31.5])[:,None,None])/22; q=(xx**2+yy**2-1)**3+xx**2*yy**3   # a heart, for a transition
T['paw_tile']=as_bytes(np.where(cv2.GaussianBlur((q<0).astype(np.float32),(0,0),.8)>.5,25,255))
y,x=np.mgrid[0:40,0:96]+.5; T['angle_map']=as_bytes((np.arctan2(y,x)/(2*math.pi)*256*256).astype('<u2').view(np.uint8))   # one quarter around the middle, a turn is 65536
# ---- The beats of the song, from its tempo map (see music/small-fox-overture.mjs): in milliseconds ----
beats=json.load(open(out_dir+'/beats.json')); STEP=4 if beats[-1]<260000 else 16; BEATS=len(beats)-1
content['beats']={'step':STEP,'count':BEATS,'ms':[round(b/STEP) for b in beats]}
T['beat_ms']=as_bytes(np.array(content['beats']['ms'],'<u2').view(np.uint8))
# ---- The world ----
rows=[l.rstrip('\n') for l in open(here+'/world.txt') if l.strip() and l[0]!=';']; WD=max(map(len,rows)); HT=len(rows); rows=[r.ljust(WD,'.') for r in rows]
SOLID='G#Ss/\\123456'; THINGS={'T':'tree','O':'oak','P':'pine','c':'cherry','b':'bush','n':'fern','f':'flower','l':'lily','m':'mushroom','r':'rock','!':'sign','x':'fence','u':'stump','Y':'twisted','R':'boulder','B':'bough','g':'reeds','F':'fireflies','M':'mushrooms','L':'log'}
cell=np.zeros((HT,WD),np.uint8); things=[]
for y,r in enumerate(rows):
    for x,c in enumerate(r):
        above=rows[y-1][x] if y else '.'; l=r[x-1] if x else 'G'; q=r[x+1] if x+1<WD else 'G'
        if c=='G': cell[y,x]=3 if l not in SOLID else 4 if q not in SOLID else 5 if (x*7+3)%11==0 else 1+x%2
        elif c=='#': cell[y,x]=6+(x*5+y*3)%7//5
        elif c=='S': cell[y,x]=9
        elif c=='s': cell[y,x]=8
        elif c in'/\\': cell[y,x]=10+'/\\'.index(c)
        elif c in'123456': cell[y,x]=11+int(c)
        elif c in THINGS: things.append((x*16+8,(y+1)*16,'thing-'+THINGS[c]))
        elif c!='.': raise SystemExit(f'world.txt: what is "{c}"?')
things.sort()
# Where the ground is, and how Kouzy gets over it: he walks, and jumps where a step or a hole comes.
N=WD*16; ground=np.full(N,HT*16+40.)
for px in range(N):
    x,u=px>>4,px&15
    for y in range(HT):
        c=rows[y][x]
        if c in SOLID: ground[px]=y*16+(15-u if c=='/' else u if c=='\\' else 16-((int(c)-1)*16+u+.5)/3 if c in'123' else ((int(c)-4)*16+u+.5)/3 if c in'456' else 0); break
path=ground.copy(); air=np.zeros(N); pose=np.zeros(N); px=1   # pose: which picture of the jump, 1-8. Up: crouch, leap, tuck, reach. Down: crouch, step off, dive. Then he lands and stretches.
while px<N:
    if abs(ground[px]-ground[px-1])>5:
        e=px
        while True:                           # steps close together are one jump
            n=[i for i in range(e+1,min(e+34,N)) if abs(ground[i]-ground[i-1])>5]
            if n and (ground[e]>HT*16 or n[0]-e<20): e=n[0]
            else: break
        a,b=max(px-15,0),min(e+13,N-1); y0,y1=ground[a],ground[b]; up=12+abs(y1-y0)*.3+(b-a)*.07
        for i in range(a,b+1): s=(i-a)/(b-a); path[i]=y0+(y1-y0)*s-4*up*s*(1-s); air[i]=1; pose[i]=(5 if s<.4 else 6) if y1>y0+5 else 2 if s<.36 else 3 if s<.68 else 4
        pose[max(a-9,0):a]=1; pose[b+1:b+7]=7; pose[b+7:b+12]=8
        px=b+1
    else: px+=1
g=np.exp(-.5*(np.arange(-60,61)/22)**2); cam=np.convolve(np.pad(np.where(ground>HT*16,np.nan,ground),60,'edge'),[1],'same')
i=np.arange(len(cam)); ok=~np.isnan(cam); cam=np.convolve(np.interp(i,i[ok],cam[ok]),g/g.sum(),'valid')-41
content['world']={'w':WD,'h':HT,'cells':as_bytes(cell),'things':[[x,y,n] for x,y,n in things],
  'path':as_bytes(np.stack([path[::2],np.clip(cam[::2],0,HT*16-48),air[::2],pose[::2]],1).round().astype(np.uint8))}
# The story is read by studio/story.js, in the studio and in studio/build.mjs.
content['letter_widths']=as_bytes(json.load(open(here+'/letters.json'))['widths'])
content['macro_kinds']=[4 for _ in json.load(open(sys.argv[2]))['macros']]   # what each macro of the song is for the pictures: 4 = nothing of HITS
gamma=[round((i/255)**2*65280) for i in range(256)]

# ======== The normalized content, for the movie packer ========
def plain(v):
    if isinstance(v,bytes): return {'hex':v.hex()}
    if isinstance(v,dict): return {k:plain(q) for k,q in v.items()}
    if isinstance(v,(list,tuple)): return [plain(q) for q in v]
    return v
os.makedirs(out_dir+'/movie',exist_ok=True)
def normalized():
  with open(out_dir+'/movie/art.json','w') as f: json.dump(plain({'schema':1,'pack_rows':os.environ.get('PACK_ROWS','1')!='0',**({'color_art':PALETTE or 1} if COLOR else {}),**content}),f,sort_keys=True,separators=(',',':'))
normalized()

# ======== The same content as C ========
out=['// Generated by gen.py. Do not edit.\n#include "art.h"\n#ifdef __XTENSA__\n#define ONE(name) __attribute__((section(".irom.text.data." name), aligned(4)))\n#else\n#define ONE(name)\n#endif\n']; head=['#pragma once\n#include "scenes.h"\n// w x h bytes a frame, cover in the high half and light in the low half.\ntypedef struct { const uint32_t *data, *boxes; uint32_t w, h, frames; } Art;   // every frame is cut to its edges. Its box, three words: byte offset or bit 31 + row index, x | width << 16, y | height << 16\ntypedef struct { const uint32_t *data; int32_t x, y, w, h; } Part;           // a piece, and where it was in its picture\n']; size=0
if PALETTE:
    from palette256 import compile_palettes
    compile_palettes(content,here,load,color_report,os.environ.get('PACK_ROWS','1')!='0',mode=PALETTE)
    if PALETTE==3: normalized()               # a movie in colour takes these pictures, not the A4:index4 ones
if double:
    double.compile(content,here,load,color_report)
if RGBA:
    from rgba_art import RgbaArt
    RgbaArt().compile(content,here,load,out_dir)
def emit(text,n): global size; out.append(text); size+=n
if COLOR:
    head[0]=head[0].replace('w, h, frames; } Art','w, h, frames; const uint32_t *palette; } Art').replace('x, y, w, h; } Part','x, y, w, h; const uint32_t *palette, *her; } Part')
    with open(out_dir+'/color-assets.json','w') as f: json.dump(color_report,f,indent=2)
if double:
    double.write(out_dir)
    head[0]=head[0].replace('*palette; } Art','*palette, *detail, *detail_palette; } Art').replace('*her; } Part','*her; uint32_t detail; } Part')
def palette(name,p):
    if p is None: return '0'
    dtype = '<u4' if PALETTE else '<u2'
    t,s=words(name,np.asarray(p,dtype=dtype).view(np.uint8)); emit(t,s); return name
for p in content['parts']:
    c=p['name'].replace('-','_'); table=[]
    extra=', '+palette(c+'_palette',p.get('palette'))+', '+palette(c+'_her',p.get('her')) if COLOR else ''
    for i,q in enumerate(p['frames']):
        detail = ', '+str((q or {}).get('detail',0))+'u' if double else ''
        if q is None: table.append('{0, 0, 0, 0, 0'+(', 0, 0' if COLOR else '')+detail+'}'); continue
        if 'detail' in q:
            table.append(f'{{0, {q["x"]}, {q["y"]}, {q["w"]}, {q["h"]}{extra}{detail}}}')
            continue
        t,s=words(f'{c}_data{i}',np.frombuffer(q['data'],np.uint8)); emit(t,s); table.append(f'{{{c}_data{i}, {q["x"]}, {q["y"]}, {q["w"]}, {q["h"]}{extra}{detail}}}')
    out.append(f'const Part {c}[] FLASH = {{{", ".join(table)}}};\n'); head.append(f'extern const Part {c}[];\n')
for j in content['joints']:
    c=j['name'].replace('-','_')
    if j['kind']=='shades': out.append(f'const uint32_t {c}[] FLASH = {{0x{j["words"][0]:x}u, 0x{j["words"][1]:x}u}};\n'); head.append(f'extern const uint32_t {c}[];\n'); continue
    out.append(f'const uint32_t {c}[] FLASH = {{{", ".join("0x%xu"%v for v in j["words"])}}};\n'); head.append(f'extern const uint32_t {c}[];   // two words for each picture: tail and scarf, head and halo. Each is x, and y in half dots\n')
for a in content['arts']:
    n=a['name']; c=n.replace('-','_')
    if double:
        detail=', 0, 0'
        if 'detail_boxes' in a:
            text,count=words(c+'_detail',np.array(a['detail_boxes'],dtype='<u4').view(np.uint8))
            emit(text,count)
            detail=', '+c+'_detail, '+palette(c+'_detail_palette',a['detail_palette'])
    else:
        detail=''
    if 'same' in a:
        w,h=art[n]; p=a['same'].replace('-','_'); f=FRAMES[a['same']]
        src=next(q for q in content['arts'] if q['name']==a['same']); extra=', '+(p+'_palette' if src.get('palette') is not None else '0') if COLOR else ''
        out.append(f'const Art {c} FLASH = {{{p}_data, {p}_boxes, {w}, {h}, {f}{extra}{detail}}};\n'); head.append(f'extern const Art {c};\n'); continue
    out.append(f'static const uint32_t {c}_boxes[] FLASH = {{{", ".join("0x%xu"%q for q in a["boxes"])}}};\n'); size+=len(a['boxes'])*4
    extra=', '+palette(c+'_palette',a.get('palette')) if COLOR else ''
    t,s=words(c+'_data',np.frombuffer(a['data'],np.uint8)); emit(t,s); out.append(f'const Art {c} FLASH = {{{c}_data, {c}_boxes, {a["w"]}, {a["h"]}, {a["frames"]}{extra}{detail}}};\n'); head.append(f'extern const Art {c};\n')
def table(name,b):
    t,s=words(name,np.frombuffer(b,np.uint8)); emit(t.replace('static ','',1),s); head.append(f'extern const uint32_t {name}[];\n')
# Compiled code reads signed 32-bit values directly. Keep the packed
# 16-bit table in the portable content dictionary unchanged.
sine_native=np.frombuffer(T['sine_words'],dtype='<i2').astype('<i4').tobytes()
table('sine_words',sine_native); head.pop()
table('paw_tile',T['paw_tile']); head.pop()
table('angle_map',T['angle_map'])
table('beat_ms',T['beat_ms'])
W_=content['world']; table('world_cells',W_['cells'])
out.append('const Thing world_things[] FLASH = {\n'+',\n'.join('  {&%s, %d, %d}'%(n.replace('-','_'),x,y) for x,y,n in W_['things'])+'\n};\n')
head.append(f'#define WORLD_W {W_["w"]}\n#define WORLD_H {W_["h"]}\n#define THINGS {len(W_["things"])}\ntypedef struct {{ const Art *art; uint32_t x, y; }} Thing;                // middle, bottom\nextern const Thing world_things[];\n')
table('world_path',W_['path'])
table('letter_widths',content['letter_widths'])
out.append('const Art *const all_arts[] FLASH = {'+', '.join('&'+n.replace('-','_') for n in names)+'};\n'); head.append('extern const Art *const all_arts[];\n')   # only the studio needs all of them
out.append('const Part *const all_parts[] FLASH = {'+', '.join(n.replace('-','_') for n in PARTS)+'};\n'); head.append('extern const Part *const all_parts[];\n')
json.dump([[n,PARTS[n]] for n in PARTS],open(out_dir+'/parts.json','w'))
json.dump([[n,art[n][0],art[n][1],FRAMES.get(n,1)] for n in names],open(out_dir+'/arts.json','w'))
head.append(f'''#define BEATS {BEATS}
#define BEAT_STEP {STEP}
#include "story-types.h"
''')
open(out_dir+'/art.h','w').write(''.join(head)); open(out_dir+'/art.c','w').write(re.sub(r'(\w+)(\[\])? FLASH =',r'\1\2 ONE("\1") =','\n'.join(out)))   # every table in a section of its own, so that the linker leaves out what no scene uses
fw=['// Generated by gen.py: tables of the firmware, the same for every movie (MOVIE=1 builds; art.c has them too). Do not edit.\n#include "player.h"\n#ifdef __XTENSA__\n#define ONE(name) __attribute__((section(".irom.text.data." name), aligned(4)))\n#else\n#define ONE(name)\n#endif\n']
for n in ('sine_words','paw_tile','angle_map'): fw.append(re.sub(r'(\w+)(\[\])? FLASH =',r'\1\2 ONE("\1") =',words(n,np.frombuffer(sine_native if n=='sine_words' else T[n],np.uint8))[0].replace('static ','',1)))
open(out_dir+'/tables.c','w').write('\n'.join(fw))
open(out_dir+'/macros.h','w').write('#define MACRO_KINDS %uu\n'%len(content['macro_kinds'])+'static const uint32_t macro_kind[] FLASH = {'+', '.join(str(k) for k in content['macro_kinds'])+'};\n')
open(out_dir+'/gamma.h','w').write('// What the eye sees (0 to 255) to light (0 to 65280), two to a word.\nstatic const uint32_t gamma_words[] FLASH = {\n  '+', '.join(f'0x{gamma[i]|gamma[i+1]<<16:08x}u' for i in range(0,256,2))+'\n};\n')
print(f'  {len(names)} pictures, {WD} x {HT} tiles, {len(things)} things, {size/1024:.0f} KB')
