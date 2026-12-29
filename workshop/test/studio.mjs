// The TLFS Studio's files, exported and imported again in a fresh browser: does everything come back the same?
//   cd /tmp && npm i puppeteer        (once; it brings its own Chrome)
//   FOX_NODE=/tmp node workshop/test/studio.mjs
// It opens studio/index.html headless, clicks Export and drops the file on a new page, like a person would.
// Compared are the data of the project and what the studios draw: every rig frame, every map, three moments of every scene.
// Scenes of the demo are compared by their data only: their picture depends on where the music was heard last.
import { createRequire } from 'module';
import fs from 'fs';
import path from 'path';
import { fileURLToPath } from 'url';
const root = path.resolve(path.dirname(fileURLToPath(import.meta.url)), '../..'), studio = path.join(root, 'studio');
const puppeteer = createRequire(path.join(process.env.FOX_NODE || process.cwd(), 'x.js'))('puppeteer');
const browser = await puppeteer.launch({ headless: 'shell', args: ['--no-sandbox', '--allow-file-access-from-files'] });
let failed = 0, passed = 0;
const check = (what, problems) => { problems = problems.filter(Boolean); if (problems.length) { failed++; console.log('FAIL ' + what); for (const p of problems.slice(0, 12)) console.log('     ' + p) } else { passed++; console.log('ok   ' + what) } };

// ---- A page of its own, like another browser. Downloads are caught on their way out ----
async function page() {
  const p = await (await browser.createBrowserContext()).newPage();
  p.on('pageerror', e => { failed++; console.log('FAIL the page says: ' + e.message) });
  await p.evaluateOnNewDocument(() => {
    window.__got = []; const blobs = new Map, make = URL.createObjectURL, click = HTMLAnchorElement.prototype.click;
    URL.createObjectURL = x => { const u = make(x); blobs.set(u, x); return u };
    HTMLAnchorElement.prototype.click = function () { if (this.download) { __got.push({ name: this.download, blob: blobs.get(this.href) }); return } return click.call(this) };
  });
  await p.goto('file://' + path.join(studio, 'index.html')); await p.waitForFunction(() => document.body.dataset.ready === '1', { timeout: 120000 }); return p;
}
const done = p => p.browserContext().close();
const exported = (p, x) => p.evaluate(async x => {
  __got.length = 0; $('export').click(); document.querySelector(`#exports [data-x="${x}"]`).click();
  for (let i = 0; i < 200 && !__got.length; i++) await new Promise(r => setTimeout(r, 50));
  return __got[0] ? { name: __got[0].name, text: await __got[0].blob.text() } : null;
}, x);
const dropped = (p, name, data, type = 'application/json') => p.evaluate(async (name, data, type) => {
  $('note').textContent = '…'; const dt = new DataTransfer;
  dt.items.add(new File([type.startsWith('image/') ? await (await fetch(data)).blob() : data], name, { type }));
  dispatchEvent(new DragEvent('drop', { dataTransfer: dt, bubbles: true, cancelable: true }));
  for (let i = 0; i < 400 && $('note').textContent === '…'; i++) await new Promise(r => setTimeout(r, 50));
  return $('note').textContent;
}, name, data, type);
const project = p => p.evaluate(() => JSON.parse(state()));
const open = (p, button) => p.evaluate(b => $(b).click(), button);

// What the studios draw, as short digests
const looks = p => p.evaluate(async () => {
  const sum = async c => { const d = c.getContext('2d', { willReadFrequently: true }).getImageData(0, 0, c.width, c.height).data; return c.width + 'x' + c.height + ' ' + [...new Uint8Array(await crypto.subtle.digest('SHA-1', d))].slice(0, 6).map(v => v.toString(16).padStart(2, '0')).join('') };
  const o = {}, was = { ...here }, wasTab = tab, cv = newCanvas(CW, CH), c = cv.getContext('2d', { willReadFrequently: true });
  for (const r of J.rigs) { const f = []; for (const s of steps(r)) { c.setTransform(1, 0, 0, 1, 0, 0); c.clearRect(0, 0, CW, CH); draw(c, r, s[2]); f.push(await sum(cv)) } o['rig ' + r.name] = f.join(', ') + ', feet at ' + floorOf(r) }
  for (const m of J.maps) { const q = pic('m:' + m.id); o['map ' + m.name] = q ? await sum(q.can) : 'ground ' + JSON.stringify(ground(m)) }
  setTab('scene'); for (const s of J.scenes) { if (s.once) continue; here.scene = s.id; relink(); const f = []; for (const t of [0, s.len * .31, s.len * .77]) f.push(await sum(Tabs.scene.film(t, { x: 0, y: 0, w: dw(), h: dh() }))); o['scene ' + s.name] = f.join(', ') }
  Object.assign(here, was); relink(); setTab(wasTab); return o;
});
const sameLooks = (a, b) => [...new Set([...Object.keys(a), ...Object.keys(b)])].filter(k => a[k] !== b[k]).map(k => `${k}:\n       before ${a[k]}\n       after  ${b[k]}`);

