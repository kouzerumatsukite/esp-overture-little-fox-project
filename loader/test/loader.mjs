// The read-only movie loader (R4) on the PC: node loader/test/loader.mjs   (needs gcc, or set CC)
// Makes tracker song files from the show's own music with the tracker's packer (music/song-data.mjs), puts
// them into whole pretended 4 MiB flash chips with loader/tools/provision.c, and checks what the loader
// finds in each one. loader-test itself fails if a single byte of a chip changes, if flash is read outside
// the LittleFS partition, or if the mapped window is used outside the cache slot.
import assert from 'node:assert/strict';
import {execFileSync, spawnSync} from 'node:child_process';
import {mkdirSync, writeFileSync, statSync, readFileSync, rmSync} from 'node:fs';
import {join, dirname} from 'node:path';
import {fileURLToPath} from 'node:url';
import {songFile, songFileSum} from '../../music/song-data.mjs';
import {smallFoxOverture} from '../../music/small-fox-overture.mjs';
import {littleFoxSounds} from '../../music/little-fox-sounds.mjs';

const root = join(dirname(fileURLToPath(import.meta.url)), '../..'), loader = join(root, 'loader');
const out = process.env.OUT ?? join(root, 'build/loader-test'); mkdirSync(out, {recursive: true});
const cc = process.env.CC ?? 'gcc';
const u32 = bytes => new Uint32Array(bytes.buffer, bytes.byteOffset, bytes.byteLength / 4);
const put = (name, bytes) => { const path = join(out, name); writeFileSync(path, bytes); return path; };

// ---- Fixtures --------------------------------------------------------------------------------
const overture = put('overture.esptb', songFile(smallFoxOverture())), sounds = put('sounds.esptb', songFile(littleFoxSounds()));
const twin = put('sounds-twin.esptb', songFile({...littleFoxSounds(), name: 'Little fox sounde'}));   // same length, other bytes
// A checksum is not structural validation: these recompute it after breaking something (as in the tracker's tests).
const malicious = (name, change) => {
  const bytes = songFile(littleFoxSounds()), words = u32(bytes);
  change(words); words[3] = songFileSum(words.slice(4));
  return put(name + '.esptb', bytes);
};
const bad = {
  voices: malicious('bad-voices', w => { w[11] = 17; }),
  pointer: malicious('bad-pointer', w => { w[5] = 0xffffffff; }),
  version: malicious('bad-version', w => { w[1] = 1; }),
  tempo: malicious('bad-tempo', w => { w[14] = 0; }),
};
const movieStub = put('stub.espmovie', new Uint8Array(Uint32Array.from([0x564d5345, 1, 64, 64, 0, 0, 24, 0, 0, 128, 48, 1000, 256, 0, 0, 0]).buffer));
const garbage = put('garbage.bin', new Uint8Array(Uint32Array.from({length: 64}, (_, i) => i * 2654435761 >>> 0).buffer));
const empty = put('empty.bin', new Uint8Array(0)), odd = put('odd.bin', new Uint8Array(6));
const huge = put('huge.bin', new Uint8Array(200 * 1024));                  // more than the trial slot holds
const firmware = put('firmware.bin', new Uint8Array(0xC8000).map((_, i) => (i * 7) & 255));
const tooBigFirmware = put('firmware-big.bin', new Uint8Array(0xE1000));

// ---- Build ------------------------------------------------------------------------------------
const flags = ['-O1', '-g', '-std=gnu11', '-Wall', '-Wextra', '-fsanitize=address,undefined', '-fno-sanitize-recover', '-I' + loader, '-I' + join(root, 'player')];
const lfs = ['-DLFS_NO_MALLOC', '-DLFS_NO_DEBUG', '-DLFS_NO_WARN', '-DLFS_NO_ERROR'];
const provision = join(out, 'provision'), test = join(out, 'loader-test');
execFileSync(cc, [...flags, ...lfs, join(loader, 'tools/provision.c'), join(loader, 'layout.c'), join(loader, 'esptb.c'),
  join(loader, 'littlefs/lfs.c'), join(loader, 'littlefs/lfs_util.c'), '-o', provision], {stdio: 'inherit'});
