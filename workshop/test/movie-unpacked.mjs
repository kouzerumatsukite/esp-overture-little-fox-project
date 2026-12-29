// Run after PC=1 ./build.sh (normalized inputs), no compiler needed.
import assert from 'node:assert/strict';
import fs from 'node:fs';
import os from 'node:os';
import path from 'node:path';
import {loadInputs, packMovie} from '../../studio/export-movie.mjs';
import {writeUnpacked, readUnpacked} from '../../studio/unpacked-movie.mjs';

const root = fs.mkdtempSync(path.join(os.tmpdir(), 'movie-unpacked-'));
try {
  const input = loadInputs(process.argv[2] || 'build/overture');
  const manifest = writeUnpacked(root, input);
  assert.equal(manifest.format, 'tlfs-unpacked');
  const manifestPath = path.join(root, 'manifest.json');
  fs.writeFileSync(manifestPath, JSON.stringify({...manifest, format: 'espmovie-unpacked'}));
  assert.deepEqual(readUnpacked(root), input, 'old authoring manifest remains readable');
  fs.writeFileSync(manifestPath, JSON.stringify(manifest));
  const loaded = readUnpacked(root);
  assert.deepEqual(loaded, input);
  const original = packMovie(input);
  assert.equal(Buffer.from(original).subarray(0, 4).toString('ascii'), 'TLFM');
  assert.deepEqual(packMovie(loaded), original);
  assert.throws(() => writeUnpacked(root, input), /new or empty/);
  const sceneFile = path.join(root, manifest.scenes[0]);
  const scene = JSON.parse(fs.readFileSync(sceneFile, 'utf8'));
  const picture = path.join(root, manifest.pictures[0]);
  const before = fs.readFileSync(picture);
  scene.ms += 1;
  fs.writeFileSync(sceneFile, JSON.stringify(scene));
  const edited = readUnpacked(root);
  assert.equal(edited.show.scenes[0].ms, input.show.scenes[0].ms + 1);
  assert.notDeepEqual(packMovie(edited), original);
  assert.deepEqual(fs.readFileSync(picture), before);
  const file = path.join(root, 'manifest.json');
  fs.writeFileSync(file, JSON.stringify({...manifest, scenes: ['../scene.json']}));
  assert.throws(() => readUnpacked(root), /invalid or duplicate path/);
  fs.writeFileSync(file, JSON.stringify({...manifest, scenes: [manifest.scenes[0], manifest.scenes[0]]}));
  assert.throws(() => readUnpacked(root), /invalid or duplicate path/);
  fs.writeFileSync(file, JSON.stringify({...manifest, version: 2}));
  assert.throws(() => readUnpacked(root), /unsupported manifest/);
  console.log('unpacked: exact round trip, single-scene edit, overwrite protection, path and version checks passed');
} finally {
  fs.rmSync(root, {recursive: true, force: true});
}