// Where two values differ, keys in any order
function differ(a, b, at = '', out = []) {
  const show = v => v === undefined ? '(missing)' : JSON.stringify(v).slice(0, 100);
  if (out.length > 30) return out;
  if (a === null || b === null || typeof a !== 'object' || typeof b !== 'object' || Array.isArray(a) !== Array.isArray(b)) { if (JSON.stringify(a) !== JSON.stringify(b)) out.push(`${at || 'it'}: ${show(a)} -> ${show(b)}`); return out }
  if (Array.isArray(a) && a.length !== b.length) out.push(`${at}: ${a.length} -> ${b.length} entries`);
  for (const k of new Set([...Object.keys(a), ...Object.keys(b)])) differ(a[k], b[k], at + (Array.isArray(a) ? `[${k}]` : '.' + k), out);
  return out;
}

const firstChange = (a, b) => { let i = 0; while (i < a.length && a[i] === b[i]) i++; return `${b.length} bytes, was ${a.length}; from byte ${i}:\n       before ${JSON.stringify(a.slice(Math.max(0, i - 60), i + 60))}\n       after  ${JSON.stringify(b.slice(Math.max(0, i - 60), i + 60))}` };
// A whole project out of page A and into a new page B
async function wholeProject(what, A) {
  const before = await project(A), seen = await looks(A), file = await exported(A, 'project');
  if (!file.name.endsWith('.tlfs.json')) throw Error('expected TLFS project export: ' + file.name);
  const B = await page(), said = await dropped(B, 'legacy.fox.json', file.text), after = await project(B), now = await looks(B), again = await exported(B, 'project');
  check(`${what}: the whole project (${file.name}, ${Math.round(file.text.length / 1024)} KB) comes back with the same data`, [!/^Opened/.test(said) && 'import says: ' + said, ...differ(before, after)]);
  check(`${what}: and looks the same in every studio (${Object.keys(seen).length} rigs, maps and scenes)`, sameLooks(seen, now));
  check(`${what}: exported again, it is the same file`, [again.name !== file.name && `named ${again.name}, was ${file.name}`, again.text !== file.text && firstChange(file.text, again.text)]);
  return B;
}

// ---- 1. The projects you can open: the Overture, the little walk and an empty one ----
{
  const A = await page();
  for (const [what, button] of [['The Overture', 'overture'], ['Little walk', 'walk'], ['A new project', 'blank']]) { await open(A, button); await done(await wholeProject(what, A)) }
  await open(A, 'blank');                                         // parts put on the stage from the shelf, as the studios do it
  await A.evaluate(async () => { setTab('rig'); for (const id of order.filter(i => !i.startsWith('t:')).slice(0, 3)) Tabs.rig.put(id, {}); setTab('scene'); Tabs.scene.put(J.rigs[0].id, {}); Tabs.scene.put('t:grass-1', {}); setTab('rig') });
  await done(await wholeProject('Made from the shelf', A));
  await done(A);
}

// ---- 2. Every file in studio/projects and studio/rigs: open it, export it, open that elsewhere ----
for (const f of [...fs.readdirSync(path.join(studio, 'projects')).map(n => 'projects/' + n), ...fs.readdirSync(path.join(studio, 'rigs')).map(n => 'rigs/' + n)].filter(n => n.endsWith('.json'))) {
  const rig = f.startsWith('rigs/'), what = rig ? 'R' : 'J', text = fs.readFileSync(path.join(studio, f), 'utf8');
  const A = await page(); await open(A, 'blank'); const said = await dropped(A, path.basename(f), text);
  const mine = await A.evaluate(w => JSON.parse(JSON.stringify(eval(w))), what), seen = await looks(A), file = await exported(A, rig ? 'rig' : 'project');
  const B = await page(); await open(B, 'blank'); await dropped(B, file.name, file.text);
  const back = await B.evaluate(w => JSON.parse(JSON.stringify(eval(w))), what), now = await looks(B);
  const { maps, own, ...plain } = JSON.parse(text);
  check(`${f}: opens with what the file holds`, [!/^(Opened|Added)/.test(said) && 'import says: ' + said, ...(rig ? differ(plain, mine) : [])]);
  check(`${f}: exported and opened again, the same data and the same looks`, [...differ(mine, back), ...sameLooks(seen, now)]);
  await done(A); await done(B);
}

