// Rig studio: parts on a stage, hung on each other, in frames, with calculated in-betweens.
'use strict';
{
let cur=0,sel=null,playing=false,last=0,swapping=false,all=false,onion=true,snap=false,seq=[],at=0;
const cv=$('rigview'),pose=()=>playing&&seq.length?seq[at][2]:R.frames[cur].p,base=()=>[view.s*view.D,0,0,view.s*view.D,view.x*view.D,view.y*view.D],natural=id=>{const p=pic(id);return p?r2(DOT/p.k):1};
function corners(q){const l=look(q.img,q.b,pivot(R,q.img));return l?[-l.ox,-l.oy,l.w-l.ox,l.h-l.oy]:[0,0,1,1]}
function handles(){const ps=R.frames[cur].p,q=ps[sel];if(!q||!pic(q.img))return null;const m=mul([view.s,0,0,view.s,view.x,view.y],world(R,ps,sel)),[x0,y0,x1,y1]=corners(q),mx=(x0+x1)/2,my=(y0+y1)/2,t=to(m,mx,y0),b=to(m,mx,y1),l=Math.hypot(t[0]-b[0],t[1]-b[1])||1,c=to(m,mx,my);
 let u=[(t[0]-c[0]),(t[1]-c[1])];const n=Math.hypot(...u)||1;u=[u[0]/n,u[1]/n];return{m,box:[to(m,x0,y0),to(m,x1,y0),to(m,x1,y1),to(m,x0,y1)],n:t,s:b,w:to(m,x0,my),e:to(m,x1,my),turn:[t[0]+u[0]*30,t[1]+u[1]*30],pv:to(m,0,0)}}
function paint(){const c=view.c,{W,H,D}=view;c.setTransform(1,0,0,1,0,0);c.clearRect(0,0,cv.width,cv.height);const b=base();c.setTransform(...b);c.fillStyle='#220d2a';c.fillRect(0,0,CW,CH);c.strokeStyle='#3d1f49';c.lineWidth=1/view.s;c.beginPath();const g=CW/47*4;for(let x=g;x<CW;x+=g){c.moveTo(x,0);c.lineTo(x,CH)}for(let y=g;y<CH;y+=g){c.moveTo(0,y);c.lineTo(CW,y)}c.globalAlpha=.45;c.stroke();c.globalAlpha=1;c.strokeStyle='#6b3a7a';c.strokeRect(0,0,CW,CH);
 const ps=pose();
 if(onion&&!playing&&R.frames.length>1){
  const n=R.frames.length,prev=cur?cur-1:R.loop?n-1:-1,next=cur<n-1?cur+1:R.loop?0:-1;
  if(prev>=0)draw(c,R,R.frames[prev].p,b,.2);
  if(next>=0&&next!==prev)draw(c,R,R.frames[next].p,b,.2);
 }
 draw(c,R,ps,b);if(!R.layers.length&&!playing){c.setTransform(D,0,0,D,0,0);c.fillStyle='#c9afc9';c.font='16px Figtree,sans-serif';c.textAlign='center';c.fillText('Tap a part on the shelf to put it here',W/2,H/2);c.textAlign='left'}
 if(!playing){const h=handles();if(h){c.setTransform(D,0,0,D,0,0);c.strokeStyle='#3fd6cf';c.lineWidth=1.5;c.beginPath();h.box.forEach((p,i)=>i?c.lineTo(...p):c.moveTo(...p));c.closePath();c.moveTo(...h.n);c.lineTo(...h.turn);c.stroke();
  const sq=(p,f)=>{c.fillStyle=f;c.fillRect(p[0]-5,p[1]-5,10,10);c.strokeStyle='#13061a';c.strokeRect(p[0]-5,p[1]-5,10,10)},ro=(p,r,f)=>{c.beginPath();c.arc(p[0],p[1],r,0,7);c.fillStyle=f;c.fill();c.strokeStyle='#13061a';c.stroke()};
  h.box.forEach(p=>sq(p,'#fdeed6'));for(const k of['n','e','s','w'])sq(h[k],'#3fd6cf');ro(h.turn,7,'#3fd6cf');ro(h.pv,7,'#ffb347');c.beginPath();c.arc(h.pv[0],h.pv[1],2,0,7);c.fillStyle='#13061a';c.fill()}}
 glass(ps)}
const ox=$('oled').getContext('2d');const size=()=>+$('glasslook').value||94;
function colour(ps,z){const n=z*2,c=newCanvas(n,n),x=c.getContext('2d'),k=n/CW,o=newCanvas(z,z),y=o.getContext('2d',{willReadFrequently:true});draw(x,R,ps,[k,0,0,k,0,0]);y.imageSmoothingEnabled=true;y.drawImage(c,0,0,z,z);const im=y.getImageData(0,0,z,z),d=im.data;for(let i=3;i<d.length;i+=4)d[i]=d[i]>127?255:0;asScreen(d,z,z,'plain');return im}
const bitsUi=()=>{$('gbits').value=glassy.bits;$('gbits').hidden=$('gdither').hidden=$('glasslook').value!=='0';$('gdither').className=glassy.dither?'on':'';$('gdither').setAttribute('aria-pressed',glassy.dither)};$('glasslook').onchange=()=>{bitsUi();view.ask()};$('gbits').onchange=e=>{glassSet({bits:+e.target.value});view.ask()};$('gdither').onclick=()=>{glassSet({dither:!glassy.dither});bitsUi();view.ask()};
const box=previewBox('glass',$('oled'),()=>view.ask());let shown='';
function glass(ps){if(!box.on)return;const now=$('glasslook').value;if(now!==shown){shown=now;requestAnimationFrame(()=>box.fit())}const z=+$('glasslook').value,o=$('oled');if(z){if(o.width!==z||o.height!==z){o.width=o.height=z}ox.putImageData(colour(ps,z),0,0);return}if(o.width!==48){o.width=48;o.height=47}const{L,A}=small(R,ps),im=ox.createImageData(48,47);for(let y=0;y<47;y++)for(let x=0;x<48;x++){const i=y*GW+x,on=x<GW;shade(im.data,(y*48+x)*4,on?L[i]*A[i]+.13*(1-A[i]):.13,x,y)}ox.putImageData(im,0,0)}
// ---- Hands ----
let grab=null;
function hit(p){const ps=R.frames[cur].p,[x,y]=view.at(p);for(const q of parts(R,ps).reverse()){const l=q.l,d=px(l),[a,b]=to(inv(q.m),x,y),u=Math.floor(a+l.ox),w=Math.floor(b+l.oy);for(let j=-3;j<4;j+=3)for(let k=-3;k<4;k+=3)if(u+k>=0&&w+j>=0&&u+k<l.w&&w+j<l.h&&d[((w+j)*l.w+u+k)*4+3]>40)return q.id}return null}
const targets=()=>all?R.frames.filter(f=>f.p[sel]):[R.frames[cur]],g1=(v,step)=>snap?Math.round(v/step)*step:r1(v),turnable=(h,p,r)=>[h.turn,h.pv,...h.box,h.n,h.e,h.s,h.w].some(q=>Math.hypot(q[0]-p[0],q[1]-p[1])<r);
const view=stage(cv,{area:()=>[0,0,CW,CH],tick,cancel(){if(grab){grab=null;revert();before=null;ui()}},
 down(p,e){if(playing)pauseRig();const h=handles(),near=(q,r=e.pointerType==='touch'?22:12)=>q&&Math.hypot(q[0]-p[0],q[1]-p[1])<r;let k=null;
  if(h){if(near(h.turn))k='turn';else if(near(h.pv,e.pointerType==='touch'?16:9))k='pv';else if(h.box.some(q=>near(q)))k='both';else if(near(h.n)||near(h.s))k='high';else if(near(h.e)||near(h.w))k='wide'}
  if(!k){const id=hit(p);if(!id)return false;if(sel!==id){sel=id;ui()}k='move'}
  hold();const f=R.frames[cur].p;grab={k,p,up:above(R,f,sel),was:targets().map(t=>({i:R.frames.indexOf(t),q:clone(t.p[sel])})),pv:clone(pivot(R,f[sel].img)),q:clone(f[sel]),w:world(R,f,sel)};return true},
 move(p,e,held){if(!grab){if(!playing&&!held){const h=handles();cv.style.cursor=h&&turnable(h,p,12)?'pointer':hit(p)?'move':'default'}return}
  const g=grab,s0=view.at(g.p),s1=view.at(p),ui_=inv(g.up);
 if(g.k==='move'){const a=to(ui_,...s0),b=to(ui_,...s1);let dx=b[0]-a[0],dy=b[1]-a[1];if(e.shiftKey)Math.abs(dx)>Math.abs(dy)?dy=0:dx=0;for(const{i,q}of g.was){const n=R.frames[i].p[sel];n.x=g1(q.x+dx,CW/47);n.y=g1(q.y+dy,CH/94)}}
 if(g.k==='turn'){const c=[g.w[4],g.w[5]],a0=Math.atan2(s0[1]-c[1],s0[0]-c[0]),a1=Math.atan2(s1[1]-c[1],s1[0]-c[0]);let d=(a1-a0)/rad;if(g.up[0]*g.up[3]-g.up[1]*g.up[2]<0)d=-d;for(const{i,q}of g.was){let r=q.r+d;if(e.shiftKey)r=Math.round(r/15)*15;R.frames[i].p[sel].r=r1(((r+180)%360+360)%360-180)}}
 if(g.k==='both'||g.k==='wide'||g.k==='high'){const f=inv(mul(g.up,local({...g.q,sx:1,sy:1}))),a=to(f,...s0),b=to(f,...s1),lim=v=>Math.sign(v||1)*clamp(Math.abs(v),.05,8);let kx=1,ky=1;if(g.k==='both')kx=ky=clamp(Math.hypot(...b)/(Math.hypot(...a)||1),.05,8);else if(g.k==='wide')kx=Math.abs(a[0])>2?b[0]/a[0]:1;else ky=Math.abs(a[1])>2?b[1]/a[1]:1;for(const{i,q}of g.was){R.frames[i].p[sel].sx=lim(Math.round(q.sx*kx*100)/100);R.frames[i].p[sel].sy=lim(Math.round(q.sy*ky*100)/100)}}
 if(g.k==='pv'){const b=to(inv(g.w),...s1),img=g.q.img,n=[r1(g.pv[0]+b[0]),r1(g.pv[1]+b[1])],d=[n[0]-g.pv[0],n[1]-g.pv[1]];revert();R.pivots[img]=n;
  for(const f of R.frames)for(const l of R.layers){const q=f.p[l.id];if(q&&q.img===img){const m=local({...q,x:0,y:0}),v=to(m,...d);q.x+=v[0];q.y+=v[1];for(const c of R.layers)if(c.parent===l.id&&f.p[c.id]){f.p[c.id].x-=d[0];f.p[c.id].y-=d[1]}}}}
 fields();view.ask()},
 up(){if(grab){grab=null;keep()}},tap(){sel=null;ui()},drop:(id,p)=>put(id,p)});
// ---- The shelf puts parts here ----
function put(id,p=[CW/2,CH/2]){if(id.startsWith('rig:'))return;const q=pic(id);if(!q)return;if(swapping&&sel&&R.frames[cur].p[sel]){swapping=false;return change(()=>{for(const f of targets())f.p[sel].img=id})}
 change(()=>{const used=R.layers.map(l=>l.name);let k=q.name,i=2;while(used.includes(k))k=q.name+' '+i++;const l={id:uid(),name:k,parent:null,smooth:true},s=q.map?r2(Math.min(natural(id),.9*CW/q.w,.9*CH/q.h)):natural(id);R.layers.push(l);for(const f of R.frames)f.p[l.id]={img:id,x:r1(p[0]),y:r1(p[1]),r:0,sx:s,sy:s,o:1};sel=l.id});if(innerWidth<=1000)cv.scrollIntoView({block:'nearest'})}
$('swapstop').onclick=()=>{swapping=false;ui()};
// ---- Side ----
const num=(id,get,set)=>{const e=$(id);e.onchange=()=>{const v=parseFloat(e.value);if(!isFinite(v)||!sel)return fields();change(()=>{const d=v-get(R.frames[cur].p[sel]);for(const f of targets())set(f.p[sel],get(f.p[sel])+d)})}};
num('fx',q=>q.x,(q,v)=>q.x=v);num('fy',q=>q.y,(q,v)=>q.y=v);num('fr',q=>q.r,(q,v)=>q.r=v);num('fsx',q=>q.sx*100,(q,v)=>q.sx=v/100||.05);num('fsy',q=>q.sy*100,(q,v)=>q.sy=v/100||.05);num('fo',q=>q.o*100,(q,v)=>q.o=clamp(v/100,0,1));
num('fb',q=>q.b||0,(q,v)=>q.b=clamp(v,-300,300));$('bend').oninput=e=>{const d=+e.target.value;if(!before)hold();for(const f of targets())f.p[sel].b=d;$('fb').value=d;view.ask()};$('bend').onchange=()=>{if(before)keep()};
function fields(){const q=sel&&R.frames[cur].p[sel];$('fields').hidden=!q;$('nosel').hidden=!!q;if(!q)return;const v={fx:q.x,fy:q.y,fr:q.r,fsx:q.sx*100,fsy:q.sy*100,fo:q.o*100,fb:q.b||0,bend:q.b||0};for(const k in v)if(document.activeElement!==$(k)||grab)$(k).value=Math.round(v[k]*10)/10}
function under(id,of){for(let l=R.layers.find(l=>l.id===id),n=0;l&&n<20;l=R.layers.find(q=>q.id===l.parent),n++)if(l.id===of)return true;return false}
function side(){const u=$('layers');u.textContent='';[...R.layers].reverse().forEach(l=>{const li=document.createElement('li'),i=R.layers.indexOf(l),b=document.createElement('button'),mk=(t,label,f,off)=>{const x=document.createElement('button');x.textContent=t;x.setAttribute('aria-label',label+' '+l.name);x.title=label;x.disabled=off;x.onclick=f;return x};b.textContent=l.name;const pa=R.layers.find(q=>q.id===l.parent);if(pa){const s=document.createElement('small');s.textContent='  on '+pa.name;b.append(s)}b.className=l.id===sel?'on':'';b.onclick=()=>{sel=l.id;ui()};
  li.append(b,mk('↑','Bring forward',()=>change(()=>R.layers.splice(i+1,0,...R.layers.splice(i,1))),i===R.layers.length-1),mk('↓','Send back',()=>change(()=>R.layers.splice(i-1,0,...R.layers.splice(i,1))),i===0),mk('×','Remove',()=>change(()=>{for(const c of R.layers)if(c.parent===l.id)hang(c.id,l.parent);R.layers=R.layers.filter(q=>q!==l);for(const f of R.frames)delete f.p[l.id];if(sel===l.id)sel=null}),false));u.append(li)});
 const l=R.layers.find(l=>l.id===sel);if(l){$('who').textContent=l.name;const s=$('parent');s.textContent='';s.append(new Option('Nothing','') );for(const q of R.layers)if(!under(q.id,l.id))s.append(new Option(q.name,q.id));s.value=l.parent||'';$('smooth').checked=l.smooth!==false}fields()}
function hang(id,to_){const l=R.layers.find(l=>l.id===id);for(const f of R.frames){const q=f.p[id];if(!q)continue;const w=world(R,f.p,id),u=to_&&f.p[to_]?world(R,f.p,to_):one,m=mul(inv(u),w);q.x=r1(m[4]);q.y=r1(m[5]);const sx=Math.hypot(m[0],m[1]),d=m[0]*m[3]-m[1]*m[2],f_=q.sx<0?-1:1;q.sx=Math.round(sx*f_*1000)/1000;q.sy=Math.round(d/(sx*f_||1)*1000)/1000;q.r=r1(Math.atan2(m[1]*f_,m[0]*f_)/rad)}l.parent=to_||null}
$('parent').onchange=e=>change(()=>hang(sel,e.target.value||null));$('smooth').onchange=e=>change(()=>R.layers.find(l=>l.id===sel).smooth=e.target.checked);
$('swap').onclick=()=>{swapping=!swapping;ui();if(innerWidth<=1000)$('shelf').scrollIntoView({block:'nearest'})};$('flip').onclick=()=>change(()=>{for(const f of targets())f.p[sel].sx*=-1});$('reset').onclick=()=>change(()=>{for(const f of targets())Object.assign(f.p[sel],{r:0,sx:natural(f.p[sel].img),sy:natural(f.p[sel].img),o:1,b:0})});
$('toall').onclick=()=>{change(()=>{const q=R.frames[cur].p[sel];for(const f of R.frames)f.p[sel]={...clone(q),img:f.p[sel]?f.p[sel].img:q.img}});say('Same place in all frames')};
// ---- Frames ----
function strip(){const s=$('strip'),keepx=s.scrollLeft;s.textContent='';const n=R.frames.length;R.frames.forEach((f,i)=>{const b=document.createElement('button'),c=document.createElement('canvas');b.className='frame'+(i===cur?' on':'');b.setAttribute('aria-label','Frame '+(i+1));c.width=140;c.height=136;const k=136/CH;draw(c.getContext('2d'),R,f.p,[k,0,0,k,2,0]);b.append(c,document.createTextNode(i+1));b.onclick=()=>{stop();cur=i;ui()};s.append(b);
  if(i<n-1||(R.loop&&n>1)){const t=document.createElement('div');t.className='tween';const mk=(x,l,d)=>{const q=document.createElement('button');q.textContent=x;q.setAttribute('aria-label',l+' after frame '+(i+1));q.disabled=f.tween+d<0||f.tween+d>12;q.onclick=()=>change(()=>f.tween+=d);return q},v=document.createElement('b');v.textContent=f.tween;v.title='Calculated in-betweens';t.append(mk('+','More in-betweens',1),v,mk('−','Fewer in-betweens',-1));s.append(t)}});s.scrollLeft=keepx;const o=s.querySelector('.on');if(o&&(o.offsetLeft<s.scrollLeft+s.offsetLeft||o.offsetLeft+80>s.scrollLeft+s.offsetLeft+s.clientWidth))s.scrollLeft=o.offsetLeft-s.offsetLeft-60}
$('fnew').onclick=()=>{stop();change(()=>{R.frames.splice(cur+1,0,clone(R.frames[cur]));cur++})};$('fdel').onclick=()=>{stop();change(()=>{if(R.frames.length>1){R.frames.splice(cur,1);cur=clamp(cur,0,R.frames.length-1)}})};
const shiftf=d=>{const t=cur+d;if(t<0||t>=R.frames.length)return;stop();change(()=>{R.frames.splice(t,0,...R.frames.splice(cur,1));cur=t})};$('fleft').onclick=()=>shiftf(-1);$('fright').onclick=()=>shiftf(1);
$('fps').onchange=e=>change(()=>R.fps=clamp(Math.round(+e.target.value)||10,1,50));$('loop').onchange=e=>change(()=>R.loop=e.target.checked);$('ease').onchange=e=>change(()=>R.ease=e.target.value);
$('bake').onclick=()=>{stop();change(()=>{const q=steps(R),here=q.findIndex(s=>s[0]===cur);R.frames=q.map(s=>{const p=clone(s[2]);for(const k in p)for(const v of['x','y','r','b'])p[k][v]=r1(p[k][v]||0);return{p,tween:0}});cur=here})};
function stop(){playing=false;$('play').textContent='Play';view.ask()}
function play(){
 seq=steps(R);
 if(seq.length<2){say('Add a second frame first');return}
 at=!R.loop&&cur===R.frames.length-1?0:Math.max(0,seq.findIndex(s=>s[0]===cur));
 playing=true;last=performance.now();$('play').textContent='Stop';view.ask()
}
function pauseRig(){
 // An in-between belongs to the key on its left. Never bake it just to pause.
 cur=seq[at][0];stop();rigUi()
}
$('play').onclick=()=>playing?pauseRig():play();
$('rigRate').onchange=()=>{if(playing)last=performance.now()};
function tick(t){
 if(!R)return;
 if(playing){
  const d=1000/(R.fps*Number($('rigRate').value));
  if(t-last>=d){
   last=t-last>d*4?t:last+d;
   if(at+1<seq.length)at++;
   else if(R.loop)at=0;
   else pauseRig()
  }
 }
 paint();if(playing)view.ask()
}
const start=q=>{const n=adoptRig(q);n.id=uid();change(()=>{J.rigs.push(n);here.rig=n.id})};
const choose=()=>chooser($('rigpick'),'rig',{cur:()=>R,groups:()=>({Rigs:J.rigs}),open:id=>{here.rig=id;relink();ui()},make(){const b=$('newlist');b.textContent='';for(const s of [{...freshRig(),empty:true},...window.RIG_STARTS]){const x=el('button',{onclick:()=>{$('dnew').close();start(s)}},s.empty?el('span',{className:'none'}):rigThumb(adoptRig(s))(),el('span',{textContent:s.empty?'Empty stage':s.name}));b.append(x)}$('dnew').showModal()},copy(){const n=clone(R);n.id=uid();n.name+=' copy';J.rigs.push(n);here.rig=n.id},del(){J.rigs=J.rigs.filter(q=>q!==R);whole(J)},can:()=>!state().replace(JSON.stringify(R),'').includes(R.id)});
function rigUi(){$('scope').textContent=all?'All frames':'This frame';$('scope').className=all?'on':'';$('onion').className=onion?'on':'';$('snap').className=snap?'on':'';$('fps').value=R.fps;$('loop').checked=R.loop;$('ease').value=R.ease;$('fdel').disabled=R.frames.length<2;$('bake').disabled=!R.frames.some(f=>f.tween);$('fleft').disabled=cur===0;$('fright').disabled=cur===R.frames.length-1;
 const l=R.layers.find(l=>l.id===sel);if(!l)swapping=false;$('swapnote').hidden=!swapping;if(swapping)$('swapnote').firstChild.textContent='Pick a picture for '+l.name;side();strip();choose();if(playing){seq=steps(R);at=at%seq.length}view.ask()}
$('scope').onclick=()=>{all=!all;ui();say(all?'Changes now go to every frame':'Changes go to this frame only')};$('onion').onclick=()=>{onion=!onion;ui()};$('snap').onclick=()=>{snap=!snap;ui()};

let was=null;Tabs.rig={ui:rigUi,relink(){if(was!==R.id){was=R.id;cur=0;stop();sel=(R.layers.find(l=>l.id==='head')||R.layers.at(-1)||{}).id||null;view.fit=true;if(view.W>1)view.refit()}cur=clamp(cur,0,R.frames.length-1);if(!R.layers.some(l=>l.id===sel))sel=null},enter(){bitsUi();view.ask()},leave(){stop();swapping=false},mark:()=>'',open:g=>g==='Kouzy'||g.startsWith('My '),put:(id,e)=>{if(e.shiftKey&&sel)swapping=true;put(id)},
 shelf:()=>({...picGroups(['My parts']),...(mapGroup(true).length?{'My metatiles':mapGroup(true)}:{}),...picGroups(foxes()),...picGroups(['My tiles',...SCENERY]),...(mapGroup(false).length?{'My maps':mapGroup(false)}:{})}),
 size,colour,keys(e,k){if(0);else if(k===' '&&e.target.tagName!=='BUTTON'){e.preventDefault();playing?pauseRig():play()}else if(k===','||k==='.'){
  if(playing)cur=seq[at][0];
  stop();const n=R.frames.length,to=cur+(k===','?-1:1);
  cur=R.loop?(to+n)%n:clamp(to,0,n-1);ui()
 }
 else if(k.startsWith('arrow')&&sel&&R.frames[cur].p[sel]){e.preventDefault();const n=(e.shiftKey?10:1)*(snap?CW/47:1),dx=k==='arrowleft'?-n:k==='arrowright'?n:0,dy=(k==='arrowup'?-n:k==='arrowdown'?n:0)/(snap?2:1);change(()=>{const u=inv(above(R,R.frames[cur].p,sel)),v=[u[0]*dx+u[2]*dy,u[1]*dx+u[3]*dy];for(const f of targets()){f.p[sel].x=r1(f.p[sel].x+v[0]);f.p[sel].y=r1(f.p[sel].y+v[1])}})}
 else if((k==='delete'||k==='backspace')&&sel){e.preventDefault();const i=R.layers.findIndex(l=>l.id===sel);$('layers').children[R.layers.length-1-i].lastChild.click()}}};
}
