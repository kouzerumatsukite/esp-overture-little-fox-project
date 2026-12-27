// Fox studio: reads the story of the demo, the lines `say`, `shout`, `effect`, `walk`, `sky` and `scene`. The page and studio/build.mjs both use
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
const RE={say:/^say\s+([\d.]+)-([\d.]+)\s+(\w+)\s+(\S+) (.*)$/,shout:/^shout\s+([\d.]+)-([\d.]+)\s+(\w+)\s+(\d+)\s+(-?\d+)\s+(-?\d+)\s+(.+)$/,effect:line(`effect ${N} (\\w+) ${I} ${I}`),walk:line(`walk ${N} ${N}(?:\\s+(\\w+))?`),sky:line(`sky ([\\d.]+)-([\\d.]+) (\\w+) ${I} ${I} ${I} ${I} (\\d+) (\\d+)`),scene:/^scene\s+([\d.]+)-([\d.]+)\s+([\w./-]+)((?:\s+[\w.]+)*)\s*$/,fire:/^fire\s+([\d.]+)\s+([\w-]+)((?:\s+\w+=-?[\d.]+)*)\s*$/};
const EXAMPLE={say:'say 50-56 kouzy laughing Flowers! | Hills!',shout:'shout 48-51 pop 256 64 12 WOW!',effect:'effect 60 gleam 72 18',walk:'walk 65 13 run',sky:'sky 48-104 sun 104 22 66 8 256 256',scene:'scene 32-48 gates blend 3',fire:'fire 50 hello x=20'};
function read(text,beats,letters){
 const says=[],shouts=[],effects=[],walk=[],heavens=[],shows=[],fires=[],rows=[],CODE={};[...letters.letters].forEach((c,i)=>CODE[c]=i+1);
 const ms=b=>{b=Math.min(Math.max(b,0),beats.length-1);const i=Math.min(Math.floor(b),beats.length-2);return beats[i]+(beats[i+1]-beats[i])*(b-i)};
 (Array.isArray(text)?text:text.split('\n')).forEach((l,k)=>{const n=k+1,no=m=>{const e=Error(`line ${n}: ${m}`);e.line=n;throw e},one=(o,k,what)=>{const v=Array.isArray(o)?o.indexOf(k):k in o?o[k]:-1;if(v===-1)no(`there is no ${what} "${k}". There is: ${(Array.isArray(o)?o:Object.keys(o)).join(' ')}`);return v},b256=v=>Math.round(+v*256);
  const big=t=>{t=[...t.toUpperCase().replace(/\.\.\./g,'…')];for(const c of t)if(!CODE[c])no(`the big letters have no "${c}"`);return[t.map(c=>CODE[c]),t.reduce((a,c)=>a+letters.widths[CODE[c]-1],0)]},ascii=t=>[...t].map(c=>{const v=c.charCodeAt(0);if(v<32||v>126)no(`the small letters have no "${c}"`);return v});
  l=l.replace(/\r$/,'');if(!l.trim()||l[0]===';')return;const kind=l.match(/^\w*/)[0],re=RE[kind];if(!re)no(`"${kind||l}" is not one of: ${Object.keys(RE).join(' ')}`);const m=l.match(re);if(!m)no('write it like this: '+EXAMPLE[kind]);
  if(m[2]&&(kind==='say'||kind==='shout'||kind==='sky'||kind==='scene')&&!(+m[1]<+m[2]))no('it ends before it begins');rows.push({line:n,kind,from:+m[1],to:kind==='effect'||kind==='walk'||kind==='fire'?+m[1]:+m[2],text:kind==='say'?m[5]:kind==='shout'?m[7]:kind==='effect'?m[2]:kind==='walk'?'tile '+m[2]:m[3]||m[2],who:kind==='say'?m[3]:''});
  if(kind==='walk')walk.push([b256(m[1]),Math.round(+m[2]*16+8),m[3]?one(WAYS,m[3],'way'):walk.length?walk.at(-1)[2]:0]);
  else if(kind==='sky')heavens.push([b256(m[1]),b256(m[2]),one(HEAVENS,m[3],'thing in the sky'),...m.slice(4,10).map(Number)]);
  else if(kind==='effect')effects.push([b256(m[1]),one(EFFECT,m[2],'effect'),+m[3],+m[4]]);
  else if(kind==='say'){
   const who=one(WHO,m[3],'speaker'),[face,pose]=who===2?one(KOUZY,m[4],'face of Kouzy'):who===3?one(CUTIE,m[4],'face of CutieDot'):who>3?one(FRIEND,m[4],'face'):[0,null],port=who>3?(who-4)*2+face:face;
   let t=who?m[5].trim():m[5].trimEnd();t=t.split('|').map((p,i)=>!who&&!i?p.trimEnd():p.trim()).join('\n');if(!who&&!t.startsWith(' '.repeat(12)))t=t.split('\n').map(p=>p.trim()).join('\n');
   let style=who===0?'still':who===1?'fade':MOOD[m[4]]||'still',large=0;const q=t.match(/^\[([\w ]+)\] ?/);if(q){for(const w of q[1].trim().split(/\s+/))w==='big'?large=1:style=w;t=t.slice(q[0].length)}
   const p0=b256(m[1]),p1=b256(m[2]),look=one(STYLES,style,'style')|large<<8,f=pose===null?0:pose+1;let pages;
   if(large){const[c,wide]=big(t);if(wide>126)no(`${wide} pixels wide, but there are 126`);pages=[c]}else{pages=t.split('\n').map(ascii);for(const p of pages)if(p.length>27)no(`"${String.fromCharCode(...p)}" is too long for a frame`)}
   const sum=pages.reduce((a,p)=>a+p.length+8,0);let at=p0;pages.forEach((p,k)=>{const end=k===pages.length-1?p1:at+Math.floor((p1-p0)*(p.length+8)/sum);says.push([at,end,who,port,f,look,(k>0?1:0)|(k<pages.length-1?2:0),p]);at=end})}   // longer pages get more time
  else if(kind==='shout'){const[c,wide]=big(m[7].trim()),style=one(STYLES,m[3],'style');shouts.push([b256(m[1]),b256(m[2]),style,+m[4],+m[5]-(m[3]==='marquee'?0:Math.floor(wide*+m[4]/512)),+m[6],c])}
  else if(kind==='scene'){const w=m[4].trim().split(/\s+/).filter(Boolean),much=w.filter(q=>/^[\d.]+$/.test(q)),how=w.filter(q=>HOWS.includes(q)),odd=w.find(q=>!much.includes(q)&&!how.includes(q)&&q!=='fit');if(odd)no(`"${odd}" is not fit, a number of beats, or one of: ${HOWS.join(' ')}`);shows.push({line:n,from:+m[1],to:+m[2],name:m[3],fit:w.includes('fit'),how:HOWS.indexOf(how[0]||'blend'),beats:+(much[0]||2)})}
  else fires.push({line:n,beat:+m[1],trigger:m[2],args:Object.fromEntries(m[3].trim().split(/\s+/).filter(Boolean).map(q=>{const[k,v]=q.split('=');return[k,+v]}))})});
 const bad=(l,m)=>{const e=Error(`line ${l}: ${m}`);e.line=l;throw e};shows.sort((a,b)=>a.from-b.from);shows.forEach((q,i)=>{if(i&&shows[i-1].to>q.from)bad(q.line,`begins before the scene of line ${shows[i-1].line} ends`);q.fires=[];q.ms=ms(q.from)});
 for(const f of fires){const q=shows.find(q=>q.from<=f.beat&&f.beat<q.to);if(!q)bad(f.line,`no scene is on at beat ${f.beat}`);q.fires.push({...f,ms:ms(f.beat)-q.ms})}
 const by=(l,...k)=>l.sort((a,b)=>{for(const i of k)if(a[i]!==b[i])return a[i]-b[i];return 0});by(walk,0,1);by(effects,0,1,2,3);if(!walk.length)walk.push([0,8,0]);
 return{says,shouts,effects,walk,heavens,shows,rows,ms}}
// Four letters to a word, and a 0 at the end
const packed=b=>{b=[...b];do b.push(0);while(b.length%4);const o=[];for(let i=0;i<b.length;i+=4)o.push((b[i]|b[i+1]<<8|b[i+2]<<16|b[i+3]<<24)>>>0);return o};
return{read,packed,slug,HOWS,STYLES,WHO,EFFECT,HEAVENS,WAYS,KOUZY,CUTIE}})();
