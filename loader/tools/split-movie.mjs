// A TLFS movie as a folder for the chip: one file per section, so that a change to one section means uploading
// that file and the small head again, not the whole movie. loader/tlfs-device.c reads such a folder read-only.
//
//   node loader/tools/split-movie.mjs MOVIE.tlfsmovie DIR      writes DIR/head.tlfs and DIR/<TAG>.tlfs
//   node loader/tools/split-movie.mjs --join DIR OUT.tlfsmovie   puts them back together, byte for byte
//
// head.tlfs is the movie's first bytes up to its first section: the 64-byte header and the section directory,
// with every section's length and CRC and the whole movie's CRC. Each <TAG>.tlfs (META.tlfs, ARTS.tlfs, ...) is
// exactly that section's bytes. Joined at the directory's offsets, with zero bytes between sections as the packer
// writes them, the files give back the packed movie, so the chip checks a folder with the same TLFS checks and
// compares it with the cache byte for byte. Upload the changed section files first and head.tlfs last: until the
// head is new, the sections do not match its CRCs and the chip refuses the folder rather than mix old and new.
import {readFileSync, writeFileSync, mkdirSync, readdirSync, existsSync} from 'node:fs';
import {join} from 'node:path';

const HEADER = 64, ENTRY = 24, MAX = 32;
const fail = why => { console.error('split-movie: ' + why); process.exit(1); };
const tagName = word => String.fromCharCode(word & 255, word >>> 8 & 255, word >>> 16 & 255, word >>> 24);
const goodTag = name => /^[A-Z0-9]{4}$/.test(name);

// The directory of a movie's first bytes, checked enough to split or join safely (the chip checks the rest).
export function directory(head, fileBytes = null) {
  if (head.length < HEADER) fail('shorter than a TLFS header');
  const v = new DataView(head.buffer, head.byteOffset, head.byteLength), w = i => v.getUint32(i * 4, true);
  if (tagName(w(0)) !== 'TLFM' || w(2) !== HEADER || w(4) !== HEADER || w(6) !== ENTRY) fail('not a TLFS movie header');
  const bytes = w(3), count = w(5);
  if (fileBytes !== null && bytes !== fileBytes) fail('the header gives another length than the file has');
  if (!count || count > MAX || HEADER + count * ENTRY > head.length) fail('a bad section count');
  const sections = [];
  for (let i = 0; i < count; ++i) {
    const at = HEADER + i * ENTRY, name = tagName(v.getUint32(at, true)), offset = v.getUint32(at + 8, true), length = v.getUint32(at + 12, true);
    if (!goodTag(name)) fail('a section tag that cannot be a file name');
    if (sections.some(s => s.name === name)) fail('a section tag twice');
    const last = sections.length ? sections.at(-1).offset + sections.at(-1).length : HEADER + count * ENTRY;
    if (offset < last || offset % 4 || length % 4 || length > bytes - offset) fail('sections out of order or past the end');
    sections.push({name, offset, length});
  }
  return {bytes, sections, headBytes: sections[0].offset};
}

export function split(movie, dir) {
  const {sections, headBytes} = directory(movie, movie.length);
  let end = headBytes;
  for (const s of sections) {                          // between sections, and after the last one, only zero bytes
    if (movie.subarray(end, s.offset).some(b => b)) fail('nonzero bytes between sections');
    end = s.offset + s.length;
  }
  if (movie.subarray(end).some(b => b)) fail('nonzero bytes after the last section');
  if (existsSync(dir) && readdirSync(dir).length) fail('the output folder is not empty');
  mkdirSync(dir, {recursive: true});
  writeFileSync(join(dir, 'head.tlfs'), movie.subarray(0, headBytes));
  for (const s of sections) writeFileSync(join(dir, s.name + '.tlfs'), movie.subarray(s.offset, s.offset + s.length));
  return sections.length + 1;
}

export function join_(dir) {
  const head = readFileSync(join(dir, 'head.tlfs')), {bytes, sections, headBytes} = directory(head);
  if (head.length !== headBytes) fail('head.tlfs does not end where the first section starts');
  const movie = new Uint8Array(bytes);
  movie.set(head);
  for (const s of sections) {
    const part = readFileSync(join(dir, s.name + '.tlfs'));
    if (part.length !== s.length) fail(s.name + '.tlfs has another length than head.tlfs says');
    movie.set(part, s.offset);
  }
  return movie;
}

if (process.argv[1] && import.meta.url === new URL('file://' + process.argv[1]).href) {
  const args = process.argv.slice(2);
  if (args[0] === '--join' && args.length === 3) writeFileSync(args[2], join_(args[1]));
  else if (args.length === 2) console.log(args[1] + ': ' + split(new Uint8Array(readFileSync(args[0])), args[1]) + ' files');
  else fail('see the top of loader/tools/split-movie.mjs');
}
