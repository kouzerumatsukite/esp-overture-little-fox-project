// Test checked directory arithmetic AND nested records through the real PC reader.
// Mutations have valid section/whole-file CRCs, so checksums alone cannot pass this test.
import assert from 'node:assert/strict';
import fs from 'node:fs';
import os from 'node:os';
import path from 'node:path';
import {spawnSync} from 'node:child_process';
import {crc32, tagWord} from '../../studio/movie.mjs';
import {loadInputs, packMovie} from '../../studio/export-movie.mjs';

const [host, file] = process.argv.slice(2);
const root = fs.mkdtempSync(path.join(os.tmpdir(), 'movie-bounds-'));
const word = (b, off, i = 0) => b.readUInt32LE(off + i * 4);
const put = (b, off, i, val) => b.writeUInt32LE(val >>> 0, off + i * 4);
function section(b, tag) {
  for (let i = 0; i < word(b, 0, 5); i++) {
    const e = 64 + i * 24;
    if (word(b, e) !== tagWord(tag)) continue;
    const start = word(b, e, 2), end = start + word(b, e, 3);
    return {e, start, end, table: word(b, start, 3), count: word(b, start, 2), stride: word(b, start, 1)};
  }
  throw Error(tag + ' missing');
}
function change(b, tag, fn) {
  const s = section(b, tag);
  fn(s);
  put(b, s.e, 5, crc32(b, s.start, s.end));
}
try {
  const original = fs.readFileSync(file);
  let tests = 0;
  function run(b, name, duration = '0') {
    const bin = path.join(root, name + '.tlfsmovie');
    fs.writeFileSync(bin, b);
    return spawnSync(host, ['--movie', bin, path.join(root, 'v'), path.join(root, 'a'), '0', '0', duration], {encoding: 'utf8'});
  }
  function reject(name, mutate, diagnostic = 'a record points outside', base = original) {
    const b = Buffer.from(base);
    mutate(b);
    put(b, 0, 13, crc32(b, 0, b.length, 52));
    const r = run(b, name);
    assert.equal(r.status, 1, name + ': ' + r.stderr);
    assert.ok(r.stderr.includes(diagnostic), name + ': ' + r.stderr);
    // The same verdict, from the same rule, when the movie is read 256 bytes at a time (movie_check_source()).
    const c = spawnSync(host, ['--check', path.join(root, name + '.tlfsmovie')], {encoding: 'utf8'});
    assert.equal(c.status, 1, name + ' (read in pieces): ' + c.stdout + c.stderr);
    assert.ok(c.stdout.includes('mapped: ' + r.stderr.trim().replace(/^movie: /, '')), name + ' (read in pieces): ' + c.stdout);
    tests++;
  }
  const field = (tag, index, value) => b => change(b, tag, s => put(b, s.table, index, value));
  const child = (tag, offsetField, index, value) => b => change(b, tag, s => put(b, word(b, s.table, offsetField), index, value));
  reject('unsupported-optional-features', b => put(b, 0, 8, 0xdeadbeef), 'its header is broken');
  for (const [tag, first, last] of [['SCEN',23,23], ['PLAY',7,7], ['ROLE',3,3], ['META',7,15], ['TIME',5,7], ['STRY',12,15]])
    for (let i = first; i <= last; i++) reject(`reserved-${tag}-${i}`, field(tag, i, 0xdeadbeef));
  reject('optional-META', b => put(b, section(b, 'META').e, 1, 0), 'list of sections');
  reject('required-CUES', b => put(b, section(b, 'CUES').e, 1, 1), 'list of sections');
  reject('title-padding', b => change(b, 'META', s => {
    put(b, s.table, 1, 1);
    put(b, word(b, s.table), 0, 0x00420041);
  }));
  reject('title-early-nul', b => change(b, 'META', s => {
    put(b, s.table, 1, 2);
    put(b, word(b, s.table), 0, 0x00000041);
  }));
  reject('old-draft-magic', b => put(b, 0, 0, 0x564d5345), 'it is no movie');
  reject('past-eof', b => put(b, 64, 2, 0xfffffffc), 'list of sections');
  reject('overflow-span', b => put(b, 64, 3, 0xfffffffc), 'list of sections');
  reject('unknown-required', b => put(b, 64, 0, tagWord('ZZZZ')), 'a section is broken');
  reject('too-many-items', field('SCEN', 8, 49), 'more than the player');
  reject('bad-scene-offset', field('SCEN', 22, 0xfffffffc));
  reject('wrong-canvas', field('SCEN', 0, 256));
  reject('zero-zoom', field('SCEN', 2, 0));
  reject('too-many-camera-keys', field('SCEN', 16, 256));
  reject('no-camera-keys', field('SCEN', 16, 0));
  reject('invalid-palette', child('SCEN', 22, 18, 4));
  reject('zero-fine', child('SCEN', 22, 21, 0));
  reject('missing-follow-target', field('SCEN', 6, 999));
  reject('missing-item-keys', child('SCEN', 7, 1, 0));
  reject('invalid-item-kind', child('SCEN', 7, 9, 99));
  reject('invalid-item-art', child('SCEN', 7, 2, 65535));
  reject('invalid-item-ground', child('SCEN', 7, 3, 0));
  reject('invalid-camera-easing', child('SCEN', 15, 7, 6));
  reject('scene-art-outside', child('SCEN', 19, 0, 65535));
  reject('raw-art-past-end', b => change(b, 'ARTS', s => put(b, word(b, s.table, 2), 0, 0x7ffffff0)));
  reject('packed-row-past-end', b => change(b, 'ARTS', s => put(b, word(b, s.table, 2), 0, 0xffffffff)));
  reject('role-undersized', b => change(b, 'ROLE', s => put(b, s.table + 3 * 16, 1, 0)), 'picture that the player needs');
  reject('wrong-play-count', b => change(b, 'TIME', s => put(b, s.table, 4, 0)));
  reject('bad-play-scene', field('PLAY', 0, 65535));
  reject('bad-title-length', field('META', 1, 81));
  reject('duration-mismatch', field('META', 2, 1));
  reject('missing-walk', field('STRY', 7, 0));
  reject('bad-actor', child('STRY', 2, 2, 999));
  reject('bad-text-offset', child('STRY', 2, 7, 0xfffffffc));
  reject('bad-text-glyph', b => change(b, 'STRY', s => b.writeUInt8(255, word(b, word(b, s.table, 2), 7))));
  reject('invalid-beat-step', field('TIME', 1, 0));
  reject('bad-beat-order', child('TIME', 2, 0, 0));
  reject('bad-bank-macro', field('CUES', 1, 65535));

  // Second content fixture: unlike the stock show, really use the nested
  // FoxStudio renderer paths (rig, map/ground, picture, text, cue and hook).
  const inputs = loadInputs(path.dirname(file));
  const first = inputs.show.scenes[0];
  const k = [0, 4096, 8192, 256, 0, 0, 255, 1, 1, 0, 0, 0, 0];
  const item = (kind, what, on = -1, trigger = -1) => ({kind, what, on, trigger, depth: 0, speed: 100, start: 0,
    letters: 0, repeats: 0, leans: 0, glides: 0, glide: 0, screen: 0, key: [k.slice()]});
  const args = [0, 0, 0, 0, 100, 100, 0, 100, 0, 0, 0, 0, 0];
  Object.assign(first, {items: [item(1, 0), item(0, 0, 0), item(2, 0, -1, 0), item(3, 0)], cam: [k.slice()],
    rigs: [{frames: 1, fps: 8, loop: 1, feet: 256}],
    grounds: [{columns: [[4096, 4096, 0]], w: 1, bottom: 4096}],
    triggers: [{hold: 1000, is: args}], cues: [[0, 0, ...args]], hooks: [0], arts: [],
    art: {pixels: [0xffffffff], pics: [[0, 2, 2, 1, 1]], placed: [2048, 2048 << 16, 0, 255 << 16],
      steps: [0, 1], rig_from: [0], tiles: [{cells: [1], kinds: [0], w: 1, h: 1, layers: 1, wide: 0, up: 0, down: 0, side: 0}],
      big: [[0, 512]], words: [[-1, 0, 0, 1, 0], [-1, 0, 0, 1, 0], [-1, 0, 0, 1, 0], [0, 0, 1, 256, 0]], ends: [2], palette: null, back: 0, fine: 1, halves: 0}});
  inputs.show.played[0].fires = [[0, 0, ...args]];
  inputs.music.title = 'A second little movie';
  const fixture = Buffer.from(packMovie(inputs));
  if (process.env.MOVIE_FIXTURE_OUT) fs.writeFileSync(process.env.MOVIE_FIXTURE_OUT, fixture);   // for movie-check.mjs
  const good = run(fixture, 'nested-good', '0.75');
  assert.equal(good.status, 0, 'nested fixture: ' + good.stderr);
  assert.ok(fs.statSync(path.join(root, 'v')).size > 6400, 'nested fixture produced frames');
  const nested = (name, fieldIndex, index, value) => reject(name, b => change(b, 'SCEN', s => {
    const a = word(b, s.table, 22); put(b, word(b, a, fieldIndex), index, value);
  }), undefined, fixture);
  nested('picture-pixels-outside', 2, 0, 0xfffffffc);
  nested('bad-placed-picture', 4, 3, 65535);
  nested('bad-step', 6, 1, 2);
  nested('bad-rig-start', 8, 0, 10);
  nested('bad-map-cell-span', 10, 1, 0);
  nested('bad-map-kind-pointer', 10, 2, 0xfffffffc);
  nested('bad-big-picture', 12, 0, 999);
  nested('bad-word-end', 14, 16, 2);
  reject('bad-trigger-index', child('PLAY', 1, 1, 1), undefined, fixture);
  reject('bad-rig-key', b => change(b, 'SCEN', s => {
    const rig = word(b, s.table, 7) + 60;
    put(b, word(b, rig), 5, 1);
  }), undefined, fixture);
  console.log('movie bounds: ' + tests + ' malformed packages refused with recomputed CRCs, the same way when read in pieces; second movie with nested rig/map/text/trigger played');
} finally { fs.rmSync(root, {recursive: true, force: true}); }
