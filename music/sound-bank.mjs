// A bank of macros of the ESP32 Macro Tracker as sounds that are played beside a song: an .esptm of which only the macros count, a macro bank
// (-macros.json) or a single macro. The chip and the studio both use this.
import {projectFromJSON, blankPattern, macroDivisor, engineHz} from './engine.mjs';
import {packSong} from './song-data.mjs';
export const SOUNDS_AT_ONCE = 3, BLOCK_MS = 9.984;
const LOUD = .5;                                       // the height of a sound at full volume, 1 = all that the output can do. A song keeps below .72
export function bankProject(raw) {
  let q = raw;
  if (raw?.kind === 'macro') q = {macros: [{...raw.macro, releaseMacro: raw.release ? 1 : null}, ...(raw.release ? [{...raw.release, releaseMacro: null}] : [])], noiseTop: raw.noiseTop, name: raw.macro?.name};
  if (raw?.kind) { const {kind, macroKeys, ...rest} = q; q = {timingHz: 60, ...rest, name: rest.name || 'Sounds', schema: 1, voiceCount: 1, patterns: [blankPattern('Nothing', 1, 1)]}; }
  const p = projectFromJSON(structuredClone(q));
  return {schema: 1, name: p.name, noiseTop: p.noiseTop, voiceCount: SOUNDS_AT_ONCE, timingHz: engineHz(p), macros: p.macros, patterns: [blankPattern('Nothing', 1, SOUNDS_AT_ONCE)]};
}
export const hasNotes = raw => !raw?.kind && projectFromJSON(structuredClone(raw)).patterns.some(p => p.rows.some(r => r.some(c => c && c.macro != null)));
// What a sound is called in the story, how long it is, and which macro goes on after it. A macro that is only the release of others is no sound of its own.
export function soundList(p) {
  const long = m => m.loopend * macroDivisor(m) * 1000 / engineHz(p), only = new Set(p.macros.map(m => m.releaseMacro).filter(n => n != null)), taken = new Set();
  return p.macros.map((m, i) => {
    let slug = m.name.toLowerCase().replace(/[^a-z0-9]+/g, '-').replace(/^-|-$/g, '') || 'sound', k = 2; const word = slug; while (taken.has(slug)) slug = word + '-' + k++; taken.add(slug);
    return {name: m.name, slug, ms: long(m), next: m.releaseMacro ?? -1, only: only.has(i) && only.size < p.macros.length};
  });
}
export function packBank(raw) { const project = bankProject(raw), p = packSong(project, 1); p.level = {boost: 1, unit: Math.floor(2 ** 26 * LOUD / 255)}; return {packed: p, list: soundList(p.song)}; }
