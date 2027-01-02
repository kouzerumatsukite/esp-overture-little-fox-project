// Which pictures of a movie should stay unpacked? node quick-pictures.mjs OUT UNPACKS KEEP KB [PLAIN]
// OUT: a build with MOVIE=1. UNPACKS: what `host --unpacks` counted with the pictures in KEEP left as they are. Adds those to KEEP that save the most
// unpacking for the room they take, about KB more in the file. As everything changes with each of them, do it in a few small steps (movie.sh).
// With PLAIN it does not add to KEEP, but writes this list: pictures in squares whose squares are not packed (export-movie.mjs --plain).
import fs from 'node:fs';
import path from 'node:path';
import {loadInputs, scenePieces} from './export-movie.mjs';
import {cutSquares, rememberSquares} from './squares.mjs';
const [out, unpacks, file, kb, plain] = process.argv.slice(2), scenes = loadInputs(out).show.scenes;
const keep = new Set(fs.existsSync(file) ? fs.readFileSync(file, 'utf8').split('\n').filter(Boolean) : []);
const count = new Map(fs.readFileSync(unpacks, 'utf8').trim().split('\n').map(l => { const [s, p, n] = l.split(' '); return [s + ' ' + p, +n]; }));
const list = [], memory = rememberSquares(path.join(out, 'squares.json'));
for (const p of scenePieces(scenes)) {
  const names = [...new Set(p.pics.map(s => s.scene + ' ' + s.pic))], n = names.reduce((a, k) => a + (count.get(k) ?? 0), 0); if (!n || names.some(k => keep.has(k))) continue;
  const [at, w, h] = scenes[p.pics[0].scene].art.pics[p.pics[0].pic], dots = new Uint8Array(Uint32Array.from(p.of.pixels.slice(at >> 2, (at + w * h + 3 >> 2) + 1), v => v >>> 0).buffer).subarray(at & 3, (at & 3) + w * h);
  const cut = cutSquares(dots, w, h), packed = cut.reduce((a, q) => a + 4 + (q ? memory.pack(q).length : 0), 0); list.push({names, n, more: Math.max(64, (plain ? cut.reduce((a, q) => a + 4 + (q ? 1024 : 0), 0) : w * h) - packed)});
}
memory.save(); list.sort((a, b) => b.n / b.more - a.n / a.more); let left = kb * 1024, many = 0;
if (plain) keep.clear();
for (const q of list) { if (q.more > left) continue; left -= q.more; many++; for (const k of q.names) keep.add(k); }
fs.writeFileSync(plain ?? file, [...keep].join('\n') + '\n'); console.log(`${many} more pictures stay as they are, ${Math.round(kb - left / 1024)} KB more`);
