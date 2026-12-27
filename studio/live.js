// Fox studio: the demo itself, running in the page. live-data.js holds overture/scenes.c, its pictures and the song as WebAssembly. The song
// is played through once, faster than you hear it; after that every moment of the show can be drawn at once.
'use strict';
const Live=(()=>{
const D=window.LIVE_DATA||null,STEP=9.984,RATE=480/STEP*1000;let beats=D?D.beats:[0,1000],TOTAL=1;const many=()=>Math.min(60500,Math.ceil(beats.at(-1)/STEP)+400);TOTAL=many();
const L={ready:false,failed:'',done:0,total:TOTAL,beats,arts:D?D.arts:[],load:D?D.load:[],tale:null,song:null,songBad:'',peaks:new Uint8Array(1),error:null,sound:true};try{L.sound=localStorage.getItem('fox-studio-sound')!=='off'}catch(e){}
let x=null,wave=null,going=null,src=null,ctx=null,node=null,from=0,at0=0,clock=null;const wait=[];
L.ms=b=>{const n=beats.length-1;if(b>=n)return beats[n]+(b-n)*1024;const i=Math.max(0,Math.floor(b));return beats[i]+(beats[i+1]-beats[i])*(Math.max(0,b)-i)};
L.beat=ms=>{const n=beats.length-1;if(ms>=beats[n])return n+(ms-beats[n])/1024;let a=0,b=n;while(b-a>1){const m=a+b>>1;beats[m]<=ms?a=m:b=m}return a+Math.max(0,ms-beats[a])/(beats[a+1]-beats[a])};
L.block=ms=>clamp(Math.floor(ms/STEP),0,TOTAL-1);L.art=n=>L.arts.findIndex(a=>a[0]===n);L.x=()=>x;
L.start=()=>going||(going=(async()=>{if(!D)throw Error('live-data.js is missing. Run studio/make-live.sh');
 const raw=Uint8Array.from(atob(D.wasm),c=>c.charCodeAt(0)),bytes=await new Response(new Blob([raw]).stream().pipeThrough(new DecompressionStream('gzip'))).arrayBuffer();
 const m=await WebAssembly.instantiate(bytes,{env:{studio_picture:(px,s,b,which)=>L.part(which),...Full.env}});x=m.instance.exports;D.wasm='';Full.bind(x);L.ready=true;src=null;songKey=null;L.write();for(const f of wait)f()})().catch(e=>{L.failed=e.message;for(const f of wait)f()}));
L.when=f=>{L.ready||L.failed?f():wait.push(f);L.start()};
// ---- The song: the Overture, or an .esptm that the project brings ----
let songKey=null,turn=0,ground=0,held=0,buffer=null;const packed_={};
function space(words){const need=words*4;if(need>held){const at=x.memory.buffer.byteLength;x.memory.grow(Math.ceil(need/65536));ground=at;held=x.memory.buffer.byteLength-at}return ground}
L.read=(file,rows)=>ESPTM.load(file,rows);                          // throws if it is not one
function song(){const s=J&&J.song||null,key=s?s.id+'|'+s.rows:'';if(key===songKey||!x)return;songKey=key;L.stop();let q=null;L.songBad='';if(s)try{q=packed_[key]||(packed_[key]=L.read(s.file,s.rows))}catch(e){L.songBad=e.message}
 beats=q?q.beats:D.beats;L.beats=beats;L.song=q;L.load=s?[]:D.load;const n=beats.length,all=[...beats.map(b=>Math.round(b)),...(q?q.words:[])],at=space(all.length),u=new Uint32Array(x.memory.buffer,at,all.length);u.set(all);x.live_beat_table(at,n-1);
 if(q)new Uint32Array(x.memory.buffer,x.live_song(),20).set(q.song(w=>at+(n+w)*4));TOTAL=L.total=many();L.done=0;L.peaks=new Uint8Array(TOTAL);buffer=null;wave=new Float32Array(TOTAL*480);x.live_start(q?1:0);src=null;const t=++turn;setTimeout(()=>listen(t))}
L.sound48=()=>L.done>=TOTAL&&{wave,rate:RATE};
L.voices=()=>{const o=[];if(x)for(let v=0;v<(L.song?L.song.voices:16);v++){const q=x.live_voice(now,v);o.push([q&255,q>>8])}return o};
function listen(t){if(t!==turn)return;const end=performance.now()+(node||clock?5:14);while(L.done<TOTAL&&performance.now()<end){const s=new Int16Array(x.memory.buffer,x.live_sound(),480),o=L.done*480;let p=0;for(let i=0;i<480;i++){const v=s[i];wave[o+i]=v/32768;if(v>p)p=v;else if(-v>p)p=-v}L.peaks[L.done++]=Math.min(255,p>>6)}if(L.done<TOTAL)setTimeout(()=>listen(t));else for(const f of L.heard)f()}L.heard=[];
// ---- The story, into the tables that the C code reads ----
L.write=()=>{if(!J)return;song();const lines=J.story||[],text=lines.join('\n');if(text===src&&L.tale)return;if(!D)return;let q;try{q=STORY.read(lines,beats,D.letters)}catch(e){L.error=e;src=null;return}L.error=null;src=text;L.tale=q;if(!x)return;
 const u=new Uint32Array(x.memory.buffer,x.live_space(),x.live_room()),base=x.live_space();let n=0;const put=l=>{if(n+l.length>u.length)throw Error('too long');const a=n;for(const v of l)u[n++]=v>>>0;return a},words=l=>base+put(STORY.packed(l))*4;
 try{const says=q.says.map(s=>[...s.slice(0,7),words(s[7])]),shouts=q.shouts.map(s=>[...s.slice(0,6),words(s[6])]);[says,shouts,q.effects,q.walk,q.heavens,q.shows.map(s=>[Math.round(s.from*256),Math.round(s.to*256),s.how,Math.round(s.beats*256)])].forEach((l,i)=>x.live_table(i,put(l.flat()),l.length))}catch(e){L.error=Error('This story is too long for the preview');L.tale=null;src=null}};
L.showOf=s=>{L.write();const n=STORY.slug(s.name);return L.tale?L.tale.shows.find(q=>q.name===n||q.name==='overture/'+n)||null:null};L.sceneOf=q=>q&&J.scenes.find(s=>STORY.slug(s.name)===q.name.replace(/^overture\//,''))||null;
let now=0;L.part=which=>{const q=L.tale.shows[which],s=L.sceneOf(q),ms=Math.floor((now+1)*STEP);if(!s)return;let t=(ms-L.ms(q.from))/1000;if(q.fit)t=clamp((L.beat(ms)-q.from)/(q.to-q.from),0,.9999)*s.len;Tabs.scene.compose(s,Math.max(0,t))};
L.picture=(block,bits)=>{L.write();now=block;return new Uint8Array(x.memory.buffer,x.live_picture(block,bits),8192)};      // all of the demo, 128 x 64
L.scene=(s,t,ms,story,bits)=>{L.write();now=L.block(ms);x.live_begin(now);Tabs.scene.compose(s,t);if(story)x.live_story(now);return new Uint8Array(x.memory.buffer,x.live_lit(bits,story?1:0),8192)};
L.pixels=()=>new Uint8Array(x.memory.buffer,x.live_px(),6144);
L.item=(it,q,m,size,turn)=>x.live_item(it.k==='art'?L.art(it.ref):-1,it.k==='art'?0:DEMO_LAYERS.findIndex(l=>l.id===it.ref),Math.round(m[4]*256),Math.round(m[5]*256),Math.round(size*256),Math.round(turn*16),Math.round(q.o*255),it.k==='art'?(q.f||0)+(it.start||0)+(it.beat?0:Math.floor(q.at*(it.speed||0)+1e-6)):it.start||0,(it.rep?1:0)|(it.beat?2:0)|(it.aside?4:0)|(it.breath?8:0),Math.round((it.speed||0)*100),q.mir?1:0);
// What the display shows, as a canvas: `top` rows of yellow, then blue. lit = light, 0 to 255
const can=newCanvas(128,64),cc=can.getContext('2d'),im=cc.createImageData(128,64),EYE=Uint8Array.from({length:256},(_,i)=>Math.round((i/255)**(1/2.2)*255));
L.canvas=(lit,grey)=>{const d=im.data;for(let i=0;i<8192;i++){const g=EYE[lit[i]],o=i*4;if(i<2048){d[o]=g;d[o+1]=g*.84;d[o+2]=g*.25}else if(grey){d[o]=d[o+1]=d[o+2]=g}else{d[o]=g*.52;d[o+1]=g*.85;d[o+2]=g}d[o+3]=255}cc.putImageData(im,0,0);return can};
const thumbs={};L.thumb=n=>()=>{const i=L.art(n),[,w,h,f]=L.arts[i],c=newCanvas(w,h);if(!x)return c;let g=thumbs[n];if(!g){g=c.getContext('2d').createImageData(w,h);for(let y=0;y<h;y++)for(let k=0;k<w;k++){const v=x.live_dot(i,f>4?1:0,k,y),o=(y*w+k)*4,e=(v&15)*17;g.data[o]=e*.52+30;g.data[o+1]=e*.8+20;g.data[o+2]=e;g.data[o+3]=(v>>4)*17}thumbs[n]=g}c.getContext('2d').putImageData(g,0,0);return c};
L.solid=(n,f,k,y)=>{const a=L.arts[L.art(n)];return!!a&&x.live_dot(L.art(n),((f%a[3])+a[3])%a[3],k,y)>63};
// ---- Playing. The sound is the clock, if there is one ----
L.play=ms=>{L.stop();from=ms;clock=performance.now();if(!L.sound)return;try{ctx=ctx||new AudioContext();ctx.resume();let b=buffer;if(!b){b=ctx.createBuffer(1,wave.length,Math.round(RATE));b.copyToChannel(wave,0);if(L.done>=TOTAL)buffer=b}node=ctx.createBufferSource();node.buffer=b;node.connect(ctx.destination);at0=ctx.currentTime;node.start(0,Math.max(0,ms/1000))}catch(e){node=null}};
L.stop=()=>{if(node){try{node.stop()}catch(e){}node.disconnect()}node=clock=null};L.time=()=>node&&ctx.state==='running'?from+Math.max(0,ctx.currentTime-at0-(ctx.outputLatency||0))*1000:from+(clock?performance.now()-clock:0);L.playing=()=>!!clock;L.heardNow=()=>!!node&&ctx.state==='running';
L.setSound=on=>{L.sound=on;try{localStorage.setItem('fox-studio-sound',on?'on':'off')}catch(e){}if(clock)L.play(L.time())};
return L})();
