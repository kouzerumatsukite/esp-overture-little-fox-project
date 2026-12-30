// Film actual full-art Studio via the existing video dialog, served over HTTP.
import {createRequire} from 'node:module';
import fs from 'node:fs';
import path from 'node:path';
const puppeteer=createRequire(path.join(process.env.FOX_NODE || process.cwd(),'x.js'))('puppeteer');
const out=process.argv[2], url=process.argv[3] || 'http://127.0.0.1:8765/studio/';
const browser=await puppeteer.launch({headless:true,protocolTimeout:600000,args:['--no-sandbox','--disable-dev-shm-usage','--autoplay-policy=no-user-gesture-required']});
try {
  const p=await browser.newPage();
  p.on('pageerror',e=>console.error('Studio:',e.message));
  p.on('console',m=>{ if(m.type()==='error') console.error('Studio console:',m.text()); });
  await p.goto(url,{waitUntil:'load'});
  await p.waitForFunction(()=>document.body.dataset.ready==='1',{timeout:120000});
  await p.evaluate(()=>{
    setTab('show');
    $('hvideo').click(); $('vlook').value='full'; $('vsize').value='720';
    $('vgood').value='.05'; $('vgo').click();
  });
  // Avoid a single long-running Runtime.callFunctionOn request.
  // Poll via short evaluations and expose actual encoder progress to CI.
  const deadline=Date.now()+30*60*1000;
  for (;;) {
    const status=await p.evaluate(()=>({done:!$('vdone').hidden,bad:!$('vbad').hidden,progress:$('vsay').textContent}));
    if(status.done||status.bad) break;
    if(Date.now()>deadline) throw Error('Studio full-art encoding timed out: '+status.progress);
    console.log('Studio:',status.progress);
    await new Promise(r=>setTimeout(r,10000));
  }
  const result=await p.evaluate(async()=>{
    if($('vdone').hidden) throw Error($('vbad').textContent);
    window.ciFilm=await (await fetch($('vplay').src)).blob();
    return {size:window.ciFilm.size,description:$('vis').textContent};
  });
  console.log(result);
  const fd=fs.openSync(out,'w');
  try {
    for(let off=0;off<result.size;off+=1024*1024){
      const encoded=await p.evaluate(async(off)=>{
        return await new Promise((resolve,reject)=>{const r=new FileReader();r.onload=()=>resolve(r.result.split(',')[1]);r.onerror=reject;r.readAsDataURL(window.ciFilm.slice(off,off+1024*1024));});
      },off);
      fs.writeSync(fd,Buffer.from(encoded,'base64'));
    }
  } finally {fs.closeSync(fd);}
  if(fs.statSync(out).size!==result.size)throw Error('Studio download truncated');
}finally{await browser.close();}
