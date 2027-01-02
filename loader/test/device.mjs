// The chip side of R4 (loader/tlfs-device.c) on the PC: node loader/test/device.mjs   (needs gcc, or set CC)
// Builds small TLFS movies that pass engine/tlfs-source.c's preflight (and, with TLFS_MOVIE=FILE, also takes a
// real exported .tlfsmovie), puts them into whole pretended 4 MiB chips with loader/tools/provision.c, and checks
// what the loader finds. device-test itself fails if a byte of a chip changes, if flash is read outside the LittleFS
// partition and the cache slot, or if the loader needs more work memory than the probe firmware gives it.
import assert from 'node:assert/strict';
import {execFileSync, spawnSync} from 'node:child_process';
import {mkdirSync, writeFileSync, statSync, readFileSync, rmSync, copyFileSync, truncateSync, unlinkSync} from 'node:fs';
import {split, join_ as joinFolder} from '../tools/split-movie.mjs';
import {join, dirname} from 'node:path';
import {fileURLToPath} from 'node:url';

const root = join(dirname(fileURLToPath(import.meta.url)), '../..'), loader = join(root, 'loader'), engine = join(root, 'engine');
const out = process.env.OUT ?? join(root, 'build/tlfs-device-test'); mkdirSync(out, {recursive: true});
const cc = process.env.CC ?? 'gcc';
const put = (name, bytes) => { const path = join(out, name); writeFileSync(path, bytes); return path; };

// ---- A small movie that passes the preflight: header, directory, the ten required sections, CRCs --------
const crcTable = Array.from({length: 256}, (_, n) => { let c = n; for (let k = 0; k < 8; ++k) c = c & 1 ? 0xedb88320 ^ (c >>> 1) : c >>> 1; return c >>> 0; });
const crc32 = (bytes, zeroAt = -8) => { let c = 0xffffffff; bytes.forEach((b, i) => { c = crcTable[(c ^ (i >= zeroAt && i < zeroAt + 4 ? 0 : b)) & 255] ^ (c >>> 8); }); return (c ^ 0xffffffff) >>> 0; };
const TAGS = [['META', 64, 1], ['ARTS', 24, 0], ['PART', 20, 0], ['ROLE', 16, 0], ['WRLD', 32, 1], ['TIME', 32, 1], ['STRY', 64, 1], ['SCEN', 96, 0], ['PLAY', 32, 0], ['SONG', 8, 0]];
const tag = s => s.charCodeAt(0) | s.charCodeAt(1) << 8 | s.charCodeAt(2) << 16 | s.charCodeAt(3) << 24;
function movie(seed, {padding = 0, bump = '', features = [0, 0], strides = {}} = {}) {
  const sections = TAGS.map(([name, grey, records], i) => {
    const stride = strides[name] ?? grey;
    const bytes = new Uint8Array(16 + stride * records + (name === 'ARTS' ? padding : 0));
    const v = new DataView(bytes.buffer);
    v.setUint32(0, 1, true); v.setUint32(4, stride, true); v.setUint32(8, records, true);
    for (let k = 16; k < bytes.length; ++k) bytes[k] = ((name === bump ? seed + 100 : seed) * 31 + i * 7 + k) & 255;
    return {name, records, bytes};
  });
  const dirAt = 64, first = dirAt + sections.length * 24;
  let at = first;
  for (const s of sections) { s.at = at; at += s.bytes.length; }
  const file = new Uint8Array(at), v = new DataView(file.buffer);
  [tag('TLFM'), 1, 64, at, dirAt, sections.length, 24, ...features, 128, 48, 1000 + seed, 256].forEach((w, i) => v.setUint32(i * 4, w >>> 0, true));
  sections.forEach((s, i) => {
    new DataView(s.bytes.buffer).setUint32(12, s.at + 16, true);
    file.set(s.bytes, s.at);
    [tag(s.name), 1, s.at, s.bytes.length, s.records, crc32(s.bytes)].forEach((w, k) => v.setUint32(dirAt + i * 24 + k * 4, w >>> 0, true));
  });
  v.setUint32(52, crc32(file, 52), true);
  return file;
}
const one = put('one.tlfsmovie', movie(1)), two = put('two.tlfsmovie', movie(2));
const flipped = movie(1); flipped[64 + 10 * 24 + 16 + 10] ^= 1; const damaged = put('damaged.tlfsmovie', flipped);   // a section CRC no longer holds
const notMovie = put('junk.bin', new Uint8Array(4096).map((_, i) => i * 7)), odd = put('odd.bin', new Uint8Array(6)), empty = put('empty.bin', new Uint8Array(0));
// Unknown feature bits are refused, the required and the advisory ones (issue 16). Bit 0 of the required ones is artwork in
// colour, whose pictures and parts have longer records: with the records of a grey movie it is refused, too.
const needs = put('needs.tlfsmovie', movie(1, {features: [8, 0]})), color = put('color.tlfsmovie', movie(1, {features: [1, 0], strides: {ARTS: 28, PART: 28}})),
  mixed = put('mixed.tlfsmovie', movie(1, {features: [1, 0]})), offers = put('offers.tlfsmovie', movie(1, {features: [0, 1]}));
