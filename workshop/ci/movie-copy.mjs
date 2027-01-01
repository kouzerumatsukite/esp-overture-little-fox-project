#!/usr/bin/env node
// Boots the player of ./movie.sh --player in espemu: node movie-copy.mjs EMULATOR PLAYER ONE-littlefs.bin TWO-littlefs.bin
// An empty chip takes show one; the next start writes nothing; show two in LittleFS replaces it; and when the power goes in
// the middle of that copy, the start after it finishes. The program and LittleFS must never change.
import {execFileSync} from 'node:child_process'; import fs from 'node:fs'; import os from 'node:os'; import path from 'node:path';
const [emulator, player, one, two] = process.argv.slice(2), dir = fs.mkdtempSync(path.join(os.tmpdir(), 'movie-copy-')), FS = 0x200000, SLOT = 0x40000;
const chip = (old, folder) => { const b = Buffer.alloc(0x400000, 255); if (old) old.copy(b); fs.readFileSync(player).copy(b); fs.readFileSync(folder).copy(b, FS); return b; };
function boot(name, image, seconds, wants, extra = []) {
  const file = path.join(dir, name + '.bin'), after = path.join(dir, name + '-after.bin'), log = path.join(dir, name + '.txt'); fs.writeFileSync(file, image);
  try { execFileSync(emulator, ['--flash', file, '--flash-out', after, '--no-stdin', '--speed', '0', '--max-seconds', String(seconds), '--uart-log', log, ...extra], {stdio: 'ignore'}); } catch {}
  const text = fs.readFileSync(log, 'latin1').replace(/\r/g, ''), end = fs.existsSync(after) ? fs.readFileSync(after) : image;
  console.log(`--- ${name}\n${text.split('\n').filter(l => /^TLFS|^ {2}\D|, a demo/.test(l)).slice(0, 16).join('\n')}`);
  for (const w of wants) if (!text.includes(w)) throw Error(`${name}: "${w}" is missing`);
  if (!/pictures [1-9]\d*\/s/.test(text) || /gaps [1-9]/.test(text)) throw Error(name + ': no pictures, or gaps in the sound');
  const used = b => b.readUInt32LE(SLOT + 60) === 0x54494d43 ? b.readUInt32LE(SLOT + 16) : 0;   // a movie that was committed, and how long it is
  const END = SLOT + 0x1000 + Math.ceil(Math.max(used(image), used(end)) / 4096) * 4096;         // whole sectors
  if (Buffer.compare(image.subarray(0, SLOT), end.subarray(0, SLOT)) || Buffer.compare(image.subarray(END), end.subarray(END))) throw Error(name + ': something outside the slot has changed');
  return end;
}
const first = boot('empty-chip', chip(null, one), 75, ['a new movie, loading it', '% twilight bay', 'the new movie is in the cache now']);
boot('unchanged', first, 25, ['the cache is an exact copy of the file', 'nothing written']);
boot('other-show', chip(first, two), 75, ['the new movie is in the cache now', 'Overture']);
boot('power-cut', chip(first, two), 120, ['the new movie is in the cache now', 'Overture'], ['--power-cut', '700:100']);
console.log('movie-copy: 4 starts passed');