// The loader's own LittleFS is built read-only, and the test links no flash_write or flash_erase at all.
execFileSync(cc, [...flags, ...lfs, '-DLFS_READONLY', '-Werror', join(loader, 'test/loader-test.c'), join(loader, 'movie_loader.c'), join(loader, 'layout.c'),
  join(loader, 'esptb.c'), '-Wno-error', join(loader, 'littlefs/lfs.c'), join(loader, 'littlefs/lfs_util.c'), '-o', test], {stdio: 'inherit'});

// ---- Cases ------------------------------------------------------------------------------------
const MOVIE = {NONE: 0, READY: 1, NO_SOURCE: 2, SOURCE_BAD: 3, NEW_WAITS: 4};
const SOURCE = {SET: 7, NOT_LOOKED: 0, NO_FS: 1, MISSING: 2, SIZE: 3, UNSUPPORTED: 4, DAMAGED: 5, VALID: 6};
const CACHE = {TABLE: 10, NOT_LOOKED: 0, EMPTY: 1, HEADER: 2, OTHER_LAYOUT: 3, OTHER_PATH: 4, UNCOMMITTED: 5, SIZE: 6, UNSUPPORTED: 7, DAMAGED: 8, VALID: 9};
const LAYOUT = {OK: 0, CAPACITY: 2, IMAGE: 6};
let images = 0, checks = 0;
const image = (layout, ...args) => {
  const prefix = join(out, 'chip' + images++);
  const r = spawnSync(provision, ['--layout', String(layout), '--out', prefix, '--full', ...args], {encoding: 'utf8'});
  assert.equal(r.status, 0, r.stderr);
  return prefix + '-flash.bin';
};
const run = (chip, layout, ...args) => {
  const r = spawnSync(test, [chip, String(layout), ...args], {encoding: 'utf8'});
  assert.equal(r.status, 0, 'loader-test ' + args.join(' ') + ' failed:\n' + r.stderr);
  return {...JSON.parse(r.stdout), log: r.stderr};
};
const expect = (name, got, want) => {
  for (const [k, v] of Object.entries(want)) assert.equal(got[k], v, name + ': ' + k + ' is ' + got[k] + ', wanted ' + v + '\n' + got.log);
  ++checks;
  console.log('ok  ' + name.padEnd(44) + ' state ' + got.state + ', file ' + got.source + ', cache ' + got.cache + ', ' + (got.flash_read + got.mapped_read) + ' B read');
};
const size = path => statSync(path).size;
const slot2 = 0xE0000 + 4096, slot1 = 0x40000 + 4096;

