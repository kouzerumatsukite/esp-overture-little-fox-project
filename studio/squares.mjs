// Pictures in squares of 32 x 32 dots, each packed for itself: small, and still quick to draw from in any direction. engine/movie.c unpacks them.
// A square is a row of steps until 1024 dots are there. A step: one byte (bits 4-6: how many new dots, bits 0-3: how many old ones, bit 7: they are
// near), 7 new ones = a byte more to add, the new dots, and then, unless the square is full, from how far back the old ones come: one byte (1-256)
// if near, else two (1-1024); 15 old ones = a byte more to add. At least three old ones; 255 in a byte to add = another byte follows.
import fs from 'node:fs';
import {createHash} from 'node:crypto';
export const SIDE = 32, SQUARE = SIDE * SIDE;
const more = (n, full) => n < full ? 0 : 1 + Math.floor((n - full) / 255);
export function packSquare(d) {
  const N = SQUARE, near = new Uint16Array(N), nearAt = new Uint16Array(N), long = new Uint16Array(N), longAt = new Uint16Array(N);
  const last = new Map(), before = new Int32Array(N).fill(-1);                       // places that begin with the same three dots
  for (let i = 0; i + 2 < N; i++) {
    const k = d[i] | d[i + 1] << 8 | d[i + 2] << 16;
    for (let j = last.get(k) ?? -1; j >= 0; j = before[j]) {
      let n = 3; while (i + n < N && d[i + n] === d[j + n]) n++;
      if (i - j <= 256 ? n > near[i] : false) { near[i] = n; nearAt[i] = i - j; }
      if (n > long[i]) { long[i] = n; longAt[i] = i - j; }
      if (near[i] === N - i) break;
    }
    before[i] = last.get(k) ?? -1; last.set(k, i);
  }
  // the cheapest way from each place to the end, from behind. copy: the same if old dots begin here
  const cost = new Int32Array(N + 1), take = new Int32Array(N), copy = new Int32Array(N + 1).fill(1 << 29), len = new Int32Array(N), far = new Uint8Array(N);
  for (let i = N - 1; i >= 0; i--) {
    for (const [most, bytes, f] of [[near[i], 1, 0], [long[i], 2, 1]]) for (let n = 3; n <= most; n++) { const c = bytes + more(n - 3, 15) + cost[i + n]; if (c < copy[i]) { copy[i] = c; len[i] = n; far[i] = f; } }
    cost[i] = 1 + more(N - i, 7) + N - i; take[i] = N - i;
    for (let r = 0; i + r < N; r++) { const c = 1 + more(r, 7) + r + copy[i + r]; if (c < cost[i]) { cost[i] = c; take[i] = r; } }
  }
  const out = [], add = n => { for (; n >= 255; n -= 255) out.push(255); out.push(n); };
  for (let i = 0; i < N;) {
    const r = take[i], j = i + r, full = j === N, n = full ? 0 : len[j] - 3, at = full ? 0 : far[j] ? longAt[j] : nearAt[j];
    out.push((full || far[j] ? 0 : 128) | Math.min(r, 7) << 4 | Math.min(n, 15)); if (r >= 7) add(r - 7);
    for (let k = i; k < j; k++) out.push(d[k]);
    if (full) break;
    out.push(at - 1 & 255); if (far[j]) out.push(at - 1 >> 8);
    if (n >= 15) add(n - 15);
    i = j + len[j];
  }
  return Uint8Array.from(out);
}
// The same squares come again and again while movie.sh looks for the best mix: with a file to remember them, each is packed once
export function rememberSquares(file) {
  const known = new Map(fs.existsSync(file) ? Object.entries(JSON.parse(fs.readFileSync(file, 'utf8'))) : []), had = known.size;
  return {pack: d => { const k = createHash('sha1').update(d).digest('base64'); if (!known.has(k)) known.set(k, Buffer.from(packSquare(d)).toString('base64')); return new Uint8Array(Buffer.from(known.get(k), 'base64')); },
    save: () => { if (known.size > had) fs.writeFileSync(file, JSON.stringify(Object.fromEntries(known))); }};
}
export function unpackSquare(s) {
  const d = new Uint8Array(SQUARE); let i = 0, o = 0; const add = () => { let n = 0, b; do { b = s[i++]; n += b; } while (b === 255); return n; };
  for (;;) {
    const t = s[i++]; let n = t >> 4 & 7; if (n === 7) n += add();
    while (n--) d[o++] = s[i++];
    if (o >= SQUARE) return d;
    let at = s[i++] + 1; if (!(t & 128)) at += s[i++] << 8;
    n = (t & 15) + 3; if (n === 18) n += add();
    while (n--) { d[o] = d[o - at]; o++; }
  }
}
// A picture of w x h bytes -> its squares, from left to right and top to bottom. null: nothing to see
export function cutSquares(dots, w, h) {
  const list = [];
  for (let y = 0; y < h; y += SIDE) for (let x = 0; x < w; x += SIDE) {
    const q = new Uint8Array(SQUARE); let any = 0;
    for (let v = y; v < Math.min(h, y + SIDE); v++) for (let u = x; u < Math.min(w, x + SIDE); u++) any |= q[(v - y) * SIDE + u - x] = dots[v * w + u];
    list.push(any ? q : null);
  }
  return list;
}