const huge = put('huge.tlfsmovie', movie(3, {padding: 1900000}));             // a valid movie that is bigger than the slot
const real = process.env.TLFS_MOVIE;

// ---- Build ------------------------------------------------------------------------------------
const flags = ['-O1', '-g', '-std=gnu11', '-Wall', '-Wextra', '-fsanitize=address,undefined', '-fno-sanitize-recover', '-I' + loader, '-I' + engine, '-I' + join(root, 'player')];
const lfs = ['-DLFS_NO_MALLOC', '-DLFS_NO_DEBUG', '-DLFS_NO_WARN', '-DLFS_NO_ERROR'];
const provision = join(out, 'provision'), test = join(out, 'device-test');
execFileSync(cc, [...flags, ...lfs, join(loader, 'tools/provision.c'), join(engine, 'tlfs-source.c'), join(engine, 'tlfs-cache.c'),
  join(loader, 'littlefs/lfs.c'), join(loader, 'littlefs/lfs_util.c'), '-o', provision], {stdio: 'inherit'});
// The loader's LittleFS is built read-only, and nothing links flash_write or an erase.
execFileSync(cc, [...flags, ...lfs, '-DLFS_READONLY', join(loader, 'test/device-test.c'), join(loader, 'tlfs-device.c'), join(engine, 'tlfs-source.c'),
  join(engine, 'tlfs-cache.c'), join(loader, 'littlefs/lfs.c'), join(loader, 'littlefs/lfs_util.c'), '-o', test], {stdio: 'inherit'});

// ---- Cases ------------------------------------------------------------------------------------
const S = {NONE: 0, READY: 1, NO_SOURCE: 2, SOURCE_BAD: 3, NEW_WAITS: 4};
const CHIP = {OK: 0, CAPACITY: 1, IMAGE: 2, WORK: 3};
const F = {NOT_LOOKED: 0, NO_FS: 1, MISSING: 2, FOLDER_SET: 3, SIZE: 4, IO: 5, HEADER: 6, DIRECTORY: 7, CHECKSUM: 8, VALID: 9};
const C = {NOT_LOOKED: 0, OK: 1, GEOMETRY: 2, IO: 3, METADATA: 4, UNCOMMITTED: 5, CONTENT: 6};
const MOVIE_AT = 0x41000;
let images = 0, checks = 0;
const image = (...args) => {
  const prefix = join(out, 'chip' + images++);
  const r = spawnSync(provision, ['--out', prefix, ...args], {encoding: 'utf8'});
  assert.equal(r.status, 0, r.stderr);
  return prefix + '-flash.bin';
};
const run = (chip, ...args) => {
  const r = spawnSync(test, [chip, ...args], {encoding: 'utf8'});
  assert.equal(r.status, 0, 'device-test ' + args.join(' ') + ' failed:\n' + r.stderr);
  return {...JSON.parse(r.stdout), log: r.stderr};
};
const expect = (name, got, want) => {
  for (const [k, v] of Object.entries(want)) assert.equal(got[k], v, name + ': ' + k + ' is ' + got[k] + ', wanted ' + v + '\n' + got.log);
  ++checks;
  console.log('ok  ' + name.padEnd(42) + ' state ' + got.state + ', file ' + got.file + ', cache ' + got.cache + ', ' + got.read_bytes + ' B read');
};
const size = path => statSync(path).size;

