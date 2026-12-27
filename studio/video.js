// Fox studio: videos with music. The browser's own encoders make the picture and the sound, as fast as they can and not in real time; the MP4
// around them is written here. Nothing is sent anywhere, and no library is needed.
'use strict';
const Mp4=(()=>{
const u32=v=>[v>>>24&255,v>>>16&255,v>>>8&255,v&255],u16=v=>[v>>8&255,v&255],str=s=>[...s].map(c=>c.charCodeAt(0)),box=(t,...k)=>{const b=k.flat(1),n=b.length+8,o=new Uint8Array(n);o.set(u32(n));o.set(str(t),4);o.set(b,8);return Array.from(o)},full=(t,v,f,...k)=>box(t,[v,f>>16&255,f>>8&255,f&255],...k);
const runs=l=>{const o=[];for(const v of l){const q=o.at(-1);if(q&&q[1]===v)q[0]++;else o.push([1,v])}return o},MATRIX=[65536,0,0,0,65536,0,0,0,0x40000000].flatMap(u32);
const desc=(tag,b)=>[tag,128,128,128|b.length>>7,b.length&127,...b];
// video: {w,h,codec,description,color,scale,list:[{data,key,at,long}]}, times in units of `scale`. audio the same with rate, channels and skip
function write(video,audio){
 const tracks=[video,...(audio&&audio.list.length?[audio]:[])],MS=1000,length=t=>t.list.reduce((a,s)=>a+s.long,0)/t.scale;
 // a second of picture, a second of sound, and so on
 const chunks=[];for(const t of tracks){t.chunks=[];let now=0,c=null;for(const s of t.list){const k=Math.floor(now/t.scale);if(!c||c.k!==k){c={t,k,list:[],size:0};t.chunks.push(c);chunks.push(c)}c.list.push(s);c.size+=s.data.byteLength;now+=s.long}}chunks.sort((a,b)=>a.k-b.k||tracks.indexOf(a.t)-tracks.indexOf(b.t));
 const entry=t=>{if(t===video){const conf=t.codec.startsWith('avc')?box('avcC',[...t.description]):t.codec.startsWith('vp09')?full('vpcC',1,0,[0,41,8<<4|1<<1,1,1,1,0,0]):box('av1C',[...(t.description||[0x81,9,12,0])]),kind=t.codec.startsWith('avc')?'avc1':t.codec.slice(0,4);
   return box(kind,[0,0,0,0,0,0,0,1,...Array(16).fill(0),...u16(t.w),...u16(t.h),0,72,0,0,0,72,0,0,0,0,0,0,0,1,...Array(32).fill(0),0,24,255,255],conf,t.color?box('colr',str('nclx'),[...u16(t.color[0]),...u16(t.color[1]),...u16(t.color[2]),t.color[3]?128:0]):[],box('pasp',u32(1),u32(1)))}
  const head=[0,0,0,0,0,0,0,1,...Array(8).fill(0),...u16(t.channels),0,16,0,0,0,0,...u32(t.rate*65536)];if(t.codec==='opus'){const d=t.description,v=d&&d.length>=19?new DataView(d.buffer,d.byteOffset):null;return box('Opus',head,box('dOps',[0,t.channels,...u16(v?v.getUint16(10,true):t.skip),...u32(48000),...u16(0),0]))}
  const asc=[...t.description];return box('mp4a',head,full('esds',0,0,desc(3,[0,1,0,...desc(4,[64,21,0,0,0,...u32(t.bitrate),...u32(t.bitrate),...desc(5,asc)]),...desc(6,[2])])))};
 const moov=at0=>{let at=at0;for(const c of chunks){c.at=at;at+=c.size}const big=at>0xffffffff,total=Math.max(...tracks.map(length));
  const trak=(t,i)=>{const n=t.list.length,isV=t===video,long=t.list.reduce((a,s)=>a+s.long,0);let dts=0;const off=t.list.map(s=>{const o=s.at-dts;dts+=s.long;return o}),shifted=isV&&off.some(o=>o!==0),keys=t.list.map((s,k)=>s.key?k+1:0).filter(Boolean),stsc=[];t.chunks.forEach((c,k)=>{if(!stsc.length||stsc.at(-1)[1]!==c.list.length)stsc.push([k+1,c.list.length])});
   const shown=Math.round((long-(t.skip||0))/t.scale*MS);
   return box('trak',full('tkhd',0,3,u32(0),u32(0),u32(i+1),u32(0),u32(shown),Array(8).fill(0),[0,0,0,isV?0:1,isV?0:1,0,0,0],MATRIX,u32(isV?t.w*65536:0),u32(isV?t.h*65536:0)),t.skip?box('edts',full('elst',0,0,u32(1),u32(shown),u32(t.skip),[0,1,0,0])):[],
    box('mdia',full('mdhd',0,0,u32(0),u32(0),u32(t.scale),u32(long),[0x55,0xc4,0,0]),full('hdlr',0,0,u32(0),str(isV?'vide':'soun'),Array(12).fill(0),str(isV?'Picture':'Sound'),[0]),
     box('minf',isV?full('vmhd',0,1,Array(8).fill(0)):full('smhd',0,0,[0,0,0,0]),box('dinf',full('dref',0,0,u32(1),full('url ',0,1))),
      box('stbl',full('stsd',0,0,u32(1),entry(t)),(l=>full('stts',0,0,u32(l.length),l.flatMap(([a,b])=>[...u32(a),...u32(b)])))(runs(t.list.map(s=>s.long))),shifted?(l=>full('ctts',1,0,u32(l.length),l.flatMap(([a,b])=>[...u32(a),...u32(b)])))(runs(off)):[],isV&&keys.length<n?full('stss',0,0,u32(keys.length),keys.flatMap(u32)):[],
       full('stsc',0,0,u32(stsc.length),stsc.flatMap(([a,b])=>[...u32(a),...u32(b),...u32(1)])),full('stsz',0,0,u32(0),u32(n),t.list.flatMap(s=>u32(s.data.byteLength))),big?full('co64',0,0,u32(t.chunks.length),t.chunks.flatMap(c=>[...u32(Math.floor(c.at/2**32)),...u32(c.at>>>0)])):full('stco',0,0,u32(t.chunks.length),t.chunks.flatMap(c=>u32(c.at)))))))};
  return box('moov',full('mvhd',0,0,u32(0),u32(0),u32(MS),u32(Math.round(total*MS)),u32(65536),[1,0,0,0],Array(8).fill(0),MATRIX,Array(24).fill(0),u32(tracks.length+1)),...tracks.map(trak))};
 const ftyp=box('ftyp',str('isom'),u32(512),str('isomiso2'+(video.codec.startsWith('avc')?'avc1':'')+'mp41')),first=ftyp.length+moov(0).length+16,head=moov(first),bytes=chunks.reduce((a,c)=>a+c.size,0),size=bytes+16;
 return new Blob([new Uint8Array(ftyp),new Uint8Array(head),new Uint8Array([0,0,0,1,...str('mdat'),...u32(Math.floor(size/2**32)),...u32(size>>>0)]),...chunks.flatMap(c=>c.list.map(s=>s.data))],{type:'video/mp4'})}
return{write}})();
const Video=(()=>{
const breath=()=>new Promise(o=>{const c=new MessageChannel;c.port1.onmessage=()=>{c.port1.close();o()};c.port2.postMessage(0)}),bytes=c=>{const b=new Uint8Array(c.byteLength);c.copyTo(b);return b};
const ready=()=>typeof VideoEncoder!=='undefined';
async function codec(w,h,fps,bitrate){for(const c of ['avc1.64002a','avc1.640033','avc1.4d002a','avc1.4d0033','avc1.42002a','avc1.420033','vp09.00.51.08','av01.0.12M.08'])for(const mode of ['quality','realtime'])try{const q={codec:c,width:w,height:h,framerate:fps,bitrate,latencyMode:mode,...(c.startsWith('avc')?{avc:{format:'avc'}}:{})};if((await VideoEncoder.isConfigSupported(q)).supported)return q}catch(e){}return null}
async function voice(channels){if(typeof AudioEncoder==='undefined')return null;for(const c of ['mp4a.40.2','opus'])try{const q={codec:c,sampleRate:48000,numberOfChannels:channels,bitrate:192000};if((await AudioEncoder.isConfigSupported(q)).supported)return q}catch(e){}return null}
// The sound at 48000 Hz, a part of it, as loud as it may be, and with soft ends
async function at48(wave,rate,from,long,loud){const n=Math.ceil(long*48000),o=new OfflineAudioContext(1,n,48000),b=o.createBuffer(1,wave.length,Math.round(rate));b.copyToChannel(wave,0);const s=o.createBufferSource();s.buffer=b;s.connect(o.destination);s.start(0,from);const d=(await o.startRendering()).getChannelData(0);let most=0;for(const v of d)most=Math.max(most,Math.abs(v));const g=loud&&most?Math.min(8,.9/most):1;for(let i=0;i<n;i++)d[i]*=g*Math.min(1,(from>0?(i+1)/480:1),(n-i)/2400);return d}
const COLOR={bt709:1,bt470bg:5,smpte170m:6,'iec61966-2-1':13,rgb:0,bt2020:9,linear:8};
// o: w, h, fps as [ticks a second, ticks a picture], count, draw(i, context), bitrate, sound {wave, rate, from, loud}, progress(share), stop() = give up?
async function make(o){
 const[scale,step]=o.fps,fps=scale/step,cv=typeof OffscreenCanvas!=='undefined'?new OffscreenCanvas(o.w,o.h):newCanvas(o.w,o.h),c=cv.getContext('2d',{alpha:false}),conf=await codec(o.w,o.h,fps,o.bitrate);if(!conf)throw Error('This browser has no encoder for this size');
 const video={w:o.w,h:o.h,codec:conf.codec,scale,list:[]};let bad=null;const enc=new VideoEncoder({output(k,m){const d=m&&m.decoderConfig;if(d){if(d.description)video.description=new Uint8Array(ArrayBuffer.isView(d.description)?d.description.buffer.slice(d.description.byteOffset,d.description.byteOffset+d.description.byteLength):d.description.slice(0));const s=d.colorSpace;if(s&&s.matrix)video.color=[COLOR[s.primaries]??1,COLOR[s.transfer]??1,COLOR[s.matrix]??1,!!s.fullRange]}video.list.push({data:bytes(k),key:k.type==='key',at:Math.round(k.timestamp*scale/1e6/step)*step,long:step})},error(e){bad=e}});enc.configure(conf);
 let audio=null;
 try{for(let i=0;i<o.count;i++){if(bad)throw bad;if(o.stop&&o.stop()){const e=Error('Stopped');e.stopped=true;throw e}o.draw(i,c);let f;try{f=new VideoFrame(cv,{timestamp:Math.round(i*step*1e6/scale),duration:Math.round(step*1e6/scale)})}catch(e){throw e.name==='SecurityError'?Error('A page that was opened from a folder may not film the full art. Choose OLED, or run "python3 -m http.server" in the folder of the project and open localhost:8000/studio'):e}enc.encode(f,{keyFrame:i%100===0});f.close();while(enc.encodeQueueSize>6&&!bad)await new Promise(r=>setTimeout(r,2));if(i%4===0){o.progress&&o.progress(i/o.count);await breath()}}
  await enc.flush();if(bad)throw bad;
  if(o.sound){const a=await voice(1);if(a){const pcm=await at48(o.sound.wave,o.sound.rate,o.sound.from,o.count/fps,o.sound.loud);audio={codec:a.codec,scale:48000,rate:48000,channels:1,bitrate:a.bitrate,skip:a.codec==='opus'?312:1024,list:[]};const ae=new AudioEncoder({output(k,m){const d=m&&m.decoderConfig;if(d&&d.description)audio.description=new Uint8Array(ArrayBuffer.isView(d.description)?d.description.buffer.slice(d.description.byteOffset,d.description.byteOffset+d.description.byteLength):d.description.slice(0));audio.list.push({data:bytes(k),key:true,at:0,long:a.codec==='opus'?Math.round((k.duration||20000)*.048):1024})},error(e){bad=e}});ae.configure(a);
   for(let i=0;i<pcm.length;i+=9600){const d=pcm.slice(i,i+9600),f=new AudioData({format:'f32-planar',sampleRate:48000,numberOfFrames:d.length,numberOfChannels:1,timestamp:Math.round(i/.048),data:d});ae.encode(f);f.close();if(i%96000===0)await breath()}await ae.flush();ae.close();if(bad)throw bad}}
 }finally{if(enc.state!=='closed')enc.close()}
 return{blob:Mp4.write(video,audio),codec:video.codec,sound:audio&&audio.codec}}
return{ready,make}})();
