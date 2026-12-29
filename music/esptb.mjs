// Songs as ESPTB containers (the playback file of the ESP32 Macro Tracker, docs/songs-on-littlefs.md there), as 32-bit words.
// songFile() of song-data.mjs makes the same words for a song; this one also takes a packed sound bank, whose loudness is its own.
import {packSong, songNumbers, chipName, songFileSum, SONG_FILE_MAGIC, SONG_FILE_VERSION, SONG_FILE_EXTENDED, SONG_FILE_NONE} from './song-data.mjs';
import {packBank} from './sound-bank.mjs';
export function esptbWords(p, units = p.levels.map(l => l.unit)) {
  const n = songNumbers(p), name = [...new TextEncoder().encode(chipName(p.song.name))], words = [...p.words], nameAt = p.words.length;
  do words.push([0, 1, 2, 3].reduce((w, i) => w | (name[i] ?? 0) << i * 8, 0) >>> 0); while (name.splice(0, 4).length === 4);   // ends with a zero
  const at = v => v === null ? SONG_FILE_NONE : v;
  const fields = [p.bytesAt, p.macrosAt, p.patternsAt, p.orderAt, p.curvesAt, p.notesAt, n.orders, n.voices, n.hzMilli, n.framesPerRow, n.tempo, n.seconds,
    units[0], units[1], at(p.grooveAt), p.grooveSize, at(p.slotGroovesAt), at(p.mixAt), nameAt, (p.song.macros.length | p.song.patterns.length << 16) >>> 0];
  if (p.wide) fields[19] = (fields[19] | 0x80000000) >>> 0;
  const extended = p.wide || p.song.macros.some(m => m.loopend > 256), body = [...fields, ...words];
  return [SONG_FILE_MAGIC, extended ? SONG_FILE_EXTENDED : SONG_FILE_VERSION, 4 + body.length, songFileSum(body), ...body].map(v => v >>> 0);
}
export const songWords = raw => esptbWords(packSong(raw, 2));
export function bankWords(raw) { const {packed} = packBank(raw); return esptbWords(packed, [packed.level.unit, packed.level.unit]); }   // the same loudness on one output and on two