// ---- 3. Your own pictures, metatiles, and a rig and a map on their own ----
{
  const A = await page(); await open(A, 'walk');
  const leaf = await A.evaluate(() => { const c = newCanvas(20, 14), x = c.getContext('2d'); x.fillStyle = '#e84'; x.fillRect(2, 2, 16, 10); x.fillStyle = '#fff'; x.fillRect(5, 4, 3, 3); return c.toDataURL('image/png') });
  check('a picture dropped on the page goes on the shelf', [!/picture is on the shelf/.test(await dropped(A, 'leaf.png', leaf, 'image/png')) && 'it did not']);
  await A.evaluate(() => change(() => {
    const own = order.find(i => P[i].mine), world = J.maps[0], bush = freshMap(3, 2, 'Bush', true);
    setCell(bush, bush.layers[0], 0, 1, 't:grass-1'); setCell(bush, bush.layers[1], 1, 0, own); setCell(bush, bush.layers[1], 2, 1, own + '|m'); J.maps.push(bush);
    setCell(world, world.layers[1], 4, 2, 'm:' + bush.id); setCell(world, world.layers[1], 9, 2, 'm:' + bush.id + '|m'); setCell(world, world.layers[1], 12, 3, own);
    const r = freshRig(), q = (img, x, y, more) => ({ img, x, y, r: 0, sx: 1, sy: 1, o: 1, b: 0, ...more }); r.name = 'Leafy';
    r.layers = [{ id: 'leaf', name: 'leaf', parent: null, smooth: true }, { id: 'bush', name: 'bush', parent: 'leaf', smooth: true }];
    r.frames = [{ p: { leaf: q(own, 200, 200, { r: 10 }), bush: q('m:' + bush.id, 20, 5) }, tween: 2 }, { p: { leaf: q(own, 230, 190, { r: -20, sx: 1.2, b: 15 }), bush: q('m:' + bush.id, 10, 5, { r: 30, o: .5 }) }, tween: 0 }];
    J.rigs.push(r); const key = (t, more) => ({ t, x: 0, y: 0, s: 1, r: 0, o: 1, mir: false, ease: 'soft', ...more });
    J.scenes[0].items.push({ id: 'leaf', name: 'Leaf', k: 'pic', ref: own, depth: 1, rep: false, keys: [key(0, { x: 40, y: 10 }), key(3, { x: 80, y: 20, s: 2, r: 90, mir: true, ease: 'over' })] },
      { id: 'bush', name: 'Bush', k: 'map', ref: bush.id, depth: .5, keys: [key(0, { x: 10, y: 30 })] }, { id: 'leafy', name: 'Leafy', k: 'rig', depth: 1, keys: [key(0, { x: 60, y: 30, s: .5, ref: r.id })] });
    here.map = world.id; here.rig = r.id;
  }));
  const B = await wholeProject('With your own picture and a metatile', A);
  check('your own picture travels with the project', differ(...await Promise.all([A, B].map(p => p.evaluate(() => order.filter(i => P[i].mine).map(i => { const { id, name, who, pv, k, src } = P[i]; return { id, name, who, pv, k, src } }))))));
  await done(B);
  for (const [x, what] of [['rig', 'R'], ['map', 'M']]) {
    const mine = await A.evaluate(w => JSON.parse(JSON.stringify(eval(w))), what), seen = await looks(A), file = await exported(A, x);
    const C = await page(); await open(C, 'blank'); const said = await dropped(C, file.name, file.text);
    const back = await C.evaluate(w => JSON.parse(JSON.stringify(eval(w))), what), now = await looks(C);
    check(`this ${x} on its own (${file.name}), in a new project in another browser`, [!/^Added/.test(said) && 'import says: ' + said, ...differ(mine, back),
      ...sameLooks(Object.fromEntries(Object.entries(seen).filter(([k]) => k in now && !k.startsWith('scene'))), Object.fromEntries(Object.entries(now).filter(([k]) => k in seen && !k.startsWith('scene')))),
      ...(await C.evaluate(() => order.filter(i => P[i].mine).length)) ? [] : ['the own picture is not there']]);
    await done(C);
  }
  await done(A);
}

