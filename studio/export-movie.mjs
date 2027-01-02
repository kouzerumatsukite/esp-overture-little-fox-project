#!/usr/bin/env node
// Packs the show into one movie file (.tlfsmovie) for the player: node studio/export-movie.mjs OUT [--out FILE] [--c FILE]
// OUT is the folder of ./build.sh (build/overture): it reads only plain content there, never C. overture/gen.py writes OUT/movie/art.json
// (pictures, parts, the world, the beats), studio/build.mjs OUT/movie/show.json (story, scenes, cues), music/song-of-show.mjs the songs.
// The same inputs always give the same bytes. --c writes the movie as a C array too, for a firmware that carries its movie inside.
// --dots FILE: how often the words of every picture of a scene were read (host --dots FILE). If the movie is too big for the part of the flash that
// the chip can look at directly, the pictures that are read least go into the section DOTS, which may lie behind it.
// --squares: the pictures of scenes in colour are packed in squares (studio/squares.mjs), which all lie in DOTS. For players that know them.
// --keep FILE: pictures that stay as they are, as they are drawn all the time: lines with the numbers of scene and picture (quick-pictures.mjs).
// --plain FILE: pictures that are cut into squares, but the squares are not packed: the same lines. More room, and the chip only has to fetch them.
// --roles FILE: the numbers of the roles that the show uses (host --roles FILE writes them after it has played it); all other pictures stay out.
import {packSquare, cutSquares, rememberSquares, SQUARE} from './squares.mjs';
import fs from 'node:fs'; import path from 'node:path';
import {Section, Offset, writeMovie, bytesToWords, halvesToWords, ROLE_ART, ROLE_PART, ROLE_WORDS, FEATURE_RGBA, FEATURE_FAR, FEATURE_SQUARES, FAR_AT, SQUARE_AT, NONE} from './movie.mjs';
import {ROLES} from './movie-roles.mjs';
import {songWords, bankWords} from '../music/esptb.mjs';
import {readUnpacked, writeUnpacked} from './unpacked-movie.mjs';

export const LIMITS = {items: 48, rigs: 16, grounds: 8, tiles: 8, triggers: 8, songs: 8, sfx: 3, ms: 3600000, textBytes: 256, keys: 65535, cameraKeys: 255, packBytes: 782336, allBytes: 1830912};   // what the player has room for, engine/movie.h

