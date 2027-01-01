#!/usr/bin/env node
// A movie with far pictures (the section DOTS, docs/espmovie-format.md): node movie-far.mjs HOST MOVIE.tlfsmovie
// HOST: host of a PC build with MOVIE=1 in the same colours. Breaks the movie in every way that could make the player read dots from somewhere
// else, with checksums that are right, and sees that both ways of checking refuse it with the same words.
import {spawnSync} from 'node:child_process'; import fs from 'node:fs'; import os from 'node:os'; import path from 'node:path';
import {crc32, tagWord, FEATURE_FAR, FAR_AT, HEADER_BYTES, DIR_STRIDE} from '../../studio/movie.mjs';
const [host, file] = process.argv.slice(2), dir = fs.mkdtempSync(path.join(os.tmpdir(), 'movie-far-')), good = fs.readFileSync(file);
const get = (b, at) => b.readUInt32LE(at), put = (b, at, v) => b.writeUInt32LE(v >>> 0, at);
const entry = (b, tag) => { for (let i = 0; i < get(b, 20); i++) { const e = HEADER_BYTES + i * DIR_STRIDE; if (get(b, e) === tagWord(tag)) return {e, at: get(b, e + 8), bytes: get(b, e + 12), last: i + 1 === get(b, 20)}; } return null; };
const seal = b => { for (let i = 0; i < get(b, 20); i++) { const e = HEADER_BYTES + i * DIR_STRIDE, at = get(b, e + 8), n = get(b, e + 12); if (at + n <= b.length) put(b, e + 20, crc32(b, at, at + n)); } put(b, 52, crc32(b, 0, b.length, 52)); return b; };
const check = (name, b) => { const f = path.join(dir, 'm.tlfsmovie'); fs.writeFileSync(f, b); const r = spawnSync(host, ['--check', f], {encoding: 'utf8'}); return {status: r.status, text: r.stdout + r.stderr}; };
const dots = entry(good, 'DOTS');
if (!dots) { console.log('movie-far: this movie is small enough and has no far pictures, nothing to test'); process.exit(0); }
if (!dots.last || !(get(good, 28) & FEATURE_FAR)) throw Error('DOTS must be the last section, and the header must ask for it');
if (check('good', good).status !== 0) throw Error('the movie itself is refused');
// the first picture of a scene that is far away: where its record lies, and how many words its scene has for itself
const far = b => { const s = entry(b, 'SCEN'); for (let i = 0; i < get(b, s.at + 8); i++) { const art = get(b, s.at + 16 + i * 96 + 22 * 4), pics = get(b, art + 8), many = get(b, art + 12); for (let k = 0; k < many; k++) { const p = pics + k * 20; if (get(b, p) >= FAR_AT && get(b, p + 4)) return {p, art, own: get(b, art + 4), halves: get(b, art + 88)}; } } throw Error('no far picture'); };
const q = far(good), unit = q.halves ? 8 : 4, room = (dots.bytes - 16) / 4 * unit, size = get(good, q.p + 4) * get(good, q.p + 8); let n = 0;
const refuse = (name, change, wants) => { const b = Buffer.from(good); change(b); const r = check(name, seal(b)); if (r.status !== 1 || !r.text.includes(wants)) throw Error(`${name}: expected "${wants}", got status ${r.status}: ${r.text}`); n++; };
refuse('a far picture that reaches one dot too far', b => put(b, q.p, FAR_AT + room - size + 1), 'points outside');
refuse('a far picture that begins behind the end', b => put(b, q.p, 0xffffffff), 'points outside');
refuse('a near picture where there are no dots', b => put(b, q.p, q.own * unit), 'points outside');
refuse('a far picture that grew', b => { put(b, q.p, FAR_AT + room - size); put(b, q.p + 4, get(b, q.p + 4) + 1); }, 'points outside');
refuse('DOTS that nobody asked for', b => put(b, 28, get(b, 28) & ~FEATURE_FAR), 'list of sections');
refuse('asked for, and not there', b => { put(b, dots.e, tagWord('ZZZZ')); put(b, dots.e + 4, 0); }, 'is missing');
refuse('DOTS that one may ignore', b => put(b, dots.e + 4, 0), 'list of sections');
refuse('DOTS with records', b => put(b, dots.at + 8, 1), 'section is broken');
{ const b = Buffer.from(good), e = entry(b, 'NAME'); if (e) { put(b, e.e, tagWord('DOTS')); put(b, e.e + 4, 1); put(b, dots.e, tagWord('NAME')); put(b, dots.e + 4, 0); const r = check('order', seal(b)); if (r.status !== 1) throw Error('DOTS before another section was taken'); n++; } }
{ const r = spawnSync(host, ['--movie', file, path.join(dir, 'v'), path.join(dir, 's'), '0', '0', '2'], {encoding: 'utf8'}); if (r.status) throw Error('it does not play'); }
fs.rmSync(dir, {recursive: true}); console.log(`movie-far: ${(dots.bytes / 1024).toFixed(0)} KB of far pictures, ${n} broken movies refused`);