// ---- 4. world.txt, the draft after a reload, and Save in this browser ----
{
  const A = await page(), text = fs.readFileSync(path.join(root, 'overture/world.txt'), 'utf8'), rows = t => t.split(/\r?\n/).filter(l => l.trim() && !l.trim().startsWith(';'));
  const out = await A.evaluate(t => Tabs.tiles.toWorld(Tabs.tiles.fromWorld(t)), text);
  check('overture/world.txt, read and written again by the tile studio', [out.odd && out.odd + ' tiles without a letter', ...differ(rows(text), rows(out.text))]);
  await open(A, 'walk'); await A.evaluate(() => change(() => { J.name = 'Walk, kept'; J.rigs[0].frames[0].p[Object.keys(J.rigs[0].frames[0].p)[0]].r += 7 }));
  const before = await project(A); await new Promise(r => setTimeout(r, 1200)); await A.reload(); await A.waitForFunction(() => document.body.dataset.ready === '1', { timeout: 120000 });
  check('the draft is back after a reload', differ(before, await project(A)));
  await A.evaluate(() => { $('save').click() }); await A.waitForFunction(() => /^Saved/.test($('note').textContent)); await open(A, 'blank');
  await A.evaluate(async () => { $('open').click(); for (let i = 0; i < 100 && ![...$('rigs').querySelectorAll('button')].some(b => b.textContent.startsWith('Walk, kept')); i++) await new Promise(r => setTimeout(r, 50)); [...$('rigs').querySelectorAll('button')].find(b => b.textContent.startsWith('Walk, kept')).click(); await new Promise(r => setTimeout(r, 300)) });
  check('saved in this browser and opened again', differ(before, await project(A)));
  await done(A);
}

// ---- 5. Looking is not changing: the Show tab leaves a project without a story alone ----
{
  const A = await page(); await open(A, 'walk'); await A.evaluate(() => setTab('rig')); const before = await project(A);
  await A.evaluate(async () => { setTab('show'); await new Promise(r => setTimeout(r, 300)); setTab('scene'); $('scenepick').querySelector('.wrap button').click() });
  const after = await project(A), made = after.scenes.at(-1);
  check('the Show tab adds no story to a project that has none', [after.story && 'story is now ' + JSON.stringify(after.story)]);
  check('a new scene after it is your own, not one of the demo', [after.scenes.length !== before.scenes.length + 1 && 'no new scene', made.once && 'it says once: true']);
  await done(A);
}

// ---- 6. Movie filters are real, shared controls, not hidden or inert previews. ----
{
  const A = await page(); await open(A, 'overture');
  await A.waitForFunction(() => Live.ready && Live.done >= Live.total && Live.tale?.shows.length, {timeout:120000});
  const result = await A.evaluate(() => {
    const time = [3200,11000,28000,34000,50000,65000,80000,111000,145000,170000];
    const capture = () => time.map(ms=>{Live.picture(Live.block(ms),4);let h=2166136261;for(const v of Live.pixels())h=Math.imul(h^v,16777619);return h>>>0}).join(',');
    const visible = id => !$(id).hidden && $(id).getBoundingClientRect().width>0;
    const off=capture(); $('hbi').click(); const linear=capture();
    $('hbi').click(); $('haa').click(); const aa=capture();
    $('hbi').click(); const both=capture();
    $('hlook').value='chip-ili9341'; $('hlook').dispatchEvent(new Event('change'));
    const lit=Live.picture(Live.block(50000),4);
    const chip=()=>TftChip.canvas('chip-ili9341',0,lit).toDataURL();
    const c0=chip(); $('htftfilter').click(); const c1=chip();
    const buttons=['haa','hbi','htftfilter'].every(visible), enabled=!$('htftfilter').disabled;
    here.scene=J.scenes.find(s=>s.once).id; relink(); setTab('scene'); Tabs.scene.ui();
    const scene=visible('oaa')&&visible('obi')&&$('oaa').getAttribute('aria-pressed')==='true'&&$('obi').getAttribute('aria-pressed')==='true';
    $('oaa').click(); $('obi').click();
    return {buttons,enabled,scene,changed:new Set([off,linear,aa,both]).size,restored:off===capture(),chip:c0!==c1};
  });
  check('Movie filters change the actual rendered pixels and are shared between tabs', [
    !result.buttons&&'Show controls hidden', !result.enabled&&'ILI filter disabled', !result.scene&&'Scene controls hidden or not shared',
    result.changed!==4&&'only '+result.changed+' distinct movie captures', !result.restored&&'nearest did not restore', !result.chip&&'ILI output unchanged'
  ]);
  await done(A);
}

await browser.close();
console.log(`\n${passed} passed, ${failed} failed`);
process.exit(failed ? 1 : 0);