const hex = v => typeof v === 'object' && v && 'hex' in v ? Buffer.from(v.hex, 'hex') : v;
// Which dots are far away? For each scene a list of pieces of its dots, in the order of the file. See farPieces() below.
export function packMovie(content, options = {}) {
  if (options.anySize || options.squares || !options.dots) return packOnce(content, options);
  const pieces = farPieces(content.show.scenes, options.dots); let far = 0;   // the first `far` of them, the coldest, are far away
  for (let want = 0;;) {
    try { return packOnce(content, {...options, far: new Set(pieces.slice(0, far))}); }
    catch (e) {
      if (!e.over || far === pieces.length) throw e;
      for (want = e.over; want > 0 && far < pieces.length; far++) want -= pieces[far].bytes;
    }
  }
}
// The dots of a scene in pieces: what belongs to one picture, or to several that overlap. Scenes may share all of their dots, and then also the pieces.
// Sorted by how often a byte of them is read while the show plays: pictures that fill the screen for a moment come before the foxes, which are always there.
export function scenePieces(scenes) {
  const shared = new Map();
  for (const [si, s] of scenes.entries()) {
    const a = s.art, key = a.pixels.join() + (a.halves ? 'h' : ''); let q = shared.get(key);
    if (!q) shared.set(key, q = {pixels: a.pixels, unit: a.halves ? 2 : 1, spans: [], scenes: []});
    q.scenes.push(si); a.pics.forEach(([at, w, h], pic) => { if (w * h) q.spans.push({from: at, to: at + w * h, scene: si, pic}); });
  }
  const list = [];
  for (const q of shared.values()) {
    q.spans.sort((a, b) => a.from - b.from || a.to - b.to); let p = null;
    for (const s of q.spans) { if (!p || s.from >= p.to) list.push(p = {of: q, from: s.from, to: s.to, pics: []}); p.to = Math.max(p.to, s.to); p.pics.push(s); }
  }
  for (const p of list) p.bytes = Math.ceil((p.to - p.from) / p.of.unit / 4) * 4;
  return list;
}
function farPieces(scenes, dots) {
  const reads = new Map(dots.map(([scene, pic, n]) => [scene + ' ' + pic, n])), list = scenePieces(scenes);
  for (const p of list) { const arrays = new Map(); for (const s of p.pics) arrays.set(s.scene + ' ' + s.pic, reads.get(s.scene + ' ' + s.pic) ?? 0); p.heat = [...arrays.values()].reduce((a, v) => a + v, 0) / p.bytes; }
  return list.sort((a, b) => a.heat - b.heat || b.bytes - a.bytes || a.from - b.from);
}
// The bytes of one piece. Two dots may share a byte
const pieceBytes = (p, from = p.from, to = p.to) => {
  const u = p.of.unit, out = new Uint8Array(Math.ceil((to - from) / u));
  for (let i = from; i < to; i++) { const byte = Math.floor(i / u), v = p.of.pixels[byte >> 2] >>> (byte & 3) * 8 & 255, k = i - from; if (u === 1) out[k] = v; else out[k >> 1] |= (i & 1 ? v >> 4 : v & 15) << (k & 1) * 4; }
  return out;
};
function packOnce({art, show, music, songs, bank}, {onBlock, roles, anySize, far, squares, keep, plain, pack = packSquare} = {}) {
  const color = art.color_art ?? 0;
  if (color && color !== 3) throw Error('movie: a movie in colour needs artwork with RGBA palettes (COLOR_ART=1 ST_PALETTE=3)');
  const S = {}; for (const [t, n] of [['META', 64], ['ARTS', color ? 28 : 24], ['PART', color ? 28 : 20], ['ROLE', 16], ['WRLD', 32], ['TIME', 32], ['STRY', 64], ['SCEN', 96], ['PLAY', 32], ['SONG', 8], ['CUES', 12], ['NAME', 8], ['DOTS', 4]]) S[t] = new Section(t, n);
  const fail = m => { throw Error('movie: ' + m); };
  // What lies where, in words for people: the player shows them while it loads. ASCII only, as its font has nothing else.
  const names = [], called = (at, name, more = 0) => {
    const text = String(name).normalize('NFKD').replace(/[^ -~]/g, '').trim().slice(0, 40);
    if (at && text) names.push([new Offset(at.at, at.section, more), text]);
  };
  // Limits of the current ESP8266 candidate profile, not arbitrary authoring limits.
  const duration = (n, where, allowZero = false) => {
    if (!Number.isInteger(n) || n < (allowZero ? 0 : 1) || n > LIMITS.ms) fail(`${where}: duration must be ${allowZero ? 0 : 1}–${LIMITS.ms} ms`);
  };
  const count = (n, lo, hi, where) => { if (n < lo || n > hi) fail(`${where}: ${n} records, expected ${lo}–${hi}`); };
  const range = (v, lo, hi, where) => {
    if (!Number.isInteger(v) || v < lo || v > hi) fail(`${where}: expected integer ${lo}–${hi}`);
  };
  const signed = (v, lo, hi, where) => {
    range(v, -0x80000000, 0xffffffff, where);
    range(v | 0, lo, hi, where);
  };
  const text = (words, where, lo, hi) => {
    for (let i = 0; i <= LIMITS.textBytes && i < words.length * 4; i++) {
      const c = (words[i >>> 2] >>> ((i & 3) * 8)) & 255;
      if (!c) return;
      if (c < lo || c > hi) fail(`${where}: byte ${i + 1} (${c}) is outside the supported text range ${lo}–${hi}`);
    }
    fail(`${where}: text must end within ${LIMITS.textBytes} bytes (plus NUL)`);
  };
  const ordered = (rows, where, strict) => {
    for (let i = 1; i < rows.length; i++)
      if (strict ? rows[i][0] <= rows[i-1][0] : rows[i][0] < rows[i-1][0])
        fail(`${where} record ${i + 1}: time is out of order`);
  };
  const keys = (rows, where) => {
    ordered(rows, where + ' key', false);
    for (const [i,k] of rows.entries()) {
      const w = `${where} key ${i + 1}`;
      range(k[0], 0, LIMITS.ms, w + ' time');
      signed(k[1], -1048576, 1048576, w + ' x');
      signed(k[2], -1048576, 1048576, w + ' y');
      range(k[3], 1, 4096, w + ' scale');
      range(k[7], 0, 5, w + ' easing');
      range(k[8], 0, 5, w + ' rotation easing');
    }
  };
  duration(music.ms, 'movie');
  count(songs.length, 1, LIMITS.songs - (show.sounds.room ? 1 : 0), 'songs (SFX bank occupies one song slot)');
  if (show.sounds.room && !bank) fail('SFX bank is missing');
  count(show.story.walk.length, 1, 0xffffffff, 'story walk');
  const glyphs = hex(art.letter_widths).length;
  show.story.says.forEach((q,i) => text(q[7], `dialogue record ${i + 1}`, q[5] & 256 ? 1 : 32, q[5] & 256 ? glyphs : 126));
  show.story.shouts.forEach((q,i) => text(q[6], `shout record ${i + 1}`, 1, glyphs));
  ordered(show.story.walk, 'story walk', true);
  const beat = art.beats;
  count(beat.ms.length, beat.count + 1, 0xffffffff, 'beat times');
  for (let i = 0; i <= beat.count; i++) {
    range(beat.ms[i], 0, 65535, `beat ${i} time`);
    if (i && beat.ms[i] <= beat.ms[i-1]) fail(`beat ${i}: time is not increasing`);
  }
  for (const [si,s] of show.scenes.entries()) {
    const name = `scene ${si + 1} "${s.name ?? ''}"`;
    duration(s.ms, name);
    count(s.cam.length, 1, LIMITS.cameraKeys, name + ' camera keys');
    count(s.cues.length, 0, LIMITS.keys, name + ' trigger cues');
    range(s.zoom, 1, 4096, name + ' zoom');
    keys(s.cam, name + ' camera');
    s.items.forEach((i,ii) => {
      const where = `${name}, item ${ii + 1} "${i.name ?? ''}"`;
      count(i.key.length, 1, LIMITS.keys, where + ' keys');
      range(i.kind, 0, 5, where + ' kind');
      keys(i.key, where);
    });
  }
  show.played.forEach((p,i) => {
    duration(p.ms, `play record ${i + 1}`, true);
    range(p.scene, 0, show.scenes.length - 1, `play record ${i + 1} scene`);
    count(p.fires.length, 0, LIMITS.keys, `play record ${i + 1} fires`);
  });
  // ---- Pictures: one record each, in the order of their names; the same bytes are kept once ----
  // With a list of roles, only what the show uses goes in: those, what its scenes place by name, and what stands in the world if that is seen.
  const wants = roles && new Set(roles), used = name => { const r = ROLES.find(q => q[1] === name); return !wants || !!r && wants.has(r[0]); };
  const seen = !wants || used('tiles'), placed = new Set(show.scenes.flatMap(s => s.arts)), worldThings = seen ? art.world.things : [];
  for (const [, , n] of worldThings) placed.add(n);
  // 256 colours, whatever the picture needs: the checker then knows that no texel reads outside the movie
  const palette = (section, p) => p ? section.put([...p, ...Array(256 - p.length).fill(0)]) : 0;
  const artIndex = new Map(), byName = new Map(art.arts.map(a => [a.name, a]));
  for (const a of art.arts) {
    if (!used(a.name) && !placed.has(a.name)) continue;
    const q = a.same ? byName.get(a.same) : a; if (!q || q.same) fail(`${a.name} is the same as ${a.same}, which is not there`);
    const data = hex(q.data), pixels = S.ARTS.put(bytesToWords(data)); called(pixels, a.name.replace(/-/g, ' '));
    artIndex.set(a.name, S.ARTS.record([pixels, data.length, S.ARTS.put(q.boxes), q.w, q.h, q.frames, ...(color ? [palette(S.ARTS, q.palette)] : [])]));
  }
  const partFirst = new Map();
  for (const p of art.parts) {
    if (!used(p.name)) continue;
    const pals = color ? [palette(S.PART, p.palette), palette(S.PART, p.her)] : [];
    partFirst.set(p.name, S.PART.records.length);
    const one = p.frames.find(f => f); if (one) called(S.PART.put(bytesToWords(hex(one.data))), p.name.replace(/-/g, ' '));
    for (const f of p.frames) S.PART.record(f ? [S.PART.put(bytesToWords(hex(f.data))), f.x, f.y, f.w, f.h, ...pals] : [0, 0, 0, 0, 0]);
  }
  const words = new Map(art.joints.map(j => [j.name, j.words]));
  // ---- Roles: what the code of the Overture draws by name. Every role of the firmware must be there, or be left out on purpose ----
  const top = Math.max(...ROLES.map(r => r[0]));
  for (let id = 0; id <= top; id++) {
    const r = ROLES.find(q => q[0] === id); if (!r) { S.ROLE.record([0, 0, 0, 0]); continue; }
    const [, name, kind] = r;
    if (!used(name)) { S.ROLE.record([0, 0, 0, 0]); continue; }
    if (kind === 'ART') { if (!artIndex.has(name)) fail(`the picture "${name}" is missing`); S.ROLE.record([ROLE_ART, artIndex.get(name), 1]); }
    else if (kind === 'PART') { const p = art.parts.find(q => q.name === name); if (!p) fail(`the parts "${name}" are missing`); S.ROLE.record([ROLE_PART, partFirst.get(name), p.frames.length]); }
    else { const w = words.get(name); if (!w) fail(`"${name}" is missing`); S.ROLE.record([ROLE_WORDS, S.ROLE.put(w), w.length]); }
  }
  // ---- The world ----
  const wd = art.world, cells = hex(wd.cells), path_ = hex(wd.path);
  if (cells.length !== wd.w * wd.h) fail('the world has the wrong number of cells');
  const things = worldThings.map(([x, y, n]) => { if (!artIndex.has(n)) fail(`the world has "${n}", a picture that is not there`); return [artIndex.get(n), x, y]; });
  S.WRLD.record([wd.w, wd.h, S.WRLD.put(bytesToWords(cells)), cells.length, S.WRLD.put(things.flat()), things.length, S.WRLD.put(bytesToWords(path_)), path_.length / 4]);
  // ---- Time: the beats of the song, and which scene comes when ----
  const st = show.story;
  S.TIME.record([art.beats.count, art.beats.step, S.TIME.put(halvesToWords(art.beats.ms)), S.TIME.put(st.shows.flat()), st.shows.length]);
  // ---- The story ----
  const T = S.STRY, says = st.says.map(q => [...q.slice(0, 7), T.put(q[7])]), shouts = st.shouts.map(q => [...q.slice(0, 6), T.put(q[6])]), letters = hex(art.letter_widths);
  T.record([T.put(bytesToWords(letters)), letters.length, T.put(says.flat()), says.length, T.put(shouts.flat()), shouts.length, T.put(st.walk.flat()), st.walk.length,
    T.put(st.heavens.flat()), st.heavens.length, T.put(st.effects.flat()), st.effects.length]);
  // ---- Scenes of the TLFS Studio, for fox_scene.h and fox_art.h ----
  const C = S.SCEN, list = l => l.length ? C.put(l.flat()) : 0, kept = new Map();   // scenes that share their dots: once
  // Far pictures: the hottest first, as the section may begin where the chip can still look directly. What is left of a scene moves together.
  const moved = new Map();                               // the dots of a scene -> {near: its words, at: old place -> new place}
  if (squares && color) {
    const packed = new Map();                            // the same square twice: once
    for (const p of scenePieces(show.scenes)) {
      for (const si of p.of.scenes) if (!moved.has(si)) moved.set(si, moved.get(p.of.scenes[0]) ?? {near: [], spans: []});
      const m = moved.get(p.of.scenes[0]), size = s => show.scenes[s.scene].art.pics[s.pic].slice(0, 3).join(), one = p.pics.every(s => size(s) === size(p.pics[0])) && !p.pics.some(s => keep?.has(s.scene + ' ' + s.pic));
      const [, w, h] = show.scenes[p.pics[0].scene].art.pics[p.pics[0].pic], dots = pieceBytes(p);
      const cut = one ? cutSquares(dots, w, h).map(q => { if (!q) return null; const k = Buffer.from(q).toString('latin1'); if (!packed.has(k)) { const z = pack(q); packed.set(k, z.length < SQUARE ? z : q); } return packed.get(k); }) : [];
      if (!one || cut.reduce((n, q) => n + 4 + (q ? q.length : 0), 0) > dots.length * .85) { m.spans.push([p.from, p.to, m.near.length * 4]); m.near.push(...bytesToWords(dots)); continue; }
      if (p.pics.some(s => plain?.has(s.scene + ' ' + s.pic))) cutSquares(dots, w, h).forEach((q, i) => { if (q) cut[i] = q; });
      m.spans.push([p.from, p.to, SQUARE_AT + m.near.length]); let named = false;
      for (const q of cut) { if (!q) { m.near.push(0); continue; } const at = S.DOTS.put(bytesToWords(q)); m.near.push((q.length << 20 | at.at) >>> 0); if (!named) { called(at, show.scenes[p.pics[0].scene].art.names?.[p.pics[0].pic] ?? ''); named = true; } }
    }
  }
  if (far?.size) {
    const all = scenePieces(show.scenes), same = p => `${show.scenes.findIndex((s, i) => p.of.scenes.includes(i))} ${p.from}`, away = new Map([...far].map((p, i) => [same(p), i]));
    const put = [...all].filter(p => away.has(same(p))).sort((a, b) => away.get(same(b)) - away.get(same(a)));
    for (const p of all) for (const si of p.of.scenes) if (!moved.has(si)) moved.set(si, moved.get(p.of.scenes[0]) ?? {near: [], spans: []});
    for (const p of put) { const at = S.DOTS.put(bytesToWords(pieceBytes(p))); moved.get(p.of.scenes[0]).spans.push([p.from, p.to, FAR_AT + at.at * 4 * p.of.unit]); called(at, show.scenes[p.pics[0].scene].art.names?.[p.pics[0].pic] ?? ''); }
    for (const p of all) if (!away.has(same(p))) { const m = moved.get(p.of.scenes[0]); m.spans.push([p.from, p.to, m.near.length * 4 * p.of.unit]); m.near.push(...bytesToWords(pieceBytes(p))); }
  }
  for (const [si, s] of show.scenes.entries()) {
    if (s.items.length > LIMITS.items) fail(`the scene "${s.name}" has ${s.items.length} things, the player takes ${LIMITS.items}`);
    if (s.triggers.length > LIMITS.triggers) fail(`the scene "${s.name}" has more than ${LIMITS.triggers} triggers`);
    if (s.rigs.length > LIMITS.rigs || s.grounds.length > LIMITS.grounds || s.art.tiles.length > LIMITS.tiles) fail(`the scene "${s.name}" has too many rigs or maps`);
    for (const i of s.items) if (!i.key.length) fail(`"${i.name}" in the scene "${s.name}" has no key`);
    const items = s.items.map(i => [C.put(i.key.flat()), i.key.length, i.what, i.on, i.trigger, i.depth, i.speed, i.start, i.letters, i.kind, i.repeats, i.leans, i.glides, i.glide, i.screen]);
    const grounds = s.grounds.map(g => [C.put(g.columns.flat()), g.columns.length, g.w, g.bottom]), m = moved.get(si);
    const place = ([at, w, h, ...rest]) => { const q = w * h ? m.spans.find(q => at >= q[0] && at < q[1]) : [0, 0, 0]; return [q[2] + at - (w * h ? q[0] : at), w, h, ...rest]; };
    const a = m ? {...s.art, pixels: m.near, pics: s.art.pics.map(place)} : s.art;
    const tiles = a.tiles.map(t => [C.put(t.cells), t.cells.length, C.put(t.kinds), t.kinds.length, t.w, t.h, t.layers, t.wide, t.up, t.down, t.side]);
    const key = a.pixels.join(), dots = kept.get(key) ?? C.put(a.pixels), placing = C.put(a.placed), again = kept.has(key); kept.set(key, dots);
    if (!again) a.pics.forEach((p, i) => p[0] < SQUARE_AT && called(dots, a.names?.[i] ?? '', (a.halves ? p[0] >> 1 : p[0]) & ~3));
    called(placing, 'scene: ' + s.name.replace(/^studio /, ''));
    const fa = C.put([dots, a.pixels.length, list(a.pics), a.pics.length, placing, a.placed.length, C.put(a.steps), a.steps.length, C.put(a.rig_from), a.rig_from.length,
      list(tiles), tiles.length, list(a.big), a.big.length, list(a.words), a.words.length, C.put(a.ends), a.ends.length, a.palette ? C.put(a.palette) : 0, a.palette ? a.palette.length : 0, a.back, a.fine, a.halves]);
    const arts = s.arts.map(n => { if (!artIndex.has(n)) fail(`the scene "${s.name}" draws "${n}", a picture that is not there`); return artIndex.get(n); });
    C.record([s.w, s.h, s.zoom, s.ms, s.loops, s.follow_up, s.follow, list(items), items.length, list(s.triggers.map(g => [g.hold, ...g.is])), s.triggers.length,
      list(s.rigs.map(r => [r.frames, r.fps, r.loop, r.feet])), s.rigs.length, list(grounds), grounds.length, list(s.cam), s.cam.length, list(s.cues), s.cues.length,
      C.put(arts), arts.length, s.hooks ? C.put(s.hooks) : 0, fa]);
  }
  for (const p of show.played) S.PLAY.record([p.scene, p.fires.length ? S.PLAY.put(p.fires.flat()) : 0, p.fires.length, p.again, p.ms, p.from, p.fit]);
  // ---- Music: every song as an ESPTB container, then the bank of sounds ----
  const all = [...songs.map(songWords), ...(show.sounds.room ? [bankWords(bank)] : [])];
  all.forEach((w, i) => { const at = S.SONG.put(w); S.SONG.record([at, w.length]); called(at, i < songs.length ? 'song: ' + (i ? i + 1 : music.title) : 'sounds'); });
  const bankMacros = show.sounds.room ? all.at(-1)[23] & 65535 : 0;
  ordered(show.sounds.cues, 'sound cue', false);
  for (const [i,c] of show.sounds.cues.entries()) {
    const where = `sound cue ${i + 1}`, id = c[1] & 65535, flags = c[1] >>> 16;
    if (![0, 1, 2, 4, 8].includes(flags)) fail(where + ' flags');
    if (flags === 1) range(id, 0, songs.length - 1, where + ' song');
    else if (flags === 8) range(id, 0, 1, where + ' pause');
    else if (flags === 4) { range(id, 0, 256, where + ' loudness'); range(c[2], 0, 4096, where + ' blocks'); }
    else {
      range(id, 0, bankMacros - 1, where + ' bank macro');
      if (flags === 2) range(c[2] & 255, 0, bankMacros - 1, where + ' alternate bank macro');
      range(c[2] >>> 8 & 255, 0, 15, where + ' volume');
    }
    S.CUES.record(c);
  }
  if (show.sounds.room > LIMITS.sfx) fail(`${show.sounds.room} sounds at once, the player has room for ${LIMITS.sfx}`);
  const title = [...new TextEncoder().encode(music.title)]; if (title.length > 80 || title.some(b => b < 32 || b > 126)) fail('the title must be at most 80 letters of ASCII');
  S.META.record([S.META.put(bytesToWords([...title, 0])), title.length, music.ms, show.sounds.room, show.sounds.room ? songs.length : NONE, S.META.put(art.macro_kinds), art.macro_kinds.length]);
  // In the order of the file; where several begin at the same word, the first one counts
  const order = Object.values(S), place = ([at]) => order.indexOf(at.section) * 2 ** 32 + at.at * 4 + at.more, had = new Set();
  for (const [at, text] of names.sort((a, b) => place(a) - place(b))) {
    const here = place([at]); if (had.has(here)) continue; had.add(here);
    S.NAME.record([at, S.NAME.put(bytesToWords([...new TextEncoder().encode(text), 0]))]);
  }
  if (!S.DOTS.words.length) delete S.DOTS;
  return writeMovie(Object.values(S), {required: (color ? FEATURE_RGBA : 0) | (S.DOTS ? FEATURE_FAR : 0) | (S.DOTS && squares && color ? FEATURE_SQUARES : 0), durationMs: music.ms, onBlock, ...(anySize ? {} : {maxBytes: LIMITS.allBytes, nearBytes: LIMITS.packBytes})});
}

