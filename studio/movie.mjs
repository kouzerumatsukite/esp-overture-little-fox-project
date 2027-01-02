// The movie package (.tlfsmovie): how its bytes are laid out. docs/espmovie-format.md is the description, engine/movie.c the reader on the chip.
// Everything is a little-endian 32-bit word. Offsets count from the first byte of the file. Nothing here knows C or the chip's addresses.
export const MAGIC = 0x4d464c54;                          // 'TLFM'
export const VERSION_MAJOR = 1, VERSION_MINOR = 0, HEADER_BYTES = 64, DIR_STRIDE = 24, DIR_MAX = 32, PREFIX_BYTES = 16, SCHEMA = 1;
export const NONE = 0xFFFFFFFF;
export const LOGICAL_W = 128, LOGICAL_H = 48, BEAT_UNITS = 256;
// Every section: its tag, the bytes of one record, and whether a movie must have it. The order is the order in the file.
export const SECTIONS = [
  ['META', 64, true], ['ARTS', 24, true], ['PART', 20, true], ['ROLE', 16, true], ['WRLD', 32, true], ['TIME', 32, true], ['STRY', 64, true],
  ['SCEN', 96, true], ['PLAY', 32, true], ['SONG', 8, true], ['CUES', 12, false], ['NAME', 8, false], ['DOTS', 4, false],
];
export const tagWord = t => (t.charCodeAt(0) | t.charCodeAt(1) << 8 | t.charCodeAt(2) << 16 | t.charCodeAt(3) << 24) >>> 0;
export const FEATURE_RGBA = 1;                           // required_features, bit 0: pictures and parts have RGBA8888 palettes, one byte a dot
export const FEATURE_FAR = 2;                            // bit 1: a section DOTS, the last one, with pictures that may lie where the chip cannot look directly
export const FAR_AT = 0x80000000;                        // such a picture counts its dots from the first word of DOTS
export const FEATURE_SQUARES = 4;                        // bit 2: pictures in packed squares, in DOTS too. Their `at`: where the words for the squares begin
export const SQUARE_AT = 0x40000000;
export const ROLE_NONE = 0, ROLE_ART = 1, ROLE_PART = 2, ROLE_WORDS = 3;

const TABLE = (() => { const t = new Uint32Array(256); for (let n = 0; n < 256; n++) { let c = n; for (let k = 0; k < 8; k++) c = c & 1 ? 0xEDB88320 ^ c >>> 1 : c >>> 1; t[n] = c >>> 0; } return t; })();
export function crc32(bytes, from = 0, to = bytes.length, zeroAt = -1) {   // CRC-32/ISO-HDLC; the four bytes at zeroAt count as zero
  let c = 0xFFFFFFFF;
  for (let i = from; i < to; i++) c = TABLE[(c ^ (i >= zeroAt && i < zeroAt + 4 ? 0 : bytes[i])) & 255] ^ c >>> 8;
  return (c ^ 0xFFFFFFFF) >>> 0;
}
export const bytesToWords = b => { const o = []; for (let i = 0; i < b.length; i += 4) o.push(((b[i] | (b[i + 1] ?? 0) << 8 | (b[i + 2] ?? 0) << 16 | (b[i + 3] ?? 0) << 24) >>> 0)); return o; };
export const halvesToWords = h => { const o = []; for (let i = 0; i < h.length; i += 2) o.push(((h[i] & 0xFFFF) | (h[i + 1] ?? 0) << 16) >>> 0); return o; };
const word = v => { if (!Number.isInteger(v) || v < -0x80000000 || v > 0xFFFFFFFF) throw Error('not a 32-bit number: ' + v); return v >>> 0; };

