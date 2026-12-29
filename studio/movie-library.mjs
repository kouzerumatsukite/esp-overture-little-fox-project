#!/usr/bin/env node
// Shared binary movie source library. TLFR recipes reconstruct the *existing*
// TLFM wire format byte for byte; the player never reads an TLFR or a hash.
// Host-side prototype: deliberately no device flash writes or GC.
import fs from 'node:fs';
import path from 'node:path';
import {fileURLToPath} from 'node:url';
import {createHash, randomBytes} from 'node:crypto';
import {crc32, MAGIC, HEADER_BYTES} from './movie.mjs';
import {loadInputs, packMovie} from './export-movie.mjs';
import {readUnpacked} from './unpacked-movie.mjs';

export const RECIPE_MAGIC = 0x52464c54; // TLFR
export const RECIPE_VERSION = 1, RECIPE_HEADER = 64;
export const LIBRARY_MAGIC = 0x4c464c54, LIBRARY_VERSION = 1, LIBRARY_HEADER = 64; // TLFL
const OBJECT_RECORD = 40, MOVIE_RECORD = 72;
export const MIN_OBJECT_BYTES = 1024; // avoid many tiny LittleFS files
export const MAX_FILE_BYTES = 64 * 1024 * 1024, MAX_RUNS = 65536; // host limits, not chip capacities
const INLINE = 0, OBJECT = 1;
const ID = /^[a-z0-9][a-z0-9_-]{0,63}$/, HASH = /^[a-f0-9]{64}$/;
const fail = why => { throw Error('movie library: ' + why); };
const sha256 = bytes => createHash('sha256').update(bytes).digest();
const objectName = digest => digest.toString('hex') + '.tlfsobj';
const validSize = n => Number.isSafeInteger(n) && n > 0 && n <= MAX_FILE_BYTES && n % 4 === 0;

function checkMovie(b) {
  if (!validSize(b.length) || b.length < HEADER_BYTES || b.readUInt32LE(0) !== MAGIC ||
      b.readUInt32LE(8) !== HEADER_BYTES || b.readUInt32LE(12) !== b.length ||
      b.readUInt32LE(52) !== crc32(b, 0, b.length, 52)) fail('not a complete TLFM movie');
}

// A recipe is a stream of concatenation instructions, not relocations or
// pointers. All the offsets/checksums in inline runs already have their final
// movie-relative values. Identical raw payload blocks share a SHA-256 object.
export function makeRecipe(movie, blocks, putObject, minBytes = MIN_OBJECT_BYTES) {
  const b = Buffer.from(movie);
  checkMovie(b);
  if (!validSize(minBytes) || minBytes < 64) fail('object threshold must be a multiple of four, at least 64');
  const ranges = [...blocks].sort((a, b) => a.offset - b.offset);
  const runs = [];
  let cursor = 0, last = HEADER_BYTES;
  for (const r of ranges) {
    if (!Number.isSafeInteger(r.offset) || r.offset % 4 || r.offset < last || !validSize(r.bytes) ||
        r.offset > b.length || r.bytes > b.length - r.offset) fail('invalid or overlapping payload trace');
    last = r.offset + r.bytes;
    if (r.bytes < minBytes) continue;
    if (r.offset > cursor) runs.push({type: INLINE, bytes: b.subarray(cursor, r.offset)});
    const bytes = b.subarray(r.offset, last), digest = sha256(bytes);
    putObject(digest, bytes);
    runs.push({type: OBJECT, bytes, digest});
    cursor = last;
  }
  if (cursor < b.length) runs.push({type: INLINE, bytes: b.subarray(cursor)});
  const size = runs.reduce((n, r) => n + 8 + (r.type === OBJECT ? 32 : r.bytes.length), RECIPE_HEADER);
  if (runs.length > MAX_RUNS || !validSize(size)) fail('recipe exceeds host limits');
  const out = Buffer.alloc(size);
  [RECIPE_MAGIC, RECIPE_VERSION, RECIPE_HEADER, b.length, runs.length, size, 0, 0].forEach((v, i) => out.writeUInt32LE(v, i * 4));
  sha256(b).copy(out, 32);
  let at = RECIPE_HEADER;
  for (const r of runs) {
    out.writeUInt32LE(r.type, at); out.writeUInt32LE(r.bytes.length, at + 4); at += 8;
    const body = r.type === OBJECT ? r.digest : r.bytes;
    body.copy(out, at); at += body.length;
  }
  out.writeUInt32LE(crc32(out, 0, out.length, 24), 24);
  return out;
}

