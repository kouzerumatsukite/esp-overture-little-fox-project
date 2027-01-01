// Fox studio: reads the story of the demo, the lines `say`, `shout`, `effect`, `sfx`, `walk`, `sky` and `scene`. The page and studio/build.mjs both use
// this. readStory(text, beats, letters) gives lists of numbers in the order of the structs in story-types.h, or throws "line N: what is wrong".
'use strict';
var STORY=(()=>{
const list=s=>s.split(' '),index=l=>Object.fromEntries(l.map((n,i)=>[n,i]));
const WHO=list('none voice kouzy cutiedot vixen rabbit badger deer owl squirrel raccoon mouse');
// a face: its portrait, and the pose of whoever says it while standing still (null = keeps standing as before)
const KOUZY={calm:[0,0],laughing:[1,1],excited:[2,8],smug:[3,3],asleep:[4,null],surprised:[5,2],sad:[6,7],angry:[7,5],scared:[8,4],curious:[9,6],crying:[10,7],shy:[11,9],sleepy:[12,10],shocked:[13,2],jumping:[1,11]},
 CUTIE=Object.fromEntries(list('waving laughing surprised loving curious worried winking determined starry shy sleepy jumping').map((n,i)=>[n,[i,i]])),FRIEND={calm:[0,null],laughing:[1,null]},
 EFFECT={star:0,glint:6,sparkle:12,sparkles:13,gleam:14,heart:15,note:16,notes:17,shooting:18,rain:19,wisps:20,burst:21,ring:22,halo:23},
 STYLES=list('still wave bounce shake tremble drop slide fade sink pop marquee float'),
 MOOD={laughing:'bounce',excited:'bounce',smug:'wave',asleep:'fade',surprised:'drop',sad:'sink',angry:'shake',scared:'tremble',curious:'wave',crying:'sink',shy:'fade',sleepy:'fade',shocked:'drop',jumping:'bounce',waving:'bounce',loving:'wave',worried:'tremble',winking:'wave',determined:'shake',starry:'bounce'},   // how a face talks
 HEAVENS=list('newmoon halfmoon waxing fullmoon waning oldmoon cloudlet cloud bigcloud streaks darkcloud wisp star bluestar redstar constellation comet nightmoon sun sunset eclipse cloudymoon saturn aurora'),WAYS=list('walk trot run flee'),
 HOWS=list('none fall tiles iris paw rise dissolve mirrors star wipe blend');      // as in engine/draw.h
const slug=n=>n.toLowerCase().replace(/[^a-z0-9]+/g,'-').replace(/^-|-$/g,''),N='(-?\\d+(?:\\.\\d+)?)',I='(-?\\d+)',line=s=>new RegExp('^'+s.replace(/ /g,'\\s+')+'\\s*$');
const RE={say:/^say\s+([\d.]+)-([\d.]+)\s+(\w+)\s+(\S+) (.*)$/,shout:/^shout\s+([\d.]+)-([\d.]+)\s+(\w+)\s+(\d+)\s+(-?\d+)\s+(-?\d+)\s+(.+)$/,effect:line(`effect ${N} (\\w+) ${I} ${I}`),sfx:line(`sfx ${N} (\\S+)(?: ([A-Ga-g][#b]?-?[1-6]|\\d+))?(?: (\\d+)%)?`),walk:line(`walk ${N} ${N}(?:\\s+(\\w+))?`),sky:line(`sky ([\\d.]+)-([\\d.]+) (\\w+) ${I} ${I} ${I} ${I} (\\d+) (\\d+)`),scene:/^scene\s+([\d.]+)-([\d.]+)\s+([\w./-]+)((?:\s+[\w.]+)*)\s*$/,fire:/^fire\s+([\d.]+)\s+([\w-]+)((?:\s+\w+=-?[\d.]+)*)\s*$/};
const EXAMPLE={say:'say 50-56 kouzy laughing Flowers! | Hills!',shout:'shout 48-51 pop 256 64 12 WOW!',effect:'effect 60 gleam 72 18',sfx:'sfx 60 jump C-4 80%',walk:'walk 65 13 run',sky:'sky 48-104 sun 104 22 66 8 256 256',scene:'scene 32-48 gates blend 3',fire:'fire 50 hello x=20'};
function read(text,beats,letters,sounds){
 const strikes=[],says=[],shouts=[],effects=[],walk=[],heavens=[],shows=[],fires=[],rows=[],CODE={};[...letters.letters].forEach((c,i)=>CODE[c]=i+1);
 const ms=b=>{b=Math.min(Math.max(b,0),beats.length-1);const i=Math.min(Math.floor(b),beats.length-2);return beats[i]+(beats[i+1]-beats[i])*(b-i)};
 (Array.isArray(text)?text:text.split('\n')).forEach((l,k)=>{const n=k+1,no=m=>{const e=Error(`line ${n}: ${m}`);e.line=n;throw e},one=(o,k,what)=>{const v=Array.isArray(o)?o.indexOf(k):k in o?o[k]:-1;if(v===-1)no(`there is no ${what} "${k}". There is: ${(Array.isArray(o)?o:Object.keys(o)).join(' ')}`);return v},b256=v=>Math.round(+v*256);
  const big=t=>{t=[...t.toUpperCase().replace(/\.\.\./g,'…')];for(const c of t)if(!CODE[c])no(`the big letters have no "${c}"`);return[t.map(c=>CODE[c]),t.reduce((a,c)=>a+letters.widths[CODE[c]-1],0)]},ascii=t=>[...t].map(c=>{const v=c.charCodeAt(0);if(v<32||v>126)no(`the small letters have no "${c}"`);return v});
  l=l.replace(/\r$/,'');if(!l.trim()||l[0]===';')return;const kind=l.match(/^\w*/)[0],re=RE[kind];if(!re)no(`"${kind||l}" is not one of: ${Object.keys(RE).join(' ')}`);const m=l.match(re);if(!m)no('write it like this: '+EXAMPLE[kind]);
  if(m[2]&&(kind==='say'||kind==='shout'||kind==='sky'||kind==='scene')&&!(+m[1]<+m[2]))no('it ends before it begins');rows.push({line:n,kind,from:+m[1],to:kind==='effect'||kind==='walk'||kind==='fire'||kind==='sfx'?+m[1]:+m[2],text:kind==='sfx'?m[2]:kind==='say'?m[5]:kind==='shout'?m[7]:kind==='effect'?m[2]:kind==='walk'?'tile '+m[2]:m[3]||m[2],who:kind==='say'?m[3]:''});
  if(kind==='walk')walk.push([b256(m[1]),Math.round(+m[2]*16+8),m[3]?one(WAYS,m[3],'way'):walk.length?walk.at(-1)[2]:0]);
  else if(kind==='sky')heavens.push([b256(m[1]),b256(m[2]),one(HEAVENS,m[3],'thing in the sky'),...m.slice(4,10).map(Number)]);
  else if(kind==='sfx'){const l=(sounds||[]).filter(q=>!q.only);if(!l.length)no('this show has no sounds yet. Open some with the button Song');if(!l.some(q=>q.slug===m[2]))no(`there is no sound "${m[2]}". There is: ${l.map(q=>q.slug).join(' ')}`);strikes.push({beat:+m[1],ref:m[2],note:m[3]?noteOf(m[3]):NOTE,vol:m[4]?Math.min(1,+m[4]/100):1})}
  else if(kind==='effect')effects.push([b256(m[1]),one(EFFECT,m[2],'effect'),+m[3],+m[4]]);
  else if(kind==='say'){
   const who=one(WHO,m[3],'speaker'),[face,pose]=who===2?one(KOUZY,m[4],'face of Kouzy'):who===3?one(CUTIE,m[4],'face of CutieDot'):who>3?one(FRIEND,m[4],'face'):[0,null],port=who>3?(who-4)*2+face:face;
   let t=who?m[5].trim():m[5].trimEnd();t=t.split('|').map((p,i)=>!who&&!i?p.trimEnd():p.trim()).join('\n');if(!who&&!t.startsWith(' '.repeat(12)))t=t.split('\n').map(p=>p.trim()).join('\n');
   let style=who===0?'still':who===1?'fade':MOOD[m[4]]||'still',large=0;const q=t.match(/^\[([\w ]+)\] ?/);if(q){for(const w of q[1].trim().split(/\s+/))w==='big'?large=1:style=w;t=t.slice(q[0].length)}
   const p0=b256(m[1]),p1=b256(m[2]),look=one(STYLES,style,'style')|large<<8,f=pose===null?0:pose+1;let pages;
   if(large){const[c,wide]=big(t);if(wide>126)no(`${wide} pixels wide, but there are 126`);pages=[c]}else{pages=t.split('\n').map(ascii);for(const p of pages)if(p.length>27)no(`"${String.fromCharCode(...p)}" is too long for a frame`)}
   const sum=pages.reduce((a,p)=>a+p.length+8,0);let at=p0;pages.forEach((p,k)=>{const end=k===pages.length-1?p1:at+Math.floor((p1-p0)*(p.length+8)/sum);says.push([at,end,who,port,f,look,(k>0?1:0)|(k<pages.length-1?2:0),p]);at=end;const u=says.at(-2),w=says.at(-1);if(u&&!k&&!large&&!who&&!u[2]&&u[1]===w[0]&&u[5]===w[5]&&w[7].length>u[7].length&&u[7].every((c,i)=>c===w[7][i])){u[6]|=8;w[6]|=4}})}   // "Tip." and then "Tip. Toe.": the line goes on   // longer pages get more time
  else if(kind==='shout'){const[c,wide]=big(m[7].trim()),style=one(STYLES,m[3],'style');shouts.push([b256(m[1]),b256(m[2]),style,+m[4],+m[5]-(m[3]==='marquee'?0:Math.floor(wide*+m[4]/512)),+m[6],c])}
  else if(kind==='scene'){const w=m[4].trim().split(/\s+/).filter(Boolean),much=w.filter(q=>/^[\d.]+$/.test(q)),how=w.filter(q=>HOWS.includes(q)),odd=w.find(q=>!much.includes(q)&&!how.includes(q)&&q!=='fit');if(odd)no(`"${odd}" is not fit, a number of beats, or one of: ${HOWS.join(' ')}`);shows.push({line:n,from:+m[1],to:+m[2],name:m[3],fit:w.includes('fit'),how:HOWS.indexOf(how[0]||'blend'),beats:+(much[0]||2)})}
  else fires.push({line:n,beat:+m[1],trigger:m[2],args:Object.fromEntries(m[3].trim().split(/\s+/).filter(Boolean).map(q=>{const[k,v]=q.split('=');return[k,+v]}))})});
 const bad=(l,m)=>{const e=Error(`line ${l}: ${m}`);e.line=l;throw e};shows.sort((a,b)=>a.from-b.from);shows.forEach((q,i)=>{if(i&&shows[i-1].to>q.from)bad(q.line,`begins before the scene of line ${shows[i-1].line} ends`);q.fires=[];q.ms=ms(q.from)});
 for(const f of fires){const q=shows.find(q=>q.from<=f.beat&&f.beat<q.to);if(!q)bad(f.line,`no scene is on at beat ${f.beat}`);q.fires.push({...f,ms:ms(f.beat)-q.ms})}
 const by=(l,...k)=>l.sort((a,b)=>{for(const i of k)if(a[i]!==b[i])return a[i]-b[i];return 0});by(walk,0,1);by(effects,0,1,2,3);if(!walk.length)walk.push([0,8,0]);
 return{says,shouts,effects,walk,heavens,shows,strikes,rows,ms}}
// ---- Music: it goes on from scene to scene, until one of them brings another song (scene.song = the id of one of J.songs, or 'main') ----
const NOTE=144,TONES={c:0,d:2,e:4,f:5,g:7,a:9,b:11},noteOf=t=>{if(/^\d+$/.test(t))return Math.min(255,+t);const m=/^([a-g])([#b]?)-?([1-6])$/i.exec(t);return Math.min(255,Math.max(0,((+m[3]-1)*12+TONES[m[1].toLowerCase()]+(m[2]==='#'?1:m[2]?-1:0))*4))},
 noteName=v=>['C-','C#','D-','D#','E-','F-','F#','G-','G#','A-','A#','B-'][Math.floor(v/4)%12]+(Math.floor(v/48)+1);
const sceneNamed=(J,n)=>J.scenes.find(s=>slug(s.name)===n.replace(/^overture\//,''))||null,songOf=(J,s)=>!s||!s.song?null:s.song==='main'?'main':(J.songs||[]).some(q=>q.id===s.song)?s.song:null;
function music(J){const o=[{beat:0,song:'main'}],l=(J.story||[]).map(l=>l.match(RE.scene)).filter(Boolean).sort((a,b)=>a[1]-b[1]);for(const m of l){const k=songOf(J,sceneNamed(J,m[3])),b=Math.round(+m[1]);if(!k||k===o.at(-1).song)continue;if(b<=o.at(-1).beat)o.at(-1).song=k;else o.push({beat:b,song:k})}return o}
// The beats of the whole show in ms, out of the beats of its songs. Also notes down at which ms every song begins
function beatsOf(parts,own){const o=[];for(const p of parts){const l=own(p.song);p.ms=0;if(p.beat){while(o.length<=p.beat)o.push(o.at(-1)+(o.at(-1)-o.at(-2)||500));p.ms=o[p.beat];o.length=p.beat}for(const v of l)o.push(p.ms+v)}return o}
// ---- Sounds: when, which, how high and how loud, from the lines of the story and from the scenes ----
function sceneHits(s,fires){const o=[];for(const it of s.items){if(it.k!=='sfx'||it.off)continue;const hit=(k,t,v)=>o.push({t,ref:it.ref,note:Math.round(k.x),vol:k.o*v,long:it.long||0});if(!it.trig){for(const k of it.keys)hit(k,k.t,1);continue}const g=s.triggers.find(g=>g.id===it.trig);if(!g)continue;
  const l=fires.filter(f=>f.trig===g.id).sort((a,b)=>a.t-b.t);l.forEach((f,i)=>{const a={...g.args,...f.args},pace=Math.max(.01,(a.speed??100)/100);for(const k of it.keys)if((!g.hold||k.t<g.hold)&&(!l[i+1]||f.t+k.t/pace<l[i+1].t))hit(k,f.t+k.t/pace,Math.max(0,(a.visible??100)/100))})}return o}
function hits(tale,J){const o=tale.strikes.map(q=>({...q,ms:tale.ms(q.beat),long:0}));for(const q of tale.shows){const s=sceneNamed(J,q.name);if(!s||!s.items.some(i=>i.k==='sfx'))continue;const end=tale.ms(q.to),mine=q.fires.map(f=>({trig:(s.triggers.find(g=>slug(g.name)===slug(f.trigger)||g.name.toLowerCase()===f.trigger.toLowerCase())||{}).id,t:f.ms/1000,args:f.args})),turn=s.len*1000;
  for(let n=0,from=q.ms;from<end;n++,from+=turn){for(const h of sceneHits(s,mine.length?n?[]:mine:s.fires)){if(!mine.length&&h.t>=s.len)continue;const at=q.fit?tale.ms(q.from+h.t/s.len*(q.to-q.from)):from+h.t*1000;if(at<end)o.push({...h,ms:at})}if(s.once||q.fit)break}}return o.sort((a,b)=>a.ms-b.ms)}
// The same in blocks of 10 ms, with the lengths. Three can sound at once: a fourth one takes the place of the one that is over first
const BLOCK=9.984,ROOMS=3;
function blocks(hits,list){const room=Array(ROOMS).fill(null),o=[];for(const h of hits){const i=list.findIndex(q=>q.slug===h.ref);if(i<0||h.vol<=0)continue;const q=list[i],r=q.next>=0?list[q.next]:null,len=v=>Math.min(6000,Math.max(1,Math.floor(v/BLOCK+1e-6))),e={...h,macro:i,at:Math.round(h.ms/BLOCK),len:len(h.long?h.long*1000:q.ms),next:r?q.next:-1,rest:r?len(r.ms):0,vol:Math.max(1,Math.min(15,Math.round(h.vol*15)))};e.end=e.at+e.len+e.rest;
  let v=0;const until=k=>room[k]&&room[k].end>e.at?room[k].end-(room[k].at+room[k].len>e.at?room[k].rest:0):0;for(let k=1;k<ROOMS;k++)if(until(k)<until(v))v=k;if(room[v]&&room[v].end>e.at)room[v].end=e.at;room[v]=e;o.push(e)}return o}
// Four letters to a word, and a 0 at the end
const packed=b=>{b=[...b];do b.push(0);while(b.length%4);const o=[];for(let i=0;i<b.length;i+=4)o.push((b[i]|b[i+1]<<8|b[i+2]<<16|b[i+3]<<24)>>>0);return o};
return{read,packed,slug,music,beatsOf,hits,sceneHits,blocks,songOf,NOTE,noteOf,noteName,HOWS,STYLES,WHO,EFFECT,HEAVENS,WAYS,KOUZY,CUTIE}})();