// A section that is being made: records of equal size, and words after them that the records point at. Where a field points into its words it
// holds an Offset, which becomes a file offset when the file is laid out. The same words twice are kept once.
export class Offset { constructor(at, section, more = 0) { this.at = at; this.section = section; this.more = more; } }   // more: bytes behind it
export class Section {
  constructor(tag, stride) { this.tag = tag; this.stride = stride; this.records = []; this.words = []; this.kept = new Map(); this.blocks = []; }
  put(list) {                                            // words; returns an Offset, or 0 for an empty list
    if (!list.length) return 0;
    const key = list.map(v => v instanceof Offset ? '@' + v.at : v).join(','); if (this.kept.has(key)) return this.kept.get(key);
    const at = new Offset(this.words.length, this);
    // Offset-free payload blocks can be stored verbatim in a shared library,
    // independent of their eventual position in any movie.
    if (!list.some(v => v instanceof Offset)) this.blocks.push({at: at.at, words: list.length});
    for (const v of list) this.words.push(v instanceof Offset ? v : word(v)); this.kept.set(key, at); return at;
  }
  record(fields) {
    if (fields.length * 4 > this.stride) throw Error(`${this.tag}: a record of ${fields.length} words is too big`);
    this.records.push([...fields, ...Array(this.stride / 4 - fields.length).fill(0)]); return this.records.length - 1;
  }
}

// Lays the sections out one after the other and writes the file: header, directory, then every section with its prefix, its records and its words.
export function writeMovie(sections, {durationMs, required = 0, optional = 0, onBlock, maxBytes = Infinity, nearBytes = Infinity}) {
  const dirAt = HEADER_BYTES, dirBytes = sections.length * DIR_STRIDE; if (sections.length > DIR_MAX) throw Error('too many sections');
  let at = dirAt + dirBytes; const placed = sections.map(s => { const start = at, table = start + PREFIX_BYTES, words = table + s.records.length * s.stride, end = words + s.words.length * 4; at = end; return {s, start, table, words, end}; });
  if (!Number.isSafeInteger(at) || at > maxBytes) throw Error(`movie: package is ${at} bytes; target cache limit is ${maxBytes} bytes`);
  const near = placed.at(-1).s.tag === 'DOTS' ? placed.at(-1).start : at;   // what the chip must be able to look at directly
  if (near > nearBytes) throw Object.assign(Error(`movie: package is ${near} bytes; target cache limit is ${nearBytes} bytes`), {over: near - nearBytes});
  const out = new Uint32Array(at / 4), file = new Uint8Array(out.buffer), put = (byte, v) => { out[byte / 4] = word(v); };
  const wordsOf = new Map(placed.map(p => [p.s, p.words])), resolve = (p, v) => v instanceof Offset ? (wordsOf.get(v.section) ?? p.words) + v.at * 4 + v.more : v;
  for (const p of placed) {
    put(p.start, SCHEMA); put(p.start + 4, p.s.stride); put(p.start + 8, p.s.records.length); put(p.start + 12, p.s.records.length ? p.table : 0);
    p.s.records.forEach((r, i) => r.forEach((v, k) => put(p.table + i * p.s.stride + k * 4, resolve(p, v))));
    p.s.words.forEach((v, i) => put(p.words + i * 4, resolve(p, v)));
  }
  const required_ = new Set([...SECTIONS.filter(q => q[2]).map(q => q[0]), 'DOTS']);   // DOTS need not be there, but who has it must know it
  placed.forEach((p, i) => {
    const e = dirAt + i * DIR_STRIDE; put(e, tagWord(p.s.tag)); put(e + 4, required_.has(p.s.tag) ? 1 : 0); put(e + 8, p.start); put(e + 12, p.end - p.start); put(e + 16, p.s.records.length); put(e + 20, crc32(file, p.start, p.end));
  });
  [MAGIC, VERSION_MAJOR | VERSION_MINOR << 16, HEADER_BYTES, at, dirAt, sections.length, DIR_STRIDE, required, optional, LOGICAL_W, LOGICAL_H, durationMs, BEAT_UNITS, 0, 0, 0].forEach((v, i) => put(i * 4, v));
  put(52, crc32(file, 0, at, 52));
  // Only trace actual, unique puts, never records containing relocated
  // addresses. Offsets in the finished movie itself remain unchanged.
  if (onBlock) for (const p of placed) for (const b of p.s.blocks)
    onBlock({section: p.s.tag, offset: p.words + b.at * 4, bytes: b.words * 4});
  return file;
}
