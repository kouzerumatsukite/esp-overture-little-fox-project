// Fox studio: packs the pictures of a scene for a chip. Only what the scene uses goes in, cut to its edges, and the same picture only once.
'use strict';
function packArt(s,id,its,rigs,maps,pics,o){
 const fine=o.fine,grey=o.grey,list=[],seen=new Map,blocks=new Map,hist=new Map;let raw=0;
 const put=(l,key)=>{                                              // a look, as small as the chip keeps it
  if(seen.has(key))return seen.get(key);const t=tiny(l,fine),d=px(t),W=t.can.width,H=t.can.height;let x0=W,y0=H,x1=-1,y1=-1;for(let y=0;y<H;y++)for(let x=0;x<W;x++)if(d[(y*W+x)*4+3]>=128){x0=Math.min(x0,x);x1=Math.max(x1,x);y0=Math.min(y0,y);y1=Math.max(y1,y)}
  if(x1<0){seen.set(key,-1);return-1}const w=x1-x0+1,h=y1-y0+1,v=new Uint16Array(w*h);                                   // 0 see-through; else 1 + light, or 0x10000 - colour, below
  const c=new Int32Array(w*h).fill(-1);for(let y=0;y<h;y++)for(let x=0;x<w;x++){const i=((y+y0)*W+x+x0)*4;if(d[i+3]<128)continue;if(grey)c[y*w+x]=1+Math.round(level(d[i],d[i+1],d[i+2])*254);else{const q=(d[i]>>3)<<11|(d[i+1]>>2)<<5|d[i+2]>>3;c[y*w+x]=q;hist.set(q,(hist.get(q)||0)+1)}}
  raw+=w*h;const same=w+'x'+h+':'+c.join();let b=blocks.get(same);if(!b)blocks.set(same,b={c,at:0});const n=list.push({b,w,h,ox:t.ox-x0,oy:t.oy-y0,k:t.k})-1;seen.set(key,n);return n};
 // rigs: every step is a list of placed parts, measured from the feet, in dots
 const steps_=[0],placed_=[],i16=v=>clamp(Math.round(v),-32768,32767)&0xffff,word=(a,b)=>(i16(a)|i16(b)<<16)>>>0;
 const rigFrom=rigs.map(r=>{const rig=J.rigs.find(q=>q.id===r),from=steps_.length-1;if(!rig){steps_.push(placed_.length);return from}const f=[1/DOT,0,0,1/DOT,-CW/2/DOT,-Tabs.scene.floorOf(rig)/DOT];for(const st of steps(rig)){for(const p of parts(rig,st[2])){const q=st[2][p.id],n=put(p.l,[q.img,Math.round(q.b||0),pivot(rig,q.img),(pic(q.img)||{}).gen].join('|'));if(n<0)continue;const z=p.l.k/list[n].k,m=mul(mul(f,p.m),[z,0,0,z,0,0]);placed_.push([word(m[0]*4096,m[1]*4096),word(m[2]*4096,m[3]*4096),word(m[4]*64,m[5]*64),(n|Math.round(clamp(p.a,0,1)*255)<<16)>>>0])}steps_.push(placed_.length)}return from});
 // maps: metatiles are taken apart into plain tiles, and the layers come out in the same order of drawing
 const mapRows=maps.map((ref,n)=>{const m=mapById(ref);if(!m)return null;const kinds=[],flat=[],cover=new Map,walk=(q,X,Y,f,deep)=>{for(const l of q.layers)if(!l.off)for(let y=0;y<q.h;y++)for(let x=0;x<q.w;x++){let c=cellId(q,l,f?q.w-1-x:x,y);if(!c)continue;const F=f!==c.endsWith('|m'),sx=X+x,sy=Y+y;c=plainId(c);if(c.startsWith('m:')){const z=mapById(c.slice(2));if(z&&deep<8)walk(z,f?sx-z.w+1:sx,sy,F,deep+1);continue}if(P[c]&&sx>=0&&sy>=0&&sx<m.w&&sy<m.h)add(c,sx,sy,F)}},grids=[];
  function add(c,x,y,F){const p=P[c],[a,b,w,h]=placed(p,F),pad=TILE*Math.ceil(Math.max(-a,-b,w,h,TILE)/TILE),key='tile|'+c+'|'+(p.gen||0);let k=kinds.findIndex(q=>q.c===c);if(k<0){const can=newCanvas(pad*2+TILE,pad*2+TILE),[u,v]=placed(p,false);can.getContext('2d',{willReadFrequently:true}).drawImage(p.can,pad+u,pad+v,w,h);const t=put({can,w:can.width,h:can.height,ox:pad,oy:pad,k:TK},key);k=kinds.push({c,t})-1}if(kinds[k].t<0)return;
   let lay=0;const cells=[];for(let j=Math.floor((y*TILE+b)/TILE);j*TILE<y*TILE+b+h;j++)for(let i=Math.floor((x*TILE+a)/TILE);i*TILE<x*TILE+a+w;i++)cells.push(i+','+j);for(const q of cells)for(const e of cover.get(q)||[])lay=Math.max(lay,e.lay+((e.y<y||e.y===y&&e.x<x)?0:1));while(grids[lay]&&grids[lay][y*m.w+x])lay++;const e={x,y,lay};for(const q of cells){if(!cover.has(q))cover.set(q,[]);cover.get(q).push(e)}while(grids.length<=lay)grids.push(new Uint16Array(m.w*m.h));grids[lay][y*m.w+x]=k+1|(F?0x8000:0)}
  walk(m,0,0,false,0);const wide=kinds.length>126,bytes=[];for(const g of grids)for(const v of g){if(wide)bytes.push(v&255,v>>8);else bytes.push(v&127|(v>>15)<<7)}const ks=kinds.map(k=>list[k.t]).filter(Boolean),up=Math.max(1,...ks.map(p=>Math.ceil(p.oy/p.k/TD))),down=Math.max(0,...ks.map(p=>Math.ceil((p.h-p.oy)/p.k/TD)-1)),side=Math.max(0,...ks.map(p=>Math.ceil(Math.max(p.ox,p.w-p.ox-TD*p.k)/p.k/TD)),...ks.map(p=>Math.ceil((p.w-p.ox)/p.k/TD)-1));
  return{kinds,bytes,layers:grids.length,wide,w:m.w,h:m.h,up,down,side}});
 const pictures=pics.map(r=>{const l=look(r,0,Tabs.scene.foot(r));return l?{n:put(l,'pic|'+r+'|'+((pic(r)||{}).gen||0)),wide:Math.round(l.w/l.k*256)}:{n:-1,wide:256}});
 const ends=[],words_=its.map(i=>{if(i.k!=='text')return null;const l=Tabs.scene.words({...i,type:0},0),n=put(l,'words|'+i.id),t=n<0?null:list[n],size=i.size||8,k=4,c=newCanvas(1,1).getContext('2d'),from=ends.length;c.font=`${size*k}px "Pixelify Sans",monospace`;if(!t)return{n:-1,from,rows:0,high:1,top:0};const zx=v=>Math.round((v-l.ox)/k*t.k+t.ox);(i.text||' ').split('\n').forEach((r,y)=>{const g=[...r];g.forEach((_,j)=>ends.push(y<<12|clamp(zx(k+c.measureText(g.slice(0,j+1).join('')).width),0,4095)));ends.push(y<<12|4095)});return{n,from,count:ends.length-from,high:Math.round(size*1.15*t.k*256),top:Math.round((0-l.oy)/k*t.k*256+t.oy*256)}});
 // colours: at most 255, the see-through one aside
 let pal=[],near=null;if(!grey){const cols=[...hist.entries()].sort((a,b)=>b[1]-a[1]),rgb=q=>[(q>>11)*2.1,(q>>5&63)*1.3,(q&31)*1.6],pts=cols.map(([q,n])=>({q,n:Math.sqrt(n),p:rgb(q)}));const bg=(([r,g,b])=>(r>>3)<<11|(g>>2)<<5|b>>3)([1,3,5].map(i=>parseInt(s.bg.slice(i,i+2),16)||0));if(cols.length<=255)pal=cols.map(c=>c[0]);else{let cen=pts.slice(0,255).map(p=>p.p.slice());for(let it=0;it<7;it++){const sum=cen.map(()=>[0,0,0,0]);for(const p of pts){let m=1e9,k=0;for(let i=0;i<cen.length;i++){const c=cen[i],e=(c[0]-p.p[0])**2+(c[1]-p.p[1])**2+(c[2]-p.p[2])**2;if(e<m){m=e;k=i}}p.k=k;p.e=m;const u=sum[k];u[0]+=p.p[0]*p.n;u[1]+=p.p[1]*p.n;u[2]+=p.p[2]*p.n;u[3]+=p.n}const far=[...pts].sort((a,b)=>b.e*b.n-a.e*a.n);let f=0;cen=cen.map((c,i)=>sum[i][3]?[0,1,2].map(j=>sum[i][j]/sum[i][3]):far[f++].p.slice())}pal=cen.map(c=>clamp(Math.round(c[0]/2.1),0,31)<<11|clamp(Math.round(c[1]/1.3),0,63)<<5|clamp(Math.round(c[2]/1.6),0,31))}
  near=new Map;const pr=pal.map(rgb);for(const p of pts){let m=1e9,k=0;pr.forEach((c,i)=>{const e=(c[0]-p.p[0])**2+(c[1]-p.p[1])**2+(c[2]-p.p[2])**2;if(e<m){m=e;k=i}});near.set(p.q,k+1)}pal=[bg,...pal]}
 const data=[];for(const b of blocks.values()){b.at=data.length;for(const c of b.c)data.push(c<0?0:grey?c:near.get(c))}
 const words32=b=>{const o=[];for(let i=0;i<b.length;i+=4)o.push(((b[i]|(b[i+1]||0)<<8|(b[i+2]||0)<<16|(b[i+3]||0)<<24)>>>0));return o},hexes=a=>{let o='';for(let i=0;i<a.length;i+=16)o+='  '+a.slice(i,i+16).map(v=>'0x'+v.toString(16)).join(',')+',\n';return o||'  0\n'};
 const table=words32(data),pw=placed_.flat(),mb=mapRows.map(m=>m?words32(m.bytes):[0]),flash=(table.length+pw.length+mb.reduce((a,m)=>a+m.length,0))*4,ram=list.length*12+steps_.length*2+pal.length*2+ends.length*2+mapRows.reduce((a,m)=>a+(m?m.kinds.length*2:0),0);
 const used=[...new Set([...rigs.flatMap(r=>{const q=J.rigs.find(x=>x.id===r);return q?q.frames.flatMap(f=>q.layers.map(l=>f.p[l.id]&&f.p[l.id].img)):[]}),...mapRows.flatMap(m=>m?m.kinds.map(k=>k.c):[]),...pics].filter(Boolean))],left=order.filter(i=>!used.includes(i)).length,leftRigs=J.rigs.filter(r=>!rigs.includes(r.id)).length;
 const bgGrey=Math.round(level(...[1,3,5].map(i=>parseInt(s.bg.slice(i,i+2),16)||0))*255),flat=(a,z='0')=>a.length?a.join(', '):z;
 return{flash,ram,pictures:blocks.size,left,leftRigs,text:`
// ---- Pictures: ${blocks.size}, ${Math.ceil(flash/1024)} KB in flash, ${ram} bytes of tables. ${grey?'A byte is a shade, 0 see-through.':'A byte is a colour of the palette, 0 see-through.'} ${fine} pixel${fine>1?'s':''} for a dot. ----
// Left out, because this scene never uses them: ${left} pictures and ${leftRigs} rigs of the project.
#include "fox_art.h"
static const uint32_t ${id}_pixels[] FOX_FLASH = {
${hexes(table)}};
static const FoxPic ${id}_pics[] = {${flat(list.map(p=>`{${p.b.at}, ${p.w}, ${p.h}, ${p.ox}, ${p.oy}}`),'{0}')}};
static const uint32_t ${id}_placed[] FOX_FLASH = {
${hexes(pw)}};
static const uint16_t ${id}_steps[] = {${steps_.join(', ')}};
static const uint16_t ${id}_rig_from[] = {${flat(rigFrom)}};
${mb.map((m,i)=>`static const uint32_t ${id}_map_${i}[] FOX_FLASH = {\n${hexes(m)}};\nstatic const uint16_t ${id}_kinds_${i}[] = {${flat(mapRows[i]?mapRows[i].kinds.map(k=>k.t<0?0:k.t):[])}};`).join('\n')}
static const FoxTiles ${id}_tiles[] = {${flat(mapRows.map((m,i)=>m?`{${id}_map_${i}, ${id}_kinds_${i}, ${m.w}, ${m.h}, ${m.layers}, ${m.wide?1:0}, ${m.up}, ${m.down}, ${m.side}}`:`{${id}_map_${i}, ${id}_kinds_${i}, 0, 0, 0, 0, 0, 0, 0}`),'{0}')}};
static const FoxBig ${id}_big[] = {${flat(pictures.map(p=>`{${p.n}, ${p.wide}}`),'{0}')}};
static const uint16_t ${id}_ends[] = {${flat(ends)}};
static const FoxWords ${id}_words[] = {${flat(words_.map(w=>w&&w.count?`{${w.n}, ${w.from}, ${w.count}, ${w.high}, ${w.top}}`:'{-1, 0, 0, 1, 0}'),'{0}')}};
${grey?'':`static const uint16_t ${id}_palette[] = {${pal.map(v=>'0x'+v.toString(16)).join(', ')}};\n`}static const FoxArt ${id}_art = {${id}_pixels, ${id}_pics, ${id}_placed, ${id}_steps, ${id}_rig_from, ${id}_tiles, ${id}_big, ${id}_words, ${id}_ends, ${grey?'NULL':id+'_palette'}, ${bgGrey}, ${fine}};
`}}