// Validate the complete recipe descriptor before allocating an output or
// opening any object. All length checks use subtraction, never unchecked sums.
export function parseRecipe(input) {
  const b = Buffer.isBuffer(input) ? input : Buffer.from(input);
  if (!validSize(b.length) || b.length < RECIPE_HEADER || b.readUInt32LE(0) !== RECIPE_MAGIC ||
      b.readUInt32LE(4) !== RECIPE_VERSION || b.readUInt32LE(8) !== RECIPE_HEADER ||
      b.readUInt32LE(20) !== b.length || b.readUInt32LE(28)) fail('invalid recipe header/version/size');
  if (crc32(b, 0, b.length, 24) !== b.readUInt32LE(24)) fail('recipe checksum mismatch');
  const movieBytes = b.readUInt32LE(12), count = b.readUInt32LE(16);
  if (!validSize(movieBytes) || movieBytes < HEADER_BYTES || !count || count > MAX_RUNS ||
      count > (b.length - RECIPE_HEADER) / 8 || count > movieBytes / 4) fail('recipe limits');
  const runs = [];
  let at = RECIPE_HEADER, total = 0;
  for (let i = 0; i < count; i++) {
    if (b.length - at < 8) fail('truncated run');
    const type = b.readUInt32LE(at), bytes = b.readUInt32LE(at + 4); at += 8;
    if (type !== INLINE && type !== OBJECT) fail('unknown run type');
    if (!validSize(bytes) || bytes > movieBytes - total) fail('invalid run length');
    const body = type === OBJECT ? 32 : bytes;
    if (body > b.length - at) fail('truncated run body');
    runs.push({type, bytes, body: b.subarray(at, at + body)});
    at += body; total += bytes;
  }
  if (at !== b.length || total !== movieBytes) fail('recipe does not exactly fill movie');
  return {movieBytes, digest: b.subarray(32, 64), runs};
}

export function resolveRecipe(input, getObject) {
  const r = parseRecipe(input), out = Buffer.alloc(r.movieBytes);
  let at = 0;
  for (const run of r.runs) {
    const value = run.type === INLINE ? run.body : getObject(run.body, run.bytes);
    if (!(value instanceof Uint8Array) || value.length !== run.bytes) fail('object length mismatch');
    if (run.type === OBJECT && !sha256(value).equals(run.body)) fail('object hash mismatch: ' + run.body.toString('hex'));
    out.set(value, at); at += run.bytes;
  }
  if (!sha256(out).equals(r.digest)) fail('reconstructed movie hash mismatch');
  checkMovie(out);
  return out; // still must pass the firmware's full semantic movie_open()
}

