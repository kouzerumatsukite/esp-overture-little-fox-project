// Fox studio: the demo as the chip shows it on a colour TFT, engine/tft.c in JavaScript. The same shades of the demo, the same colours and
// the same 2 x 2 pattern, dot for dot, on the whole panel with its dark edge. Build it for the chip with TFT=ili9341 or TFT=st7735 ./build.sh.
'use strict';
const TftChip=(()=>{
const LOOKS=[[0x0A0314,0xFFF0DA,0xFFD65C],[0x000000,0x85D9FF,0xFFD640],[0x000000,0xFFFFFF,0xFFFFFF]],RANK=[1,5,7,3],
 PANELS={'chip-ili9341':[320,240,2],'chip-st7735':[160,128,1]},tables=[],cans={};
const channel=(a,b,v,steps,e)=>Math.min(steps,Math.floor((8*(a*255+(b-a)*v)*steps+e*65025)/(8*65025)));
const rgb=(from,to,v,e)=>[channel(from>>16&255,to>>16&255,v,31,e)*255/31|0,channel(from>>8&255,to>>8&255,v,63,e)*255/63|0,channel(from&255,to&255,v,31,e)*255/31|0];
function table(look){const key=look*2+(glassy.dither?1:0);if(tables[key])return tables[key];const[from,to,w]=LOOKS[look],t=RANK.map(e=>{const a=new Uint8Array(768);for(let v=0;v<256;v++)a.set(rgb(from,to,v,glassy.dither?e:4),v*3);return a});
 return tables[key]={t,dark:rgb(from,from,0,4),words:rgb(w,w,0,4)}}
// Exactly the device's fixed-point, edge-clamped interpolation of luma.
function smooth(px,x,y,s){const u=Math.max(0,Math.min(127*256,Math.floor((2*x+1)*128/s)-128)),v=Math.max(0,Math.min(47*256,Math.floor((2*y+1)*128/s)-128)),i=u>>8,j=v>>8,f=u&255,g=v&255,r=Math.min(i+1,127),b=Math.min(j+1,47),a=px[j*128+i]*(256-f)+px[j*128+r]*f,c=px[b*128+i]*(256-f)+px[b*128+r]*f;return Math.floor((a*(256-g)+c*g+32768)/65536)}
const T={isChip:look=>look in PANELS,size:look=>PANELS[look]};
// lit: what Live.picture() gives, for the 16 rows of words. The shades come from the demo itself, Live.pixels(), as the eye sees them
T.canvas=(look,colours,lit)=>{const[w,h,s]=PANELS[look],q=table(colours%LOOKS.length),px=Live.pixels(),x0=(w-128*s)/2,y0=(h-64*s)/2;
 let c=cans[look];if(!c){c=cans[look]=newCanvas(w,h);c.im=c.getContext('2d').createImageData(w,h)}const d=c.im.data;
 for(let y=0,o=0;y<h;y++)for(let x=0;x<w;x++,o+=4){const across=x-x0,row=y-y0;let p=q.dark;
  if(across>=0&&across<128*s&&row>=0&&row<64*s){const sx=across/s|0,sy=row/s|0;if(sy<16)p=lit[sy*128+sx]?q.words:q.dark;else{const t=q.t[(across&1)|(row&1)<<1],i=(movieFilters.tft&&s>1?smooth(px,across,row-16*s,s):px[(sy-16)*128+sx])*3;d[o]=t[i];d[o+1]=t[i+1];d[o+2]=t[i+2];d[o+3]=255;continue}}
  d[o]=p[0];d[o+1]=p[1];d[o+2]=p[2];d[o+3]=255}
 c.getContext('2d').putImageData(c.im,0,0);return c};
return T})();