const ready = image('--file', one);
expect('ready: cold boot', run(ready), {state: S.READY, chip: CHIP.OK, file: F.VALID, cache: C.OK, movie_at: MOVIE_AT, bytes: size(one)});
expect('ready again: nothing remembered', run(ready), {state: S.READY});
if (real) {
  expect('ready: the exported show', run(image('--file', real)), {state: S.READY, bytes: size(real)});
  expect('the exported show waits', run(image('--file', real, '--cache', one)), {state: S.NEW_WAITS, bytes: size(one)});
}
expect('blank chip', run(image('--no-fs', '--no-cache')), {state: S.NONE, file: F.NO_FS, cache: C.UNCOMMITTED, movie_at: 0});
expect('empty LittleFS, empty cache', run(image('--no-cache')), {state: S.NONE, file: F.MISSING, cache: C.UNCOMMITTED});
expect('file only: copying it in is R5', run(image('--file', one, '--no-cache')), {state: S.NONE, file: F.VALID, cache: C.UNCOMMITTED, movie_at: 0});
expect('cache only, file deleted', run(image('--cache', one)), {state: S.NO_SOURCE, file: F.MISSING, cache: C.OK, movie_at: MOVIE_AT});
expect('cache only, no LittleFS', run(image('--cache', one, '--no-fs')), {state: S.NO_SOURCE, file: F.NO_FS, cache: C.OK});
expect('another valid movie waits', run(image('--file', two, '--cache', one)), {state: S.NEW_WAITS, file: F.VALID, cache: C.OK, bytes: size(one)});
expect('an empty folder at the path', run(image('--empty-folder', '--cache', one)), {state: S.SOURCE_BAD, file: F.FOLDER_SET, refused: 'head.tlfs', cache: C.OK});
for (const [what, file, want] of [['damaged', damaged, F.CHECKSUM], ['not a movie', notMovie, F.HEADER], ['not whole words', odd, F.SIZE],
  ['empty', empty, F.SIZE], ['bigger than the slot', huge, F.SIZE], ['with required features', needs, F.HEADER], ['with optional features', offers, F.HEADER]]) {
  expect('file ' + what + ', cache stays', run(image('--file', file, '--cache', one, '--unchecked')), {state: S.SOURCE_BAD, file: want, cache: C.OK});
  expect('file ' + what + ', no cache', run(image('--file', file, '--no-cache', '--unchecked')), {state: S.NONE, file: want});
}
expect('a movie in colour', run(image('--file', color)), {state: S.READY, file: F.VALID, cache: C.OK});
expect('colour flag, grey records', run(image('--file', mixed, '--cache', one, '--unchecked')), {state: S.SOURCE_BAD, file: F.DIRECTORY, cache: C.OK});
expect('damaged movie in the cache', run(image('--file', one, '--cache', damaged, '--unchecked')), {state: S.NONE, file: F.VALID, cache: C.CONTENT, movie_at: 0});
expect('uncommitted cache', run(image('--file', one, '--uncommitted')), {state: S.NONE, cache: C.UNCOMMITTED});
// Another geometry is not guessed at: an 8 KiB-block LittleFS (the Arduino core's) does not mount.
expect('8 KiB LittleFS blocks', run(image('--file', one, '--block', '8192')), {state: S.NO_SOURCE, file: F.NO_FS, cache: C.OK});
for (const [what, cache] of [['commit-erased', C.UNCOMMITTED], ['commit-partial', C.UNCOMMITTED], ['header-reserved', C.METADATA], ['header-crc', C.METADATA],
  ['header-layout', C.METADATA], ['length', C.CONTENT], ['length-huge', C.METADATA], ['movie-byte', C.CONTENT], ['movie-checksum', C.CONTENT]])
  expect('cache: ' + what, run(ready, 'mutate=' + what), {state: S.NONE, file: F.VALID, cache, movie_at: 0});
expect('LittleFS superblocks gone', run(ready, 'mutate=fs-superblocks'), {state: S.NO_SOURCE, file: F.NO_FS, cache: C.OK});
expect('another path selected', run(ready, 'path=/movies/other.tlfsmovie'), {state: S.NO_SOURCE, file: F.MISSING, cache: C.OK});
// The chip is checked before any flash is read.
for (const [what, args, chip] of [['unknown flash size', ['cap=0'], CHIP.CAPACITY], ['2 MiB chip', ['cap=0x200000'], CHIP.CAPACITY], ['16 MiB chip', ['cap=0x1000000'], CHIP.CAPACITY],
  ['image into the cache', ['image_end=0x41000'], CHIP.IMAGE], ['today\'s 800 KB demo', ['image_end=0xCB000'], CHIP.IMAGE], ['too little work memory', ['work=512'], CHIP.WORK]])
  expect('refused: ' + what, run(ready, ...args), {state: S.NONE, chip, file: F.NOT_LOOKED, cache: C.NOT_LOOKED, read_bytes: 0});