function movieId(id) {
  if (typeof id !== 'string' || !ID.test(id)) fail('invalid movie ID (use lower-case letters, numbers, _ or -)');
  return id;
}
function directory(p, create) {
  if (create) { try { fs.mkdirSync(p); } catch (e) { if (e.code !== 'EEXIST') throw e; } }
  if (!fs.lstatSync(p).isDirectory()) fail('not a real directory: ' + p);
  return p;
}
function dirs(root, create = false) {
  if (create) fs.mkdirSync(root, {recursive: true});
  const base = fs.realpathSync(root); // the explicitly chosen root is authoritative
  directory(base, false);
  return {objects: directory(path.join(base, 'objects'), create), movies: directory(path.join(base, 'movies'), create)};
}
function fileExists(p) {
  try { fs.lstatSync(p); return true; } catch (e) { if (e.code === 'ENOENT') return false; throw e; }
}
function readFile(p, expected) {
  // Refuse symlink or special-file entries and bound allocation even with a
  // bad on-disk length. The host library is not a multi-writer database.
  if (!fs.lstatSync(p).isFile()) fail('not a regular file: ' + p);
  const fd = fs.openSync(p, fs.constants.O_RDONLY | (fs.constants.O_NOFOLLOW ?? 0));
  try {
    const s = fs.fstatSync(fd);
    if (!s.isFile() || !validSize(s.size) || (expected !== undefined && s.size !== expected)) fail('invalid file length: ' + p);
    const bytes = Buffer.alloc(s.size);
    let at = 0;
    while (at < bytes.length) {
      const n = fs.readSync(fd, bytes, at, bytes.length - at, at);
      if (!n) fail('short read: ' + p);
      at += n;
    }
    if (fs.fstatSync(fd).size !== s.size) fail('file changed during read: ' + p);
    return bytes;
  } finally { fs.closeSync(fd); }
}
// Publish through an exclusive hard link, or an explicitly requested rename.
// No partial object/file can masquerade as a finished one. Host filesystems
// must support same-directory links/renames; power-cut durable FS is R5 work.
function publish(p, bytes, replace = false) {
  const tmp = path.join(path.dirname(p), '.tmp-' + randomBytes(12).toString('hex'));
  let fd, made = false;
  try {
    fd = fs.openSync(tmp, 'wx'); made = true;
    fs.writeFileSync(fd, bytes); fs.fsyncSync(fd); fs.closeSync(fd); fd = undefined;
    if (replace) fs.renameSync(tmp, p);
    else fs.linkSync(tmp, p);
  } finally {
    if (fd !== undefined) fs.closeSync(fd);
    if (made && fileExists(tmp)) fs.unlinkSync(tmp);
  }
}
function getObject(d, digest, expected) {
  const name = objectName(digest);
  try { return readFile(path.join(d.objects, name), expected); }
  catch (e) { fail(name + ': ' + e.message); }
}

export function addMovie(root, id, input, {replace = false, minBytes = MIN_OBJECT_BYTES} = {}) {
  movieId(id);
  const d = dirs(root, true), dest = path.join(d.movies, id + '.tlfsref');
  if (fileExists(dest)) {
    if (!replace) fail('movie already exists; use --replace explicitly');
    if (!fs.lstatSync(dest).isFile()) fail('refusing to replace a non-regular recipe');
  }
  const blocks = [], movie = packMovie(input, {onBlock: b => blocks.push(b)});
  const stats = {id, movieBytes: movie.length, recipeBytes: 0, newObjects: 0, newBytes: 0, reusedObjects: 0, reusedBytes: 0};
  const seen = new Set();
  const recipe = makeRecipe(movie, blocks, (digest, bytes) => {
    const name = objectName(digest), p = path.join(d.objects, name);
    if (seen.has(name)) return; // multiple references, one physical object
    seen.add(name);
    if (fileExists(p)) {
      if (!getObject(d, digest, bytes.length).equals(bytes)) fail('existing object differs: ' + name);
      stats.reusedObjects++; stats.reusedBytes += bytes.length;
    } else {
      try { publish(p, bytes); stats.newObjects++; stats.newBytes += bytes.length; }
      catch (e) {
        if (e.code !== 'EEXIST' || !getObject(d, digest, bytes.length).equals(bytes)) throw e;
        stats.reusedObjects++; stats.reusedBytes += bytes.length;
      }
    }
  }, minBytes);
  // Resolve before publishing the recipe. Objects shared by this or other
  // movies cannot be edited in place, and an incomplete import has no recipe.
  if (!resolveRecipe(recipe, (digest, n) => getObject(d, digest, n)).equals(Buffer.from(movie))) fail('internal round trip mismatch');
  publish(dest, recipe, replace);
  stats.recipeBytes = recipe.length;
  return stats;
}

