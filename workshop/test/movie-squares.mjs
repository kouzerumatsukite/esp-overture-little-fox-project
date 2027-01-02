#!/usr/bin/env node
// Pictures in packed squares (studio/squares.mjs): node movie-squares.mjs HOST MOVIE.tlfsmovie, with HOST from a PC build with MOVIE=1 in colour.
// The packer and its unpacker, tables that point to the wrong place, and damaged squares with checksums that are right: those must play to the end.
import {spawnSync} from 'node:child_process'; import fs from 'node:fs'; import os from 'node:os'; import path from 'node:path';
import {crc32, tagWord, FEATURE_SQUARES, SQUARE_AT, FAR_AT, HEADER_BYTES, DIR_STRIDE} from '../../studio/movie.mjs';
import {packSquare, unpackSquare, cutSquares, SQUARE} from '../../studio/squares.mjs';
let seed = 7; const random = n => (seed = (Math.imul(seed, 1103515245) + 12345) >>> 0, Math.floor(seed / 4294967296 * n));
for (let k = 0; k < 120; k++) { const colors = 1 + random(k % 40 + 1), long = 1 + random(90), d = new Uint8Array(SQUARE); for (let i = 0; i < SQUARE;) { const v = random(colors), from = random(4) && i > 64 ? i - 32 : -1; for (let n = 1 + random(long); n-- && i < SQUARE; i++) d[i] = from < 0 ? v : d[i - 32]; } if (Buffer.compare(Buffer.from(unpackSquare(packSquare(d))), Buffer.from(d))) throw Error('a square came back changed'); }
{ const d = Uint8Array.from({length: 40 * 33}, (_, i) => i % 7 + 1), q = cutSquares(d, 40, 33); if (q.length !== 4 || q[3][7] !== d[32 * 40 + 39] || q[3][8]) throw Error('the squares are cut wrongly'); }
const [host, file] = process.argv.slice(2), good = fs.readFileSync(file), dir = fs.mkdtempSync(path.join(os.tmpdir(), 'movie-squares-')), f = path.join(dir, 'm.tlfsmovie');
const get = (b, at) => b.readUInt32LE(at), put = (b, at, v) => { b.writeUInt32LE(v >>> 0, at); };
const entry = (b, tag) => { for (let i = 0; i < get(b, 20); i++) { const e = HEADER_BYTES + i * DIR_STRIDE; if (get(b, e) === tagWord(tag)) return {e, at: get(b, e + 8), bytes: get(b, e + 12)}; } throw Error(tag + ' is missing'); };
const seal = b => { for (let i = 0; i < get(b, 20); i++) { const e = HEADER_BYTES + i * DIR_STRIDE, at = get(b, e + 8); put(b, e + 20, crc32(b, at, at + get(b, e + 12))); } put(b, 52, crc32(b, 0, b.length, 52)); fs.writeFileSync(f, b); };
if (!(get(good, 28) & FEATURE_SQUARES)) throw Error('this movie has no squares');
const dots = entry(good, 'DOTS'), room = (dots.bytes - 16) / 4, scenes = entry(good, 'SCEN'), all = [];
for (let i = 0; i < get(good, scenes.at + 8); i++) { const art = get(good, scenes.at + 16 + i * 96 + 88), pics = get(good, art + 8); for (let k = 0; k < get(good, art + 12); k++) { const p = pics + k * 20, at = get(good, p); if (at >= SQUARE_AT && at < FAR_AT) all.push({p, own: get(good, art + 4), table: get(good, art) + (at - SQUARE_AT) * 4, many: (get(good, p + 4) + 31 >> 5) * (get(good, p + 8) + 31 >> 5)}); } }
const q = all.find(q => get(good, q.table)), t = get(good, q.table); let n = 0;
const refuse = (name, change, wants = 'points outside') => { const b = Buffer.from(good); change(b); seal(b); const r = spawnSync(host, ['--check', f], {encoding: 'utf8'}); if (r.status !== 1 || !r.stdout.includes(wants)) throw Error(`${name}: expected "${wants}", got status ${r.status}: ${r.stdout}${r.stderr}`); n++; };
refuse('a square behind the end', b => put(b, q.table, (t & 0xFFF00000) | room));
refuse('a square that reaches over the end', b => put(b, q.table, 1024 << 20 | room - 255));
refuse('a square that is too long', b => put(b, q.table, 1025 << 20));
refuse('a square without bytes', b => put(b, q.table, 5));
refuse('a table behind the end', b => put(b, q.p, SQUARE_AT + q.own - q.many + 1));
refuse('squares and far at once', b => put(b, q.p, get(b, q.p) + FAR_AT));
refuse('squares that nobody asked for', b => put(b, 28, get(b, 28) & ~FEATURE_SQUARES));
refuse('squares that do not exist for this player', b => put(b, 28, get(b, 28) | 8), 'header');
for (let k = 0; k < 4; k++) { const b = Buffer.from(good); for (let i = 0; i < 4000; i++) b[dots.at + 16 + random(dots.bytes - 16)] = random(3) ? random(256) : 255; seal(b); const r = spawnSync(host, ['--movie', f, '/dev/null', '/dev/null', '0'], {encoding: 'utf8', env: {...process.env, AS_CHIP: k & 1 ? '1' : undefined}}); if (r.status) throw Error(`a movie with damaged squares stopped the player: ${r.status} ${r.signal} ${r.stderr.slice(0, 2000)}`); }
fs.rmSync(dir, {recursive: true}); console.log(`movie-squares: ${all.length} pictures in squares, ${(dots.bytes / 1024).toFixed(0)} KB, ${n} broken movies refused, 4 damaged ones played to the end`);
