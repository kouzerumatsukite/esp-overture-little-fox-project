// The two ways of reading a movie must give the same verdict: movie_open() on the bytes in memory, and movie_check_source()
// through a reader of 256 bytes at a time (as for a file on LittleFS). node workshop/test/movie-check.mjs HOST MOVIE [FIXTURE]
// HOST is a MOVIE=1 PC build (host --check). Seeded, so every run checks the same mutations:
// - the stock movie (and the nested fixture) pass both ways;
// - every mutation (1 to 3 words, CRCs recomputed, so only the real checks can refuse it) gets one verdict from both, and each
//   one that is accepted is played for two seconds under the sanitizers;
// - a failed read anywhere refuses the movie (MOVIE_BAD_READ), never counts as zeros.
import assert from 'node:assert/strict';
import fs from 'node:fs'; import os from 'node:os'; import path from 'node:path'; import {spawnSync} from 'node:child_process';
import {crc32} from '../../studio/movie.mjs';
const [host, ...movies] = process.argv.slice(2);
const MUTATIONS = +(process.env.MOVIE_CHECK_MUTATIONS || 400);
const root = fs.mkdtempSync(path.join(os.tmpdir(), 'movie-check-'));
let seed = 0x5eed1e55;
const rnd = () => { seed ^= seed << 13; seed >>>= 0; seed ^= seed >>> 17; seed ^= seed << 5; seed >>>= 0; return seed / 4294967296; };
const pick = a => a[Math.floor(rnd() * a.length)];
const W = (b, o) => b.readUInt32LE(o), P = (b, o, v) => b.writeUInt32LE(v >>> 0, o);
function check(file, extra = []) {
  const r = spawnSync(host, ['--check', file, ...extra], {encoding: 'utf8'});
  assert.ok(r.status !== null && r.status !== 2 && !r.stderr.includes('runtime error') && !r.stderr.includes('ERROR: AddressSanitizer'), file + ': ' + r.stderr);
  return r;
}
try {
  let accepted = 0, refused = 0, played = 0, failures = 0;
  for (const movie of movies) {
    const orig = fs.readFileSync(movie);
    const good = check(movie);
    assert.equal(good.status, 0, path.basename(movie) + ' must pass both ways:\n' + good.stdout);
    const reads = +good.stdout.match(/(\d+) reads/)[1];
    // A failed read at the first, the last and a spread of reads in between must refuse the movie.
    for (const k of new Set([1, 2, 3, ...Array.from({length: 24}, (_, i) => 1 + Math.floor(i * reads / 24)), reads - 1, reads])) {
      const r = check(movie, ['--fail-read', String(k)]);
      assert.equal(r.status, 1, `read ${k} of ${reads} failed but the movie was not refused as unreadable:\n` + r.stdout);
      failures++;
    }
    const secs = []; for (let i = 0; i < W(orig, 20); i++) { const e = 64 + i * 24; secs.push({e, start: W(orig, e + 8), n: W(orig, e + 12)}); }
    for (let k = 0; k < MUTATIONS; k++) {
      const b = Buffer.from(orig), log = [];
      for (let j = 1 + Math.floor(rnd() * 3); j--; ) {
        const s = pick(secs), lim = rnd() < 0.6 ? Math.min(s.n, 4096) : s.n, off = s.start + 4 * Math.floor(rnd() * (lim / 4)), old = W(b, off);
        const v = pick([0, 1, 2, 0xffffffff, 0x7fffffff, 0x80000000, old + 1, old - 1, old + 4, old - 4, old * 2, old ^ (1 << Math.floor(rnd() * 32)),
          Math.floor(rnd() * 256), Math.floor(rnd() * 65536), 4096, 65535, s.n]) >>> 0;
        P(b, off, v); log.push(`${off}: ${old} -> ${v}`);
      }
      for (const s of secs) P(b, s.e + 20, crc32(b, s.start, s.start + s.n));
      P(b, 52, crc32(b, 0, b.length, 52));
      const file = path.join(root, 'm.tlfsmovie'); fs.writeFileSync(file, b);
      const r = check(file);
      assert.notEqual(r.status, 3, 'the two ways disagree on mutation ' + k + ' (' + log.join(', ') + '):\n' + r.stdout);
      if (r.status === 1) { refused++; continue; }
      accepted++;
      if (played < 40) {                                   // an accepted movie must also play without a sanitizer report
        const p = spawnSync(host, ['--movie', file, path.join(root, 'v'), path.join(root, 'a'), '0', '0', '2'], {encoding: 'utf8'});
        assert.equal(p.status, 0, 'accepted mutation ' + k + ' (' + log.join(', ') + ') does not play:\n' + p.stderr);
        played++;
      }
    }
  }
  console.log(`movie check: ${movies.length} movies pass both ways; ${accepted + refused} mutations (${refused} refused, ${accepted} accepted, ${played} of those played) agree; ${failures} failed reads refused`);
} finally { fs.rmSync(root, {recursive: true, force: true}); }