export function readMovie(root, id) {
  movieId(id);
  if (fs.lstatSync(root).isFile()) return readArchiveMovie(root, id);
  const d = dirs(root);
  return resolveRecipe(readFile(path.join(d.movies, id + '.tlfsref')), (digest, n) => getObject(d, digest, n));
}
export function extractMovie(root, id, dest) {
  const bytes = readMovie(root, id);
  publish(dest, bytes); // explicit extraction never overwrites
  return bytes.length;
}
export function inspectLibrary(root) {
  if (fs.lstatSync(root).isFile()) return inspectArchive(root);
  const d = dirs(root), recipes = [], objects = new Map(), used = new Set();
  for (const name of fs.readdirSync(d.objects).sort()) {
    if (name.endsWith('.tlfsobj') && HASH.test(name.slice(0, -8))) {
      const b = readFile(path.join(d.objects, name));
      if (!sha256(b).equals(Buffer.from(name.slice(0, -8), 'hex'))) fail('object hash mismatch: ' + name);
      objects.set(name, b.length);
    }
  }
  for (const name of fs.readdirSync(d.movies).sort()) {
    if (!name.endsWith('.tlfsref')) continue;
    const id = movieId(name.slice(0, -8)), b = readFile(path.join(d.movies, name)), r = parseRecipe(b);
    resolveRecipe(b, (digest, n) => { used.add(objectName(digest)); return getObject(d, digest, n); });
    recipes.push({id, movieBytes: r.movieBytes, recipeBytes: b.length, objectRefs: r.runs.filter(run => run.type === OBJECT).length});
  }
  const sum = xs => xs.reduce((a, b) => a + b, 0);
  const movieBytes = sum(recipes.map(r => r.movieBytes)), recipeBytes = sum(recipes.map(r => r.recipeBytes));
  const objectBytes = sum([...objects.values()]);
  const orphanBytes = sum([...objects].filter(([name]) => !used.has(name)).map(([, n]) => n));
  return {recipes, movieBytes, recipeBytes, objectBytes, storedBytes: recipeBytes + objectBytes,
    objectCount: objects.size, usedObjects: used.size, orphanBytes,
    savedBytes: movieBytes - recipeBytes - objectBytes}; // actual payload bytes, excludes filesystem overhead
}

