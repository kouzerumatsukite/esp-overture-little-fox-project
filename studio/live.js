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
// ---- The songs: the Overture, or an .esptm that the project brings, and those of its scenes ----
let songKey=null,turn=0,buffer=null;const packed_={},areas={};
function space(words,name){const a=areas[name]||(areas[name]={at:0,held:0}),need=words*4;if(need>a.held){a.at=x.memory.buffer.byteLength;x.memory.grow(Math.ceil(need/65536));a.held=x.memory.buffer.byteLength-a.at}return a.at}
L.read=(file,rows)=>ESPTM.load(file,rows);                          // throws if it is not one
const fileOf=k=>k==='main'?J.song||null:(J.songs||[]).find(q=>q.id===k)||null,inStory=s=>(J.story||[]).some(l=>{const m=l.match(/^scene\s+\S+\s+(\S+)/);return m&&m[1].replace(/^overture\//,'')===STORY.slug(s.name)});
L.alone=s=>!!(s&&s.once&&STORY.songOf(J,s)&&!inStory(s));           // a scene that is not in the story, but has a song: then only that one plays
function song(){if(!J)return;const one=tab==='scene'&&L.alone(S),parts=one?[{beat:0,song:STORY.songOf(J,S)}]:STORY.music(J),waits=one?[]:STORY.rests(J),key=JSON.stringify([one?1:0,waits,parts.map(p=>{const f=fileOf(p.song);return[p.beat,f?f.id+'|'+f.rows:'']})]);if(key===songKey||!x)return;songKey=key;L.stop();L.songBad='';
 const names=[...new Set(parts.map(p=>p.song))],songs=names.map(n=>{const f=fileOf(n);if(!f)return null;const k=f.id+'|'+f.rows;try{return packed_[k]||(packed_[k]=L.read(f.file,f.rows))}catch(e){L.songBad=e.message;return null}});L.solo=one;L.songs=songs;L.song=songs[0];
 beats=STORY.beatsOf(parts,n=>songs[names.indexOf(n)]?songs[names.indexOf(n)].beats:D.beats,waits);L.beats=beats;L.parts=parts.map(p=>({...p,name:fileOf(p.song)?fileOf(p.song).name:'Overture for a Small Fox'}));L.load=songs.some(Boolean)||parts.length>1?[]:D.load;
 // in the memory of the C code: the beats, where songs begin, a Song struct for each, and what the songs are made of
 const n=beats.length,cues=parts.slice(1).map(p=>[Math.round(p.ms/STEP),65536|names.indexOf(p.song),0]).concat(waits.flatMap(q=>[[Math.round(beats[q.from]/STEP),524289,0],[Math.round(beats[q.to]/STEP),524288,0]])).sort((a,b)=>a[0]-b[0]).flat(),head=n+cues.length+names.length*20,size=head+songs.reduce((a,q)=>a+(q?q.words.length:0),0),at=space(size,'songs'),u=new Uint32Array(x.memory.buffer,at,size),list=n+cues.length;
 // Match gen.py's packed clock for drawing. Keep the original timestamps
 // for sound, scene origins and the editor. Python rounds ties to even.
 const unit=beats.at(-1)<260000?4:16;
 const clockBeats=beats.map(b=>{
   const t=b/unit,lo=Math.floor(t);
   return unit*(t-lo===.5?lo+(lo&1):Math.round(t));
 });
 // A custom song can have cues closer than the chip's clock resolution.
 u.set(clockBeats.some((b,i)=>i&&b<=clockBeats[i-1])?beats.map(Math.round):clockBeats);
 u.set(cues,n);let to_=head;
 songs.forEach((q,i)=>{if(!q){u.fill(0,list+i*20,list+i*20+20);return}const from_=to_;u.set(q.words,from_);u.set(q.song(w=>at+(from_+w)*4),list+i*20);to_+=q.words.length});x.live_beat_table(at,n-1);x.live_cues(at+n*4,cues.length/3);
 TOTAL=L.total=many();L.done=0;L.peaks=new Uint8Array(TOTAL);buffer=null;wave=new Float32Array(TOTAL*480);x.live_start(at+list*4);src=null;const t=++turn;setTimeout(()=>listen(t))}
// ---- Sounds: a bank of macros. The page renders each of them once and mixes them with the song, which on the chip is done by engine/sounds.c ----
let bank_={key:'',q:null},rung=[];const rings=new Map;
function bank(){const s=J&&J.sfx,k=s?s.id:'';if(bank_.key!==k){bank_={key:k,q:null};rings.clear();if(s)try{bank_.q=ESPTM.bank(s.file)}catch(e){L.songBad=e.message}}return bank_.q}
L.sounds=()=>{const q=bank();return q?q.list:[]};L.soundOf=ref=>L.sounds().find(q=>q.slug===ref)||null;
function ring_(h){const q=bank(),k=[h.macro,h.note,h.vol,h.len,h.next,h.rest].join();let w=rings.get(k);if(w)return w;const at=space(20+q.words.length,'bank'),u=new Uint32Array(x.memory.buffer,at,20+q.words.length);u.set(q.song(n=>at+(20+n)*4));u.set(q.words,20);w=new Float32Array((h.len+h.rest)*480);x.live_try(at,h.macro,h.note,h.vol);
 for(let i=0;i<h.len+h.rest;i++){if(i===h.len)x.live_try_on(h.next);const s=new Int16Array(x.memory.buffer,x.live_try_block(),480);for(let j=0;j<480;j++)w[i*480+j]=s[j]/32768}if(rings.size>300)rings.clear();rings.set(k,w);return w}
L.blocks=hits=>x&&hits.length?STORY.blocks(hits,L.sounds()):[];
L.hits=()=>{L.write();return L.tale&&!L.solo?L.blocks(STORY.hits(L.tale,J)):[]};             // of the whole show
L.hitsOf=(s,fires=s.fires)=>L.blocks(STORY.sceneHits(s,fires).filter(h=>h.t<s.len).map(h=>({...h,ms:h.t*1000})).sort((a,b)=>a.ms-b.ms));   // of one scene, from its start
function mix_(w,hits,skip=0){for(const h of hits){const r=ring_(h),o=(h.at-skip)*480,n=Math.min(r.length,(h.end-h.at)*480,w.length-o);for(let i=Math.max(0,-o);i<n;i++)w[o+i]+=r[i]}return w}
// The song, with its quiet moments
function quiet_(w){const l=L.tale?STORY.hushes(L.tale):[];if(!l.length)return w;w=w.slice();let v=1;l.forEach((q,i)=>{const a=q.at*480,b=Math.min(w.length,i+1<l.length?l[i+1].at*480:w.length),to=q.loud/256,n=q.blocks*480,v0=v;for(let k=a;k<b;k++){v=k-a<n?v0+(to-v0)*(k-a)/n:to;w[k]*=v}});return w}
const context=()=>{ctx=ctx||new AudioContext();ctx.resume();return ctx};
L.ring=(hits,ms=0,at)=>{if(!hits.length||!x)return;try{context();if(at===undefined)at=ctx.currentTime;for(const h of hits){const s0=h.at*STEP,s1=h.end*STEP;if(s1<=ms)continue;const w=ring_(h),b=ctx.createBuffer(1,w.length,Math.round(RATE));b.copyToChannel(w,0);const n=ctx.createBufferSource();n.buffer=b;n.connect(ctx.destination);n.start(at+Math.max(0,s0-ms)/1000,Math.max(0,ms-s0)/1000);n.stop(at+(s1-ms)/1000);rung.push(n)}}catch(e){}};
L.hear=(ref,note=STORY.NOTE,vol=1,long=0)=>{for(const n of rung)try{n.stop()}catch(e){}rung=[];L.ring(L.blocks([{ref,note,vol,long,ms:0}]))};
L.shape=ref=>{const h=L.blocks([{ref,note:STORY.NOTE,vol:1,long:0,ms:0}])[0];return h?ring_(h):new Float32Array(1)};
L.sound48=()=>{if(L.done<TOTAL)return false;const h=L.hits();const s=quiet_(wave);return{wave:h.length?mix_(s===wave?s.slice():s,h):s,rate:RATE}};
L.only=(hits,sec)=>({wave:mix_(new Float32Array(Math.ceil(sec*1000/STEP)*480),hits),rate:RATE});
L.partAt=ms=>(L.parts||[]).filter(p=>p.ms<=ms+1).at(-1)||{name:'',song:'main'};
L.voices=()=>{const o=[],q=L.songs&&L.songs[[...new Set(L.parts.map(p=>p.song))].indexOf(L.partAt(now*STEP).song)];if(x)for(let v=0;v<(q?q.voices:16);v++){const q=x.live_voice(now,v);o.push([q&255,q>>8])}return o};
function listen(t){if(t!==turn)return;const end=performance.now()+(node||clock?5:14);while(L.done<TOTAL&&performance.now()<end){const s=new Int16Array(x.memory.buffer,x.live_sound(),480),o=L.done*480;let p=0;for(let i=0;i<480;i++){const v=s[i];wave[o+i]=v/32768;if(v>p)p=v;else if(-v>p)p=-v}L.peaks[L.done++]=Math.min(255,p>>6)}if(L.done<TOTAL)setTimeout(()=>listen(t));else for(const f of L.heard)f()}L.heard=[];
// ---- The story, into the tables that the C code reads ----
L.write=()=>{if(!J)return;song();const lines=J.story||[],text=(J.sfx?J.sfx.id:'')+'\n'+lines.join('\n');if(text===src&&L.tale)return;if(!D)return;let q;try{q=STORY.read(lines,beats,D.letters,L.sounds())}catch(e){L.error=e;src=null;return}L.error=null;src=text;L.tale=q;if(!x)return;
 const u=new Uint32Array(x.memory.buffer,x.live_space(),x.live_room()),base=x.live_space();let n=0;const put=l=>{if(n+l.length>u.length)throw Error('too long');const a=n;for(const v of l)u[n++]=v>>>0;return a},words=l=>base+put(STORY.packed(l))*4;
 try{const says=q.says.map(s=>[...s.slice(0,7),words(s[7])]),shouts=q.shouts.map(s=>[...s.slice(0,6),words(s[6])]);[says,shouts,q.effects,q.walk,q.heavens,q.shows.map(s=>[Math.round(s.from*256),Math.round(s.to*256),s.how,Math.round(s.beats*256)])].forEach((l,i)=>x.live_table(i,put(l.flat()),l.length))}catch(e){L.error=Error('This story is too long for the preview');L.tale=null;src=null}};
L.showOf=s=>{L.write();const n=STORY.slug(s.name);return L.tale?L.tale.shows.find(q=>q.name===n||q.name==='overture/'+n)||null:null};L.sceneOf=q=>q&&J.scenes.find(s=>STORY.slug(s.name)===q.name.replace(/^overture\//,''))||null;
let now=0;L.part=which=>{const q=L.tale.shows[which],s=L.sceneOf(q),ms=Math.floor((now+1)*STEP);if(!s)return;let t=(ms-L.ms(q.from))/1000;if(q.fit)t=clamp((L.beat(ms)-q.from)/(q.to-q.from),0,.9999)*s.len;Tabs.scene.compose(s,Math.max(0,t))};
L.filter=()=>{if(x?.live_filter)x.live_filter((movieFilters.bi?1:0)|(movieFilters.aa?2:0));if(x?.live_dither)x.live_dither(glassy.dither?1:0)};
L.picture=(block,bits)=>{L.write();L.filter();now=block;return new Uint8Array(x.memory.buffer,x.live_picture(block,bits),8192)};      // all of the demo, 128 x 64
L.scene=(s,t,ms,story,bits)=>{L.write();L.filter();now=L.block(ms);x.live_begin(now);Tabs.scene.compose(s,t);if(story)x.live_story(now);return new Uint8Array(x.memory.buffer,x.live_lit(bits,story?1:0),8192)};
L.hook=(h,age,a)=>{if(x&&x.live_hook)x.live_hook(h,Math.max(0,Math.round(age)),...['x','y','start','speed','size','turn','visible','mirror'].map(k=>Math.round(a[k])),...a.value.map(Math.round))};   // demo_hook() of overture/scenes.c. Older live-data.js has none
L.pixels=()=>new Uint8Array(x.memory.buffer,x.live_px(),6144);
L.item=(it,q,m,size,turn,c)=>x.live_item(it.k==='art'?L.art(it.ref):-1,it.k==='art'?0:demoLayerNumber(it.ref),Math.round(m[4]*256),Math.round(m[5]*256),Math.round(size*256),Math.round(turn*16),Math.round(q.o*255),it.k==='art'?(q.f||0)+(it.start||0)+(it.beat?0:Math.floor(q.at*(it.speed||0)+1e-6)):it.start||0,(it.rep?1:0)|(it.beat?2:0)|(it.aside?4:0)|(it.breath?8:0),Math.round((it.speed||0)*100),q.mir?1:0,Math.round(q.x*256),Math.round(c.x*256),Math.round(c.y*256),Math.round((c.z||0)*1024),Math.round(c.s*256),Math.round(clamp(q.flash||0,0,1)*255),Math.round((1-clamp(q.alpha??1,0,1))*255));
// What the display shows, as a canvas: `top` rows of yellow, then blue. lit = light, 0 to 255
const can=newCanvas(128,64),cc=can.getContext('2d'),im=cc.createImageData(128,64),EYE=Uint8Array.from({length:256},(_,i)=>Math.round((i/255)**(1/2.2)*255));
L.canvas=(lit,grey)=>{const d=im.data;for(let i=0;i<8192;i++){const g=EYE[lit[i]],o=i*4;if(i<2048){d[o]=g;d[o+1]=g*.84;d[o+2]=g*.25}else if(grey){d[o]=d[o+1]=d[o+2]=g}else{d[o]=g*.52;d[o+1]=g*.85;d[o+2]=g}d[o+3]=255}cc.putImageData(im,0,0);return can};
const thumbs={};L.thumb=n=>()=>{const i=L.art(n),[,w,h,f]=L.arts[i],c=newCanvas(w,h);if(!x)return c;let g=thumbs[n];if(!g){g=c.getContext('2d').createImageData(w,h);for(let y=0;y<h;y++)for(let k=0;k<w;k++){const v=x.live_dot(i,f>4?1:0,k,y),o=(y*w+k)*4,e=(v&15)*17;g.data[o]=e*.52+30;g.data[o+1]=e*.8+20;g.data[o+2]=e;g.data[o+3]=(v>>4)*17}thumbs[n]=g}c.getContext('2d').putImageData(g,0,0);return c};
L.solid=(n,f,k,y)=>{const a=L.arts[L.art(n)];return!!a&&x.live_dot(L.art(n),((f%a[3])+a[3])%a[3],k,y)>63};
// ---- Playing. The sound is the clock, if there is one ----
L.last=0;L.play=(ms,hits)=>{L.stop();from=ms;clock=performance.now();if(!L.sound)return;try{context();let b=L.tale&&L.tale.quiet.length?null:buffer;if(!b){b=ctx.createBuffer(1,wave.length,Math.round(RATE));const s=L.solo?wave:quiet_(wave);b.copyToChannel(s,0);if(L.done>=TOTAL&&s===wave)buffer=b}node=ctx.createBufferSource();node.buffer=b;node.connect(ctx.destination);at0=ctx.currentTime;node.start(at0,Math.max(0,ms/1000));L.ring(hits||L.hits(),ms,at0)}catch(e){node=null}};
L.stop=()=>{if(clock&&!L.solo)L.last=L.time();for(const n of rung)try{n.stop()}catch(e){}rung=[];if(node){try{node.stop()}catch(e){}node.disconnect()}node=clock=null};L.time=()=>node&&ctx.state==='running'?from+Math.max(0,ctx.currentTime-at0-(ctx.outputLatency||0))*1000:from+(clock?performance.now()-clock:0);L.playing=()=>!!clock;L.heardNow=()=>!!node&&ctx.state==='running';
L.setSound=on=>{L.sound=on;try{localStorage.setItem('fox-studio-sound',on?'on':'off')}catch(e){}if(clock)L.play(L.time())};
return L})();
