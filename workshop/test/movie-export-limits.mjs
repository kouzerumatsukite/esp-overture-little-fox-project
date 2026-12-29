// Export-time regression cases from engineering review #16.
// These use the real normalized show, not mock scene schemas.
import assert from 'node:assert/strict';
import fs from 'node:fs';
import path from 'node:path';
import {loadInputs, packMovie, LIMITS} from '../../studio/export-movie.mjs';
import {bytesToWords} from '../../studio/movie.mjs';
const out = process.argv[2];
const fresh = () => loadInputs(out);
const original = fs.readFileSync(path.join(out, 'overture.tlfsmovie'));
assert.ok(Buffer.from(packMovie(fresh())).equals(original));
let tests = 0;
function reject(edit, message) {
  const x = fresh(); edit(x);
  assert.throws(() => packMovie(x), message);
  tests++;
}
reject(x => { x.songs = Array(8).fill(x.songs[0]); x.show.sounds.room = 1; }, /SFX bank occupies one song slot/);
reject(x => { x.show.story.says[0][7] = bytesToWords([...Array(257).fill(65), 0]); }, /dialogue record 1.*256 bytes/);
reject(x => { x.show.story.shouts[0][6] = bytesToWords([...Array(257).fill(1), 0]); }, /shout record 1.*256 bytes/);
reject(x => { x.show.story.walk = []; }, /story walk/);
reject(x => { x.show.scenes[0].ms = LIMITS.ms+1; }, /scene 1.*duration/);
reject(x => { x.music.ms = LIMITS.ms+1; }, /movie.*duration/);
reject(x => { x.show.scenes[0].cam = Array(256).fill(x.show.scenes[0].cam[0]); }, /scene 1.*camera keys/);
reject(x => { x.show.scenes[0].items = [{key: Array(65536).fill([0])}]; }, /scene 1.*item 1.*keys/);
reject(x => { x.show.played[0].fires = Array(65536).fill([0]); }, /play record 1 fires/);
reject(x => { x.art.arts.push({name:'oversize-test',w:512,h:512,frames:1,boxes:[0,512<<16,512<<16],data:{hex:'ab'.repeat(262144)}}); }, /package is .*target cache limit/);
// Boundary: exactly 256 bytes + NUL is accepted at export.
const x = fresh(); x.show.story.says[0][7] = bytesToWords([...Array(256).fill(65), 0]);
assert.ok(packMovie(x).length <= LIMITS.packBytes);
console.log(`movie exporter: ${tests} rejected inputs, boundary and canonical-byte checks passed`);