// The optional single-file TLFL archive removes one-file-per-object overhead
// on the device filesystem. It keeps the TLFR recipes and the exact raw
// objects, with sorted fixed-size indexes for a bounded-memory reader later.
// Orphaned objects are omitted; the editable source library is NOT changed.
export function packLibrary(root, dest) {
  const d = dirs(root), recipes = [], objects = new Map();
  let budget = LIBRARY_HEADER;
  const reserve = n => { if (n > MAX_FILE_BYTES - budget) fail('archive file limit'); budget += n; };
  for (const name of fs.readdirSync(d.movies).sort()) {
    if (!name.endsWith('.tlfsref')) continue;
    const id = movieId(name.slice(0, -8)), bytes = readFile(path.join(d.movies, name));
    if (recipes.length === MAX_RUNS) fail('archive movie count limit');
    reserve(bytes.length + MOVIE_RECORD);
    resolveRecipe(bytes, (digest, n) => {
      const key = digest.toString('hex');
      if (!objects.has(key)) {
        if (objects.size === MAX_RUNS) fail('archive object count limit');
        reserve(n + OBJECT_RECORD);
        objects.set(key, getObject(d, digest, n));
      }
      return objects.get(key);
    });
    recipes.push({id, bytes});
  }
  if (!recipes.length || recipes.length > MAX_RUNS || objects.size > MAX_RUNS) fail('archive count limits');
  recipes.sort((a, b) => a.id < b.id ? -1 : a.id > b.id ? 1 : 0);
  const entries = [...objects].sort(([a], [b]) => a < b ? -1 : a > b ? 1 : 0);
  const movieTable = LIBRARY_HEADER + entries.length * OBJECT_RECORD;
  const payload = movieTable + recipes.length * MOVIE_RECORD;
  const bytes = payload + entries.reduce((n, [, b]) => n + b.length, 0) + recipes.reduce((n, r) => n + r.bytes.length, 0);
  if (!validSize(bytes)) fail('archive file limit');
  const out = Buffer.alloc(bytes);
  [LIBRARY_MAGIC, LIBRARY_VERSION, LIBRARY_HEADER, bytes, entries.length, recipes.length,
    LIBRARY_HEADER, movieTable, payload, 0].forEach((v, i) => out.writeUInt32LE(v, i * 4));
  let at = payload;
  for (let i = 0; i < entries.length; i++) {
    const [hash, b] = entries[i], r = LIBRARY_HEADER + i * OBJECT_RECORD;
    Buffer.from(hash, 'hex').copy(out, r);
    out.writeUInt32LE(at, r + 32); out.writeUInt32LE(b.length, r + 36);
    b.copy(out, at); at += b.length;
  }
  for (let i = 0; i < recipes.length; i++) {
    const {id, bytes: b} = recipes[i], r = movieTable + i * MOVIE_RECORD;
    Buffer.from(id, 'ascii').copy(out, r);
    out.writeUInt32LE(at, r + 64); out.writeUInt32LE(b.length, r + 68);
    b.copy(out, at); at += b.length;
  }
  out.writeUInt32LE(crc32(out, 0, out.length, 36), 36);
  // Check the same reader prior to publishing the archive. The compact
  // delivery file is immutable and a new export never overwrites it.
  const parsed = parseArchive(out);
  for (const id of parsed.recipes.keys()) archiveMovie(parsed, id);
  publish(dest, out);
  return {archiveBytes: bytes, objects: entries.length, movies: recipes.length, indexBytes: payload};
}