expect('the image ends right at the cache', run(ready, 'image_end=0x40000'), {state: S.READY});
// A movie folder: head.tlfs and one file per section (loader/tools/split-movie.mjs), checked as the movie it joins into.
const folder = (name, bytes, change = () => {}) => {
  const dir = join(out, 'folders', name); rmSync(dir, {recursive: true, force: true});
  split(bytes, dir); change(dir);
  return dir;
};
const oneMeta = movie(1, {bump: 'META'});                // the same movie with one section changed
for (const m of [readFileSync(one), oneMeta, ...(real ? [readFileSync(real)] : [])])
  assert.deepEqual(Buffer.from(joinFolder(folder('join', new Uint8Array(m)))), Buffer.from(m), 'a split movie joins back byte for byte');
++checks;
const A = folder('one', readFileSync(one)), parts = 11;
expect('folder: an exact copy of the cache', run(image('--folder', A, '--cache', one)), {state: S.READY, file: F.VALID, parts, changed: 0, file_bytes: size(one)});
expect('folder: one section changed', run(image('--folder', folder('meta', oneMeta), '--cache', one)), {state: S.NEW_WAITS, file: F.VALID, parts, changed: 2});
expect('folder: no cache yet', run(image('--folder', A, '--no-cache')), {state: S.NONE, file: F.VALID, parts, changed: parts});
expect('folder: an upload in progress is left out', run(image('--folder', folder('dot', readFileSync(one), d => writeFileSync(join(d, '.ARTS.tlfs.part'), 'x')), '--cache', one)),
  {state: S.READY, changed: 0});
expect('folder: new section, old head', run(image('--folder', folder('stale', oneMeta, d => copyFileSync(join(A, 'head.tlfs'), join(d, 'head.tlfs'))), '--cache', one)),
  {state: S.SOURCE_BAD, file: F.CHECKSUM, cache: C.OK});
expect('folder: a section file missing', run(image('--folder', folder('missing', readFileSync(one), d => unlinkSync(join(d, 'ARTS.tlfs'))), '--cache', one)),
  {state: S.SOURCE_BAD, file: F.FOLDER_SET});
expect('folder: head.tlfs missing', run(image('--folder', folder('headless', readFileSync(one), d => unlinkSync(join(d, 'head.tlfs'))), '--cache', one)),
  {state: S.SOURCE_BAD, file: F.FOLDER_SET, refused: 'head.tlfs'});
expect('folder: a file it does not list', run(image('--folder', folder('extra', readFileSync(one), d => writeFileSync(join(d, 'notes.txt'), 'hello')), '--cache', one)),
  {state: S.SOURCE_BAD, file: F.FOLDER_SET, refused: 'notes.txt'});
expect('folder: a folder inside', run(image('--folder', folder('sub', readFileSync(one), d => mkdirSync(join(d, 'art'))), '--cache', one)),
  {state: S.SOURCE_BAD, file: F.FOLDER_SET, refused: 'art'});
expect('folder: a section of the wrong length', run(image('--folder', folder('short', readFileSync(one), d => truncateSync(join(d, 'META.tlfs'), 64)), '--cache', one)),
  {state: S.SOURCE_BAD, file: F.FOLDER_SET, refused: 'META.tlfs'});
expect('folder: junk in head.tlfs', run(image('--folder', folder('junkhead', readFileSync(one), d => writeFileSync(join(d, 'head.tlfs'), readFileSync(notMovie).subarray(0, 304))), '--cache', one)),
  {state: S.SOURCE_BAD, file: F.HEADER, refused: 'head.tlfs'});
for (const [what, file] of [['required', needs], ['optional', offers]])
  expect('folder: ' + what + ' feature bits set', run(image('--folder', folder('features-' + what, readFileSync(file)), '--cache', one)), {state: S.SOURCE_BAD, file: F.HEADER, cache: C.OK});
if (real) expect('folder: the exported show', run(image('--folder', folder('show', readFileSync(real)), '--cache', real)), {state: S.READY, changed: 0, file_bytes: size(real)});
// The PC tool refuses what the player would refuse.
for (const args of [['--file', damaged], ['--file', huge], ['--file', notMovie], ['--cache', huge, '--unchecked'], ['--file', one, '--firmware', huge]])
  assert.notEqual(spawnSync(provision, ['--out', join(out, 'refused'), ...args]).status, 0, 'provision accepted ' + args.join(' '));
++checks;
console.log('\nTLFS device loader: ' + checks + ' checks passed, ' + images + ' flash images' + (real ? ' (with the exported show)' : '') + '; no chip image ever changed');
