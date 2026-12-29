// Test checked directory arithmetic and required tags through the real PC reader.
import assert from 'node:assert/strict';
import fs from 'node:fs';
import os from 'node:os';
import path from 'node:path';
import {spawnSync} from 'node:child_process';
import {crc32, tagWord} from '../../studio/movie.mjs';

const [host, file] = process.argv.slice(2);
const root = fs.mkdtempSync(path.join(os.tmpdir(), 'movie-bounds-'));
try {
  const original = fs.readFileSync(file);
  function reject(name, mutate, diagnostic) {
    const b = Buffer.from(original);
    mutate(b);
    b.writeUInt32LE(crc32(b, 0, b.length, 52), 52);
    const bad = path.join(root, name + '.espmovie');
    fs.writeFileSync(bad, b);
    const r = spawnSync(host, ['--movie', bad, path.join(root, 'v'), path.join(root, 'a'), '0', '0', '0'], {encoding: 'utf8'});
    assert.equal(r.status, 1, name + ': ' + r.stderr);
    assert.ok(r.stderr.includes(diagnostic), name + ': ' + r.stderr);
  }
  reject('past-eof', b => b.writeUInt32LE(0xfffffffc, 72), 'list of sections');
  reject('overflow-span', b => b.writeUInt32LE(0xfffffffc, 76), 'list of sections');
  reject('unknown-required', b => b.writeUInt32LE(tagWord('ZZZZ'), 64), 'a section is broken');
  function alterScene(b, field, value) {
    const count = b.readUInt32LE(20);
    for (let i = 0; i < count; i++) {
      const e = 64 + i * 24;
      if (b.readUInt32LE(e) !== tagWord('SCEN')) continue;
      const start = b.readUInt32LE(e + 8), end = start + b.readUInt32LE(e + 12), table = b.readUInt32LE(start + 12);
      b.writeUInt32LE(value, table + field * 4);
      b.writeUInt32LE(crc32(b, start, end), e + 20);
      return;
    }
    throw Error('SCEN missing');
  }
  reject('too-many-items', b => alterScene(b, 8, 49), 'more than the player');
  reject('bad-scene-offset', b => alterScene(b, 22, 0xfffffffc), 'a record points outside');
  console.log('movie bounds: 5 malformed packages refused with recomputed CRCs');
} finally { fs.rmSync(root, {recursive: true, force: true}); }