export function parseArchive(input) {
  const b = Buffer.isBuffer(input) ? input : Buffer.from(input);
  if (!validSize(b.length) || b.length < LIBRARY_HEADER || b.readUInt32LE(0) !== LIBRARY_MAGIC ||
      b.readUInt32LE(4) !== LIBRARY_VERSION || b.readUInt32LE(8) !== LIBRARY_HEADER ||
      b.readUInt32LE(12) !== b.length || b.readUInt32LE(24) !== LIBRARY_HEADER) fail('invalid archive header/version/size');
  for (let i = 40; i < LIBRARY_HEADER; i += 4) if (b.readUInt32LE(i)) fail('archive reserved fields');
  if (crc32(b, 0, b.length, 36) !== b.readUInt32LE(36)) fail('archive checksum mismatch');
  const no = b.readUInt32LE(16), nm = b.readUInt32LE(20), mt = b.readUInt32LE(28), pt = b.readUInt32LE(32);
  if (no > MAX_RUNS || !nm || nm > MAX_RUNS || no > (b.length - LIBRARY_HEADER) / OBJECT_RECORD ||
      mt !== LIBRARY_HEADER + no * OBJECT_RECORD || nm > (b.length - mt) / MOVIE_RECORD ||
      pt !== mt + nm * MOVIE_RECORD) fail('archive directory bounds');
  const objects = new Map(), recipes = new Map();
  let at = pt, prior = '';
  function body(offset, len) {
    if (offset !== at || !validSize(len) || len > b.length - at) fail('archive payload bounds');
    at += len; return b.subarray(offset, at);
  }
  for (let i = 0; i < no; i++) {
    const r = LIBRARY_HEADER + i * OBJECT_RECORD, key = b.subarray(r, r + 32).toString('hex');
    if (key <= prior) fail('duplicate or unsorted archive object');
    prior = key;
    objects.set(key, body(b.readUInt32LE(r + 32), b.readUInt32LE(r + 36)));
  }
  prior = '';
  for (let i = 0; i < nm; i++) {
    const r = mt + i * MOVIE_RECORD, name = b.subarray(r, r + 64), end = name.indexOf(0);
    if (end >= 0 && name.subarray(end).some(c => c !== 0)) fail('archive movie ID padding');
    // latin1 preserves invalid high bytes, which the ID regex then rejects.
    const id = movieId(name.subarray(0, end < 0 ? 64 : end).toString('latin1'));
    if (id <= prior) fail('duplicate or unsorted archive movie ID');
    prior = id;
    recipes.set(id, body(b.readUInt32LE(r + 64), b.readUInt32LE(r + 68)));
  }
  if (at !== b.length) fail('archive has trailing bytes');
  return {objects, recipes, archiveBytes: b.length, indexBytes: pt};
}
function archiveMovie(archive, id) {
  movieId(id);
  const recipe = archive.recipes.get(id);
  if (!recipe) fail('movie not found in archive: ' + id);
  return resolveRecipe(recipe, (digest, n) => {
    const key = digest.toString('hex'), b = archive.objects.get(key);
    if (!b || b.length !== n) fail('missing or wrong-size archive object: ' + key);
    return b;
  });
}
export function readArchiveMovie(file, id) { return archiveMovie(parseArchive(readFile(file)), id); }
export function inspectArchive(file) {
  const a = parseArchive(readFile(file)), recipes = [];
  const sum = xs => xs.reduce((x, y) => x + y, 0);
  for (const [hash, b] of a.objects) if (sha256(b).toString('hex') !== hash) fail('object hash mismatch: ' + hash);
  for (const [id, b] of a.recipes) {
    const movie = archiveMovie(a, id), r = parseRecipe(b);
    recipes.push({id, movieBytes: movie.length, recipeBytes: b.length, objectRefs: r.runs.filter(x => x.type === OBJECT).length});
  }
  const movieBytes = sum(recipes.map(r => r.movieBytes)), recipeBytes = sum(recipes.map(r => r.recipeBytes));
  return {recipes, movieBytes, recipeBytes, objectBytes: sum([...a.objects.values()].map(b => b.length)), storedBytes: a.archiveBytes,
    objectCount: a.objects.size, indexBytes: a.indexBytes, savedBytes: movieBytes - a.archiveBytes};
}

if (process.argv[1] && path.resolve(process.argv[1]) === fileURLToPath(import.meta.url)) {
  const [cmd, root, id, source, ...flags] = process.argv.slice(2);
  try {
    if (cmd === 'add' && root && id && source && flags.every(f => f === '--unpacked' || f === '--replace') && new Set(flags).size === flags.length)
      console.log(JSON.stringify(addMovie(root, id, flags.includes('--unpacked') ? readUnpacked(source) : loadInputs(source), {replace: flags.includes('--replace')}), null, 2));
    else if (cmd === 'extract' && root && id && source && !flags.length)
      console.log('extracted ' + extractMovie(root, id, source) + ' bytes');
    else if (cmd === 'pack' && root && id && source === undefined) console.log(JSON.stringify(packLibrary(root, id), null, 2));
    else if (cmd === 'inspect' && root && id === undefined) console.log(JSON.stringify(inspectLibrary(root), null, 2));
    else { console.error('node studio/movie-library.mjs add LIB ID OUT_OR_DEV_DIR [--unpacked] [--replace]\n' +
      'node studio/movie-library.mjs pack LIB FILE.tlfslib\nnode studio/movie-library.mjs extract LIB_OR_TLFSLIB ID MOVIE.tlfsmovie\nnode studio/movie-library.mjs inspect LIB_OR_TLFSLIB'); process.exitCode = 2; }
  } catch (e) { console.error(e.message); process.exitCode = 1; }
}
