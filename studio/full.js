// Fox studio: the demo with the original art. The demo's own code draws its small picture as always and, while it does, tells this file which
// picture of overture/art goes where. Here the same pictures lie in full colour, eight times as big: studio/full/, cut out of Kouzy's sheets by
// workshop/cut/full.py. What only changes the light (mist, rays, glows, sparks) has no drawing, so it is read from the small picture and laid
// over the big one, softly.
'use strict';
const Full=(()=>{
const K=8,W=128*K,H=48*K,mk=()=>{const c=newCanvas(W,H);return c.getContext('2d')},main=mk(),kept=[mk(),mk()],tmp=mk(),one_=mk(),low=newCanvas(128,48),lc=low.getContext('2d'),im=lc.createImageData(128,48),d32=new Uint32Array(im.data.buffer),whole_=newCanvas(W,64*K),wc=whole_.getContext('2d'),top=newCanvas(128,16),tc=top.getContext('2d'),ti=tc.createImageData(128,16),snap=new Uint8Array(6144),rate=new Uint8Array(384);
let sky=0,day=0,group=-1;const HAZE=[172,158,226],shade=()=>day>.02&&(F.now==='world-hills'||F.now==='heavens')?DARK.map((c,i)=>Math.round(c+(HAZE[i]-c)*day)):DARK;   // far away by day it gets hazy, not dark
const F={on:false,missing:0,again:null},art=new Map,pics={};let clip=null,x=null,tint=[255,240,218];
// What the light of a layer looks like in colour
const TINT={concert:[255,215,136],fireflies:[255,231,123],mist:[206,190,240],gradient:[205,130,190],box:[110,96,170],'world-lamp':[255,214,140],glow:[255,214,140],rays:[255,226,150],moonlight:[255,240,190],petals:[255,190,214],confetti:[255,214,110],ring:[190,240,255],eyes:[255,226,90],asleep:[255,250,235]},DARK=[10,3,20];
function pic_(n){let p=pics[n];if(!p){p=pics[n]=new Image;p.ok=false;p.onload=()=>{p.ok=true;loading--;if(F.again)F.again()};p.onerror=()=>{p.bad=true;loading--};loading++;p.src='full/'+n+'.webp'}return p}
// A drawing that is on stage is kept as a canvas, or some browsers unpack its file again for every picture. The ones not seen for the longest time go
let loading=0,room=0;const held=new Map;function ready(p){let c=held.get(p);if(c)held.delete(p);else{c=newCanvas(p.naturalWidth,p.naturalHeight);c.getContext('2d').drawImage(p,0,0);room+=c.width*c.height;for(const[q,o]of held){if(room<4e7)break;held.delete(q);room-=o.width*o.height;o.width=o.height=1}}held.set(p,c);return c}
F.bind=exports=>{x=exports;LIVE_DATA.arts.forEach(([n,w,h,f],i)=>art.set(x.live_art_at(i),{n,w,h,f}));(LIVE_DATA.parts||[]).forEach(([n,f],i)=>{const at=x.live_part_at(i);for(let k=0;k<f;k++)art.set(at+k*20,{n,frame:k,f,part:true})})};
const same=px=>{for(let i=0;i<6144;i++)if(px[i]!==snap[i])return false;return true};
function flush(){                                                 // light and shade since the last picture
 const px=Live.pixels();if(same(px))return;const[r,g,b]=tint,L=b<<16|g<<8|r,D=DARK[2]<<16|DARK[1]<<8|DARK[0];const wide=!F.now;if(wide)for(let y=0;y<12;y++)for(let x=0;x<32;x++){let p=0,q=0;for(let j=0;j<4;j++)for(let k=0;k<4;k++){const i=(y*4+j)*128+x*4+k;p+=snap[i];q+=px[i]}rate[y*32+x]=p?Math.min(255,Math.max(0,255-q*255/p)):0}   // shade over 4 x 4 dots: single dark dots are too coarse to tell
 for(let i=0;i<6144;i++){const p=snap[i],q=px[i];if(wide&&q<=p){d32[i]=(rate[(i>>9)*32+(i%128>>2)]<<24|D)>>>0;continue}d32[i]=q>p?(Math.min(255,(q-p)*255/(255-p)|0)<<24|L)>>>0:q<p?((255-q*255/p|0)<<24|D)>>>0:0}
 lc.putImageData(im,0,0);main.imageSmoothingEnabled=true;main.imageSmoothingQuality='high';main.drawImage(low,0,0,W,H);snap.set(px)}F.flush=flush;F.loading=()=>loading;F.done=()=>snap.set(Live.pixels());F.main=main;F.K=K;
F.layer=id=>{tint=TINT[id]||[255,240,218]};
const env={
 hi_done(){F.done()},hi_clip(a,b,c,d){clip=a<=0&&b<=0&&c>=128&&d>=48?null:[a,b,c,d]},
 hi_group(light){flush();if(light>=0){one_.clearRect(0,0,W,H);group=Math.min(256,light);return}const g=group;group=-1;if(g<250){one_.globalCompositeOperation='source-atop';one_.fillStyle=`rgba(${shade()},${1-g/256})`;one_.fillRect(0,0,W,H);one_.globalCompositeOperation='source-over'}main.drawImage(one_.canvas,0,0)},
 hi_box(x0,y0,x1,y1,a,b){flush();const t=TINT[F.now]||[190,150,205],col=v=>`rgb(${t.map((c,i)=>Math.round(DARK[i]*.4+c*v/255))})`;if(!a&&!b)main.fillStyle='#07030c';else if(F.now==='world-sky'){sky=Math.max(sky,a);day=a/sky;main.fillStyle=`rgb(${[188,188,251].map(c=>Math.round(c*a/sky))})`}else if(a===b)main.fillStyle=col(a);else{const g=main.createLinearGradient(0,y0*K,0,y1*K);g.addColorStop(0,'#2a1034');g.addColorStop(1,'#6a3566');main.fillStyle=g}main.fillRect(x0*K,y0*K,(x1-x0)*K,(y1-y0)*K)},
 hi_dim(v){flush();if(v<256){main.fillStyle=`rgba(${DARK},${1-Math.max(0,v)/256})`;main.fillRect(0,0,W,H)}},
 hi_lamp(cx,cy,r,dark){flush();const D=DARK[2]<<16|DARK[1]<<8|DARK[0];for(let i=0;i<6144;i++){const x=i%128-cx,y=(i>>7)-cy,q=Math.min(1,Math.max(0,1-(x*x+y*y*2)/(r*r))*2);d32[i]=(((1-(dark+(256-dark)*q)/256)*255|0)<<24|D)>>>0}lc.putImageData(im,0,0);main.imageSmoothingEnabled=true;main.drawImage(low,0,0,W,H)},
 hi_zoom(size){flush();if(size>=256)return;tmp.globalCompositeOperation='copy';tmp.drawImage(main.canvas,0,0);main.fillStyle='#07030c';main.fillRect(0,0,W,H);const s=size/256;main.imageSmoothingEnabled=true;main.imageSmoothingQuality='low';main.drawImage(tmp.canvas,W/2*(1-s),H*(1-s),W*s,H*s)},
 hi_keep(i){flush();kept[i].globalCompositeOperation='copy';kept[i].drawImage(main.canvas,0,0)},
 hi_mix(){const px=Live.pixels();for(let i=0;i<6144;i++)d32[i]=(px[i]<<24|0xffffff)>>>0;lc.putImageData(im,0,0);const n=kept[1];n.globalCompositeOperation='destination-in';n.imageSmoothingEnabled=true;n.drawImage(low,0,0,W,H);main.drawImage(kept[0].canvas,0,0);main.drawImage(n.canvas,0,0)},
 hi_image(at,part,frame,sx,sy,sw,sh,dx,dy,dw,dh,light,see,flags){
  flush();const a=art.get(at);if(!a)return;let n=a.n,p;if(flags&2&&LIVE_DATA.hers.includes(n))p=pic_('her-'+n);if(!p||p.bad)p=pic_(n);if(!p.ok){if(!p.bad)F.missing++;return}
  if(part){frame=a.frame;sw=p.naturalWidth/K/a.f;sh=p.naturalHeight/K;const s=flags<<16>>24;dx+=((flags&1?48-sw:0)+s)*dw;dh=sh*dw;dw=sw*dw}else frame%=a.f;
  const w=a.part?sw:a.w,round=movieFilters.aa?v=>v:Math.round,X=round(dx/256*K),Y=round(dy/256*K),DW=dw/256*K,DH=dh/256*K;if(X>=W||Y>=H||X+DW<=0||Y+DH<=0)return;light=Math.min(256,light);see=Math.min(256,see);if(light<=0||see<=0)return;
  const put=c=>{c.imageSmoothingEnabled=movieFilters.bi;c.imageSmoothingQuality='medium';if(flags&1){c.save();c.translate(2*X+DW,0);c.scale(-1,1)}c.drawImage(p_,(frame*w+sx)*K,sy*K,sw*K,sh*K,X,Y,DW,DH);if(flags&1)c.restore()};
  const p_=ready(p),to_=group>=0?one_:main;if(group>=0){put(to_);return}
  main.save();if(clip){main.beginPath();main.rect(clip[0]*K,clip[1]*K,(clip[2]-clip[0])*K,(clip[3]-clip[1])*K);main.clip()}main.globalAlpha=see/256;
  const white=(flags>>>16)&255;if(white){const x0=Math.max(0,Math.floor(X)),y0=Math.max(0,Math.floor(Y)),w_=Math.min(W,Math.ceil(X+DW))-x0,h_=Math.min(H,Math.ceil(Y+DH))-y0,c=one_;c.clearRect(x0,y0,w_,h_);put(c);c.globalCompositeOperation='source-atop';c.fillStyle=`rgba(255,255,255,${white/255})`;c.fillRect(x0,y0,w_,h_);if(light<250){c.fillStyle=`rgba(${shade()},${1-light/256})`;c.fillRect(x0,y0,w_,h_)}c.globalCompositeOperation='source-over';main.drawImage(c.canvas,x0,y0,w_,h_,x0,y0,w_,h_)}else if(light>=250)put(main);else{const x0=Math.max(0,Math.floor(X)),y0=Math.max(0,Math.floor(Y)),w_=Math.min(W,Math.ceil(X+DW))-x0,h_=Math.min(H,Math.ceil(Y+DH))-y0,c=one_;c.clearRect(x0,y0,w_,h_);put(c);c.globalCompositeOperation='source-atop';c.fillStyle=`rgba(${shade()},${1-light/256})`;c.fillRect(x0,y0,w_,h_);c.globalCompositeOperation='source-over';main.drawImage(c.canvas,x0,y0,w_,h_,x0,y0,w_,h_)}
  main.restore();if(n==='hills-day'&&F.now==='world-sky'&&Y>0){main.fillStyle='rgb(188,188,251)';main.fillRect(X,0,DW,Y+2);if(light<250){main.fillStyle=`rgba(${shade()},${1-light/256})`;main.fillRect(X,0,DW,Y+2)}}if(n==='mountains'){main.fillStyle=`rgb(${[73,41,89].map((c,i)=>Math.round(DARK[i]+(c-DARK[i])*light/256))})`;main.fillRect(X,Y+DH-1,DW,9*K)}}};F.env=env;   // their feet: nothing is black between them and the grass
// Everything that `draw` does with the demo's code, as a big picture: 1024 x 512 with the words above it, or only the 1024 x 384 below them
F.all=()=>{for(const a of art.values()){if(a.n==='frame-text'||a.n==='curtains')continue;pic_(a.n);if(a.part&&LIVE_DATA.hers.includes(a.n))pic_('her-'+a.n)}F.all=()=>{}};
F.picture=(draw,words)=>{F.all();F.on=true;F.missing=0;day=0;group=-1;clip=null;x.live_full(1);snap.set(Live.pixels());F.layer('');let lit;try{lit=draw();flush()}finally{x.live_full(0);F.on=false}if(!words)return main.canvas;
 const d=ti.data;for(let i=0;i<2048;i++){const g=lit[i]/255;d[i*4]=255*g;d[i*4+1]=214*g;d[i*4+2]=92*g;d[i*4+3]=255}tc.putImageData(ti,0,0);wc.imageSmoothingEnabled=false;wc.drawImage(top,0,0,W,16*K);wc.drawImage(main.canvas,0,16*K);return whole_};
// The same in the size of a small colour display, 128 dots wide: every dot is the middle of the 8 x 8 below it
const half=[2,4,8].map(n=>[newCanvas(W/n,64*K/n),W/n]),COLOUR=['dots','tft','tft8'];F.isTft=look=>COLOUR.includes(look);
F.tft=(draw,words,look)=>{let from=F.picture(draw,words),h=words?64*K:H;for(const[c,w]of movieFilters.aa?half:[half.at(-1)]){const th=(words?64:48)*w/128,g=c.getContext('2d',{willReadFrequently:true});g.globalCompositeOperation='copy';g.imageSmoothingEnabled=movieFilters.aa;g.imageSmoothingQuality='low';g.drawImage(from,0,0,from.width,h,0,0,w,th);h=th;from=c}
 const g=from.getContext('2d',{willReadFrequently:true}),im=g.getImageData(0,0,128,h);asScreen(im.data,128,h,look);g.putImageData(im,0,0);return from};
return F})();
