// Editable, normalized content for the movie packer. Unlike .tlfsmovie, this
// directory is for development: no flash layout, relocated offsets or CRCs.
// The manifest preserves array order (scene/song indices are significant).
import fs from 'node:fs';
import path from 'node:path';

const FORMAT = 'tlfs-unpacked', VERSION = 1;
const slug = s => String(s ?? 'unnamed').toLowerCase().replace(/[^a-z0-9_-]+/g, '-').replace(/^-+|-+$/g, '').slice(0, 64) || 'unnamed';
const json = x => JSON.stringify(x, null, 2) + '\n';

export function writeUnpacked(root, input) {
  // Never overwrite somebody's edited movie or leave stale files from a previous export.
  if (fs.existsSync(root) && (!fs.statSync(root).isDirectory() || fs.readdirSync(root).length))
    throw Error('unpacked: export requires a new or empty directory');
  fs.mkdirSync(root, {recursive: true});
  const put = (file, value) => {
    const dest = path.join(root, file);
    fs.mkdirSync(path.dirname(dest), {recursive: true});
    fs.writeFileSync(dest, json(value), {flag: 'wx'});
    return file;
  };
  const group = (dir, list) => list.map((value, i) =>
    put(dir + '/' + String(i).padStart(4, '0') + '-' + slug(value.name ?? value.title) + '.json', value));
  const {arts, parts, joints, world, beats, ...art} = input.art;
  const {scenes, story, played, sounds, ...show} = input.show;
  const {says, shouts, walk, heavens, effects, shows, ...storyMeta} = story;
  const m = {format: FORMAT, version: VERSION,
    art: put('art.json', art), pictures: group('assets/pictures', arts),
    parts: group('assets/parts', parts), joints: group('assets/joints', joints),
    world: put('world.json', world), beats: put('beats.json', beats),
    show: put('show.json', show), scenes: group('scenes', scenes),
    timeline: put('timeline.json', played), sounds: put('sounds.json', sounds),
    story: put('story/meta.json', storyMeta), says: put('story/dialogue.json', says),
    shouts: put('story/shouts.json', shouts), walk: put('story/walk.json', walk),
    heavens: put('story/heavens.json', heavens), effects: put('story/effects.json', effects),
    shows: put('story/shows.json', shows), music: put('music/meta.json', input.music),
    songs: group('music/songs', input.songs),
    bank: input.bank == null ? null : put('music/bank.json', input.bank)};
  put('manifest.json', m); // written last: incomplete export is not a movie
  return m;
}

export function readUnpacked(root) {
  const base = fs.realpathSync(root), seen = new Set();
  const get = file => {
    // Manifest paths are relative, portable, unique, and cannot escape the folder.
    if (typeof file !== 'string' || !/^(?:[a-z0-9_-]+\/)*[a-z0-9_-]+\.json$/.test(file) || seen.has(file))
      throw Error('unpacked: invalid or duplicate path ' + file);
    seen.add(file);
    const dest = path.join(base, file), resolved = fs.realpathSync(dest);
    if (!resolved.startsWith(base + path.sep)) throw Error('unpacked: path escapes the folder: ' + file);
    try { return JSON.parse(fs.readFileSync(resolved, 'utf8')); }
    catch (e) { throw Error('unpacked: ' + file + ': ' + e.message); }
  };
  const list = files => {
    if (!Array.isArray(files)) throw Error('unpacked: expected a list of files');
    return files.map(get);
  };
  const m = get('manifest.json');
  if ((m?.format !== FORMAT && m?.format !== 'espmovie-unpacked') || m.version !== VERSION) throw Error('unpacked: unsupported manifest format/version');
  return {
    art: {...get(m.art), arts: list(m.pictures), parts: list(m.parts), joints: list(m.joints), world: get(m.world), beats: get(m.beats)},
    show: {...get(m.show), scenes: list(m.scenes), story: {...get(m.story), says: get(m.says), shouts: get(m.shouts),
      walk: get(m.walk), heavens: get(m.heavens), effects: get(m.effects), shows: get(m.shows)},
      played: get(m.timeline), sounds: get(m.sounds)},
    music: get(m.music), songs: list(m.songs), bank: m.bank === null ? null : get(m.bank)
  };
}