{
  const r = spawnSync(test, ['guards'], {encoding: 'utf8'});
  assert.equal(r.status, 0, r.stderr); ++checks; console.log('ok  layout guards');
}
// Cold boot from a pre-provisioned pack, on both layouts.
const ready = image(2, '--file', overture);
expect('ready: overture song, layout 2', run(ready, 2), {state: MOVIE.READY, source: SOURCE.VALID, cache: CACHE.VALID, pack_at: slot2, bytes: size(overture), kind: 1});
expect('ready again: nothing remembered', run(ready, 2), {state: MOVIE.READY, pack_at: slot2});
expect('ready: small sound bank', run(image(2, '--file', sounds), 2), {state: MOVIE.READY, bytes: size(sounds)});
expect('ready: with a firmware image in front', run(image(2, '--file', overture, '--firmware', firmware), 2), {state: MOVIE.READY});
const ready1 = image(1, '--file', overture);
expect('ready: layout 1, small standalone image', run(ready1, 1, 'image_end=0x30000'), {state: MOVIE.READY, pack_at: slot1, layout: LAYOUT.OK});
// Nothing, or only half of it.
expect('blank chip', run(image(2, '--no-fs', '--no-cache'), 2), {state: MOVIE.NONE, source: SOURCE.NO_FS, cache: CACHE.EMPTY, pack_at: 0});
expect('empty LittleFS, empty cache', run(image(2, '--no-cache'), 2), {state: MOVIE.NONE, source: SOURCE.MISSING, cache: CACHE.EMPTY});
expect('file only: copying it in is R5', run(image(2, '--file', overture, '--no-cache'), 2), {state: MOVIE.NONE, source: SOURCE.VALID, cache: CACHE.EMPTY, pack_at: 0});
expect('cache only, file deleted', run(image(2, '--cache', overture), 2), {state: MOVIE.NO_SOURCE, source: SOURCE.MISSING, cache: CACHE.VALID, pack_at: slot2});
expect('cache only, no LittleFS', run(image(2, '--cache', overture, '--no-fs'), 2), {state: MOVIE.NO_SOURCE, source: SOURCE.NO_FS, cache: CACHE.VALID});
assert.equal(size(twin), size(sounds));
expect('same length, other bytes, waits', run(image(2, '--file', twin, '--cache', sounds), 2), {state: MOVIE.NEW_WAITS, source: SOURCE.VALID, cache: CACHE.VALID});
expect('another valid file waits', run(image(2, '--file', overture, '--cache', sounds), 2), {state: MOVIE.NEW_WAITS, source: SOURCE.VALID, cache: CACHE.VALID, bytes: size(sounds)});
// Bad files never replace or invalidate a valid cache, and never play.
for (const [what, file] of Object.entries(bad)) {
  expect('damaged file (' + what + '), cache stays', run(image(2, '--file', file, '--cache', sounds, '--unchecked'), 2), {state: MOVIE.SOURCE_BAD, source: SOURCE.DAMAGED, cache: CACHE.VALID});
  expect('damaged file (' + what + '), no cache', run(image(2, '--file', file, '--no-cache', '--unchecked'), 2), {state: MOVIE.NONE, source: SOURCE.DAMAGED});
  expect('damaged cache (' + what + ')', run(image(2, '--file', overture, '--cache', file, '--unchecked'), 2), {state: MOVIE.NONE, source: SOURCE.VALID, cache: CACHE.DAMAGED, pack_at: 0});
}
for (const [what, file, want] of [['ESPMovie (needs R2)', movieStub, SOURCE.UNSUPPORTED], ['not a pack', garbage, SOURCE.UNSUPPORTED], ['empty', empty, SOURCE.SIZE],
  ['not whole words', odd, SOURCE.SIZE], ['bigger than the slot', huge, SOURCE.SIZE]])
  expect('file ' + what, run(image(2, '--file', file, '--cache', sounds, '--unchecked'), 2), {state: MOVIE.SOURCE_BAD, source: want, cache: CACHE.VALID});
// Another geometry is not guessed at: an 8 KiB-block LittleFS (the Arduino core's) does not mount here.
expect('8 KiB LittleFS blocks', run(image(2, '--file', overture, '--block', '8192'), 2), {state: MOVIE.NO_SOURCE, source: SOURCE.NO_FS, cache: CACHE.VALID});
expect('8 KiB LittleFS blocks, no cache', run(image(2, '--file', overture, '--block', '8192', '--no-cache'), 2), {state: MOVIE.NONE, source: SOURCE.NO_FS});
// Caches that are not exactly right, including interrupted copies.
for (const [what, cache] of [['cache-bit', CACHE.DAMAGED], ['cache-bit-crc', CACHE.DAMAGED], ['commit-erased', CACHE.UNCOMMITTED], ['commit-partial', CACHE.UNCOMMITTED],
  ['header-reserved', CACHE.HEADER], ['header-crc', CACHE.HEADER], ['cache-too-long', CACHE.SIZE], ['cache-odd-length', CACHE.SIZE],
  ['cache-movie-kind', CACHE.UNSUPPORTED], ['cache-wipe', CACHE.EMPTY]])
  expect('cache: ' + what, run(ready, 2, 'mutate=' + what), {state: MOVIE.NONE, source: SOURCE.VALID, cache, pack_at: 0});
