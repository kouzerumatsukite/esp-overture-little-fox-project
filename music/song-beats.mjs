// When the beats of a song are, in milliseconds: every `rows` rows are one. The studio and the build both use this, so that a story is on time.
import {transportTimeline, projectFromJSON, engineHz} from './engine.mjs';
import {flattenLanes} from './song-slots.mjs';
export function songBeats(raw, rows = 4) {
  const song = flattenLanes(projectFromJSON(structuredClone(raw))), line = transportTimeline({...song, playMode: 'song'}), ms = tick => Math.round(tick * 1000 / engineHz(song)), out = [];
  for (let i = 0; i < line.rows.length; i += rows) out.push(ms(line.rows[i].tick));
  const end = ms(line.ticks);
  if (out.length && end - out.at(-1) > 40) out.push(end); else if (out.length) out[out.length - 1] = end;
  if (out.length < 2) throw new Error('This song is too short.');
  return out;
}
