// Shared binary objects across movies, independent of asset indices/offsets.
// The original TLFM image must reconstruct byte for byte. Optionally exercise
// the real MOVIE=1 host reader after extraction.
import assert from 'node:assert/strict';
import fs from 'node:fs';
import os from 'node:os';
import path from 'node:path';
import {spawnSync} from 'node:child_process';
import {loadInputs, packMovie} from '../../studio/export-movie.mjs';
import {writeUnpacked, readUnpacked} from '../../studio/unpacked-movie.mjs';
import {addMovie, readMovie, extractMovie, inspectLibrary, makeRecipe, resolveRecipe, parseRecipe,
  RECIPE_HEADER, MIN_OBJECT_BYTES, packLibrary, parseArchive, LIBRARY_HEADER} from '../../studio/movie-library.mjs';
import {crc32} from '../../studio/movie.mjs';

const [out = 'build/overture', host] = process.argv.slice(2);
const tmp = fs.mkdtempSync(path.join(os.tmpdir(), 'movie-library-'));
const root = path.join(tmp, 'library');
const recipeOf = id => path.join(root, 'movies', id + '.tlfsref');
const asMovie = input => Buffer.from(packMovie(input));
try {
  const input = loadInputs(out), original = asMovie(input);
  const dev = path.join(tmp, 'dev');
  writeUnpacked(dev, input);
  const first = addMovie(root, 'overture', readUnpacked(dev));
  assert.deepEqual(readMovie(root, 'overture'), original);
  assert.throws(() => addMovie(root, 'overture', input), /already exists/);
  const firstRecipe = fs.readFileSync(recipeOf('overture'));
  assert.equal(firstRecipe.subarray(0, 4).toString('ascii'), 'TLFR');
  assert(fs.readdirSync(path.join(root, 'objects')).every(n => /^[a-f0-9]{64}\.tlfsobj$/.test(n)));
  assert(first.newObjects > 0 && first.newBytes > original.length / 2, 'expected reusable picture and song blocks');

  // Different title, scene, and asset index/offset layout. Modify one actual
  // picture pixel, not a packed row directory or an asset-file name.
  const second = structuredClone(input);
  second.music.title = 'Another adventure for a little fox';
  second.show.scenes[0].cam[0][1] += 256;
  const a = second.art.arts.find(a => a.data?.hex?.length >= MIN_OBJECT_BYTES * 2 && a.boxes.some((v, n) => n % 3 === 0 &&
    !(v & 0x80000000) && (a.boxes[n+1] >>> 16) && (a.boxes[n+2] >>> 16)));
  assert(a, 'expected a large picture with a raw crop');
  const box = a.boxes.findIndex((v, n) => n % 3 === 0 && !(v & 0x80000000) && (a.boxes[n+1] >>> 16) && (a.boxes[n+2] >>> 16));
  const data = Buffer.from(a.data.hex, 'hex');
  data[a.boxes[box]] ^= 1; a.data.hex = data.toString('hex');
  const changedName = a.name;
  second.art.arts.unshift(second.art.arts.pop()); // changes local asset indices and file layout
  second.art.arts.push({name: 'different-name-same-image', same: changedName});
  const expected = asMovie(second);
  assert.notDeepEqual(expected, original);
  const other = addMovie(root, 'adventure', second);
  assert(other.newObjects > 0, 'changed pixel should create a new object');
  assert(other.reusedBytes > first.newBytes * 0.9, 'most assets should remain shared despite moving offsets');
  assert.deepEqual(readMovie(root, 'adventure'), expected);
  assert.deepEqual(readMovie(root, 'overture'), original);
  assert.deepEqual(fs.readFileSync(recipeOf('overture')), firstRecipe);
  const beforeReplace = inspectLibrary(root);
  assert(beforeReplace.savedBytes > original.length / 2, 'two similar movies should save substantial space');
  console.log('library: two different movies, ' + JSON.stringify({original: first, changed: other,
    movieBytes: beforeReplace.movieBytes, storedBytes: beforeReplace.storedBytes, savedBytes: beforeReplace.savedBytes}));

  // The compact, immutable delivery archive uses one file, no per-object
  // filesystem allocation. It preserves both exact movies and sorted IDs.
  const compact = path.join(tmp, 'movies.tlfslib'), packed = packLibrary(root, compact);
  assert(packed.archiveBytes < beforeReplace.movieBytes);
  assert.equal(packed.archiveBytes, beforeReplace.storedBytes + packed.indexBytes);
  assert.deepEqual(readMovie(compact, 'overture'), original);
  assert.deepEqual(readMovie(compact, 'adventure'), expected);
  const again = path.join(tmp, 'again.tlfslib');
  packLibrary(root, again);
  assert.deepEqual(fs.readFileSync(compact), fs.readFileSync(again));
  assert.throws(() => packLibrary(root, compact), /EEXIST/);
  assert.throws(() => readMovie(compact, 'no-movie'), /not found/);
  const archive = fs.readFileSync(compact), archiveStats = inspectLibrary(compact);
  assert.equal(archive.subarray(0, 4).toString('ascii'), 'TLFL');
  assert.equal(archiveStats.movieBytes, beforeReplace.movieBytes);
  assert.equal(archiveStats.storedBytes, packed.archiveBytes);
  console.log('library: compact archive ' + JSON.stringify(packed) + ', saves ' + archiveStats.savedBytes + ' bytes');

  const badArchive = (fn, why) => {
    const b = Buffer.from(archive); fn(b); b.writeUInt32LE(crc32(b, 0, b.length, 36), 36);
    assert.throws(() => parseArchive(b), why);
  };
  badArchive(b => b.writeUInt32LE(0xffffffff, 16), /directory bounds/);
  badArchive(b => b.writeUInt32LE(LIBRARY_HEADER, LIBRARY_HEADER + 32), /payload bounds/);
  badArchive(b => b.copy(b, LIBRARY_HEADER + 40, LIBRARY_HEADER, LIBRARY_HEADER + 32), /duplicate or unsorted/);
  badArchive(b => { const table = b.readUInt32LE(28); b[table] = 0; }, /padding|movie ID/);
  badArchive(b => b.writeUInt32LE(1, 40), /reserved fields/);
  const corruptArchive = Buffer.from(archive);
  corruptArchive[corruptArchive.readUInt32LE(32)] ^= 1;
  assert.throws(() => parseArchive(corruptArchive), /checksum/);
  corruptArchive.writeUInt32LE(crc32(corruptArchive, 0, corruptArchive.length, 36), 36);
  const corruptArchiveFile = path.join(tmp, 'bad.tlfslib');
  fs.writeFileSync(corruptArchiveFile, corruptArchive);
  assert.throws(() => inspectLibrary(corruptArchiveFile), /object hash mismatch/);

  // A title-only edit replaces the descriptor, not any immutable objects.
  const names = fs.readdirSync(path.join(root, 'objects')).sort();
  second.music.title = 'Adventure, edited';
  const updated = addMovie(root, 'adventure', second, {replace: true});
  assert.equal(updated.newObjects, 0);
  assert.deepEqual(fs.readdirSync(path.join(root, 'objects')).sort(), names);
  assert.deepEqual(fs.readFileSync(recipeOf('overture')), firstRecipe);
  assert.deepEqual(readMovie(root, 'adventure'), asMovie(second));
  assert.deepEqual(readMovie(compact, 'adventure'), expected); // previously exported archive stays immutable
  const restored = path.join(tmp, 'restored.tlfsmovie');
  assert.equal(extractMovie(root, 'adventure', restored), asMovie(second).length);
  assert.deepEqual(fs.readFileSync(restored), asMovie(second));
  assert.throws(() => extractMovie(root, 'adventure', restored), /EEXIST/);
  if (host) {
    const r = spawnSync(host, ['--movie', restored, path.join(tmp, 'video'), path.join(tmp, 'audio'), '0', '0', '0.75'], {encoding: 'utf8'});
    assert.equal(r.status, 0, r.stderr);
    assert(fs.statSync(path.join(tmp, 'video')).size > 6400);
  }

  // Pure descriptor validation: unknown flags/types, bad spans, corrupted
  // recipes and exact end-of-file. Recalculate CRC to reach inner checks.
  const mutate = (fn, why) => {
    const b = Buffer.from(firstRecipe); fn(b); b.writeUInt32LE(crc32(b, 0, b.length, 24), 24);
    assert.throws(() => resolveRecipe(b, () => assert.fail('malformed recipe must fail before opening objects')), why);
  };
  mutate(b => b.writeUInt32LE(2, 4), /header/);
  mutate(b => b.writeUInt32LE(1, 28), /header/);
  mutate(b => b.writeUInt32LE(0xffffffff, 16), /limits/);
  mutate(b => b.writeUInt32LE(9, RECIPE_HEADER), /unknown run/);
  mutate(b => b.writeUInt32LE(0, RECIPE_HEADER + 4), /run length/);
  mutate(b => b.writeUInt32LE(0xfffffffc, RECIPE_HEADER + 4), /run length/);
  mutate(b => b.writeUInt32LE(b.readUInt32LE(12) + 4, 12), /exactly fill/);
  mutate(b => b.writeUInt32LE(b.readUInt32LE(16) - 1, 16), /exactly fill/);
  const short = firstRecipe.subarray(0, firstRecipe.length - 4);
  assert.throws(() => parseRecipe(short), /header/);
  const corrupt = Buffer.from(firstRecipe); corrupt[corrupt.length - 1] ^= 1;
  assert.throws(() => parseRecipe(corrupt), /checksum/);

  // The all-inline fallback is useful for very small movies; a final SHA
  // mismatch is rejected even after a malicious recipe CRC is recalculated.
  const allInline = makeRecipe(original, [], () => assert.fail('no objects'));
  assert.deepEqual(resolveRecipe(allInline, () => assert.fail('no objects')), original);
  allInline[32] ^= 1; allInline.writeUInt32LE(crc32(allInline, 0, allInline.length, 24), 24);
  assert.throws(() => resolveRecipe(allInline, () => assert.fail('no objects')), /movie hash mismatch/);
  assert.throws(() => makeRecipe(original, [{offset: 64, bytes: 4}, {offset: 64, bytes: 4}], () => {}), /overlapping/);

  const ref = parseRecipe(firstRecipe).runs.find(r => r.type === 1);
  const p = path.join(root, 'objects', ref.body.toString('hex') + '.tlfsobj'), blob = fs.readFileSync(p);
  fs.unlinkSync(p);
  assert.throws(() => readMovie(root, 'overture'), /ENOENT/);
  const broken = Buffer.from(blob); broken[0] ^= 1; fs.writeFileSync(p, broken);
  assert.throws(() => readMovie(root, 'overture'), /object hash mismatch/);
  assert.throws(() => addMovie(root, 'broken', input), /existing object differs/);
  assert(!fs.existsSync(recipeOf('broken')), 'failed import must not publish a recipe');
  assert.throws(() => inspectLibrary(root), /object hash mismatch/);
  fs.writeFileSync(p, blob.subarray(0, blob.length - 4));
  assert.throws(() => readMovie(root, 'overture'), /invalid file length/);
  fs.writeFileSync(p, blob);
  assert.deepEqual(readMovie(root, 'overture'), original);
  assert.throws(() => addMovie(root, '../escape', input), /invalid movie ID/);
  assert.throws(() => readMovie(root, '../overture'), /invalid movie ID/);
  // An object filename is never a path from the recipe, and even a symlink
  // planted in the library directory must not escape that directory.
  if (process.platform !== 'win32') {
    const foreign = path.join(tmp, 'foreign.bin'); fs.writeFileSync(foreign, blob);
    fs.unlinkSync(p); fs.symlinkSync(foreign, p);
    assert.throws(() => readMovie(root, 'overture'), /not a regular file/);
    fs.unlinkSync(p); fs.writeFileSync(p, blob);
  }
  assert.deepEqual(fs.readFileSync(recipeOf('overture')), firstRecipe);
  // A prefix ID and hyphenated ID sort differently when a filename extension
  // is appended. The binary index must sort IDs themselves, not filenames.
  addMovie(root, 'a', second); addMovie(root, 'a-b', second);
  const prefixes = path.join(tmp, 'prefixes.tlfslib'); packLibrary(root, prefixes);
  assert.deepEqual([...parseArchive(fs.readFileSync(prefixes)).recipes.keys()], ['a', 'a-b', 'adventure', 'overture']);
  console.log('library: exact reconstruction, cross-movie content sharing, isolated replacement, missing/corrupt object and malformed recipe checks passed' + (host ? '; extracted movie played by the host' : ''));
} finally { fs.rmSync(tmp, {recursive: true, force: true}); }