expect('LittleFS superblocks gone', run(ready, 2, 'mutate=fs-superblocks'), {state: MOVIE.NO_SOURCE, source: SOURCE.NO_FS, cache: CACHE.VALID});
expect('cache made for layout 1', run(image(2, '--file', overture, '--cache-layout', '1'), 2), {state: MOVIE.NONE, cache: CACHE.OTHER_LAYOUT});
expect('cache copied from another path', run(image(2, '--file', overture, '--cache-path', '/movies/other.espmovie'), 2), {state: MOVIE.NONE, cache: CACHE.OTHER_PATH});
expect('another path selected', run(ready, 2, 'path=/movies/other.espmovie'), {state: MOVIE.NONE, source: SOURCE.MISSING, cache: CACHE.OTHER_PATH});
// The layout is checked before any flash is read.
for (const [what, args, layout] of [['unknown flash size', ['cap=0'], LAYOUT.CAPACITY], ['2 MiB chip', ['cap=0x200000'], LAYOUT.CAPACITY],
  ['16 MiB chip', ['cap=0x1000000'], LAYOUT.CAPACITY], ['image into the cache', ['image_end=0xE1000'], LAYOUT.IMAGE]])
  expect('refused: ' + what, run(ready, 2, ...args), {state: MOVIE.NONE, layout, source: SOURCE.NOT_LOOKED, cache: CACHE.NOT_LOOKED, flash_read: 0, mapped_read: 0});
expect('refused: today\'s image on layout 1', run(ready1, 1, 'image_end=0xC8000'), {state: MOVIE.NONE, layout: LAYOUT.IMAGE, flash_read: 0, mapped_read: 0});
expect('refused: too little work memory', run(ready, 2, 'work=256'), {state: MOVIE.NONE, flash_read: 0, mapped_read: 0});
// An unpacked movie: a folder with one file per part, so that changing one part means uploading one file.
const folder = (name, files) => {
  const dir = join(out, 'folders', name); rmSync(dir, {recursive: true, force: true}); mkdirSync(dir, {recursive: true});
  for (const [file, from] of Object.entries(files)) from === 'folder' ? mkdirSync(join(dir, file)) : writeFileSync(join(dir, file), readFileSync(from));
  return dir;
};
const parts = {'a overture.esptb': overture, 'b sounds.esptb': sounds, 'c twin.esptb': twin};
const A = folder('three', parts), M = ['--path', '/movies/overture'], P = ['path=/movies/overture'];
const folderReady = image(2, '--folder', A, ...M);
expect('folder: ready, 3 files', run(folderReady, 2, ...P), {state: MOVIE.READY, source: SOURCE.VALID, cache: CACHE.VALID, parts: 3, changed: 0, kind: 3, part_a: size(overture)});
expect('folder: one file changed', run(image(2, '--folder', folder('changed', {...parts, 'c twin.esptb': sounds}), '--cache-folder', A, ...M), 2, ...P),
  {state: MOVIE.NEW_WAITS, parts: 3, changed: 1});
expect('folder: one file added', run(image(2, '--folder', folder('added', {...parts, 'd more.esptb': sounds}), '--cache-folder', A, ...M), 2, ...P),
  {state: MOVIE.NEW_WAITS, parts: 4, changed: 1});