export function loadInputs(out) {
  const json = f => JSON.parse(fs.readFileSync(path.join(out, f), 'utf8')), names = fs.readFileSync(path.join(out, 'songs.list'), 'utf8').trim().split('\n');
  const show = json('movie/show.json');
  return {art: json('movie/art.json'), show, music: json('movie/music.json'), songs: names.map(json), bank: show.sounds.room ? json('bank.json') : null};
}
export function movieC(bytes, name = 'movie_pack') {
  const w = new Uint32Array(bytes.buffer, bytes.byteOffset, bytes.length / 4), lines = [];
  for (let i = 0; i < w.length; i += 12) lines.push('  ' + [...w.subarray(i, i + 12)].map(v => '0x' + v.toString(16) + 'u').join(','));
  return `// Generated by studio/export-movie.mjs: the movie inside the firmware. Do not edit.\n#include <stdint.h>\n#include "player.h"\nconst uint32_t ${name}[] FLASH = {\n${lines.join(',\n')}\n};\nconst uint32_t ${name}_bytes = ${bytes.length}u;\n`;
}

if (process.argv[1] && path.resolve(process.argv[1]) === new URL(import.meta.url).pathname) {
  const a = process.argv.slice(2), from = a.shift(), unpacked = from === '--from-unpacked', out = unpacked ? a.shift() : from;
  const squares = a.includes('--squares'); if (squares) a.splice(a.indexOf('--squares'), 1);
  const opts = {}, anySize = a.includes('--any-size'); if (anySize) a.splice(a.indexOf('--any-size'), 1);   // only for the PC
  while (a.length) {
    const key = a.shift(), value = a.shift();
    if (!['--out', '--c', '--unpacked', '--roles', '--dots', '--keep', '--plain'].includes(key) || !value || value.startsWith('--') || opts[key]) {
      console.error('movie: invalid option ' + key); process.exit(2);
    }
    opts[key] = value;
  }
  if (!out || out.startsWith('--') || (unpacked && opts['--unpacked'])) {
    console.error('node studio/export-movie.mjs OUT [--unpacked DIR] [--out FILE] [--c FILE] [--roles FILE] [--dots FILE] [--squares] [--keep FILE] [--plain FILE]\n' +
      'node studio/export-movie.mjs --from-unpacked DIR [--out FILE] [--c FILE] [--roles FILE]'); process.exit(2);
  }
  try {
    const lines = f => new Set(fs.readFileSync(f, 'utf8').split('\n').filter(Boolean));
    const memory = squares && !unpacked ? rememberSquares(path.join(out, 'squares.json')) : null;
    const input = unpacked ? readUnpacked(out) : loadInputs(out), bytes = packMovie(input, {anySize, squares, pack: memory?.pack, ...(opts['--keep'] ? {keep: lines(opts['--keep'])} : {}), ...(opts['--plain'] ? {plain: lines(opts['--plain'])} : {}), ...(opts['--dots'] ? {dots: fs.readFileSync(opts['--dots'], 'utf8').trim().split('\n').map(l => l.split(' ').map(Number))} : {}), ...(opts['--roles'] ? {roles: fs.readFileSync(opts['--roles'], 'utf8').trim().split(/\s+/).map(Number)} : {})});
    memory?.save();
    if (opts['--unpacked']) writeUnpacked(opts['--unpacked'], input);
    const file = opts['--out'] || (unpacked ? path.resolve(out) + '.tlfsmovie' : path.join(out, 'overture.tlfsmovie'));
    fs.writeFileSync(file, bytes);
    if (opts['--c']) fs.writeFileSync(opts['--c'], movieC(bytes));
    console.log(`  movie: ${path.basename(file)}, ${(bytes.length / 1024).toFixed(1)} KB`);
  } catch (e) { console.error(e.message); process.exit(1); }
}