const {['c twin.esptb']: _, ...two} = parts;
expect('folder: one file removed', run(image(2, '--folder', folder('removed', two), '--cache-folder', A, ...M), 2, ...P), {state: MOVIE.NEW_WAITS, parts: 2, changed: 1});
expect('folder: unfinished upload is left out', run(image(2, '--folder', folder('hidden', {...parts, '.upload-00.tmp': garbage}), '--cache-folder', A, '--unchecked', ...M), 2, ...P),
  {state: MOVIE.READY, parts: 3, changed: 0});
expect('folder: a folder inside', run(image(2, '--folder', folder('sub', {...parts, 'art': 'folder'}), '--cache-folder', A, ...M), 2, ...P),
  {state: MOVIE.SOURCE_BAD, source: SOURCE.UNSUPPORTED, refused: 'art', cache: CACHE.VALID});
expect('folder: one damaged file', run(image(2, '--folder', folder('damaged', {...parts, 'c twin.esptb': bad.voices}), '--cache-folder', A, '--unchecked', ...M), 2, ...P),
  {state: MOVIE.SOURCE_BAD, source: SOURCE.DAMAGED, refused: 'c twin.esptb', cache: CACHE.VALID});
expect('folder: one junk file', run(image(2, '--folder', folder('junk', {...parts, 'd notes.txt': garbage}), '--cache-folder', A, '--unchecked', ...M), 2, ...P),
  {state: MOVIE.SOURCE_BAD, source: SOURCE.UNSUPPORTED, refused: 'd notes.txt'});
expect('folder: empty', run(image(2, '--folder', folder('empty', {}), '--cache-folder', A, ...M), 2, ...P), {state: MOVIE.SOURCE_BAD, source: SOURCE.SET});
expect('folder: too big together', run(image(2, '--folder', folder('big', {a: overture, b: overture, c: overture}), '--no-cache', ...M), 2, ...P),
  {state: MOVIE.NONE, source: SOURCE.SET});
expect('folder: 65 files', run(image(1, '--folder', folder('many', Object.fromEntries(Array.from({length: 65}, (_, i) => ['s' + i, sounds]))), '--no-cache', ...M), 1, 'image_end=0x30000', ...P),
  {state: MOVIE.NONE, source: SOURCE.SET});
expect('folder: a name of 32 characters', run(image(2, '--folder', folder('long', {...parts, ['x'.repeat(32)]: sounds}), '--cache-folder', A, ...M), 2, ...P),
  {state: MOVIE.SOURCE_BAD, source: SOURCE.SET});
expect('folder over a single-pack cache', run(image(2, '--folder', A, '--cache', overture, ...M), 2, ...P), {state: MOVIE.NEW_WAITS, parts: 3, changed: 3});
expect('folder cache, LittleFS gone', run(image(2, '--cache-folder', A, '--no-fs', ...M), 2, ...P), {state: MOVIE.NO_SOURCE, cache: CACHE.VALID, kind: 3});
for (const [what, cache] of [['part-bit', CACHE.DAMAGED], ['part-bit-crc', CACHE.DAMAGED], ['table-same-name', CACHE.TABLE], ['table-offset', CACHE.TABLE],
  ['table-overlap', CACHE.TABLE], ['table-count', CACHE.TABLE], ['table-past-end', CACHE.TABLE]])
  expect('folder cache: ' + what, run(folderReady, 2, ...P, 'mutate=' + what), {state: MOVIE.NONE, source: SOURCE.VALID, cache, pack_at: 0});
// The PC tool refuses what the player would refuse.
for (const args of [['--folder', join(out, 'folders/big')], ['--folder', join(out, 'folders/long')], ['--file', bad.voices], ['--file', movieStub], ['--file', huge], ['--file', overture, '--firmware', tooBigFirmware]])
  assert.notEqual(spawnSync(provision, ['--layout', '2', '--out', join(out, 'refused'), ...args]).status, 0, 'provision accepted ' + args.join(' '));
++checks;
console.log('\nmovie loader: ' + checks + ' checks passed, ' + images + ' flash images; nothing was ever written to a chip image');
