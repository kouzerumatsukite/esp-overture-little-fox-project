#!/usr/bin/env node
// The roles of a movie are written down twice: engine/movie-roles.h for the firmware, studio/movie-roles.mjs for the exporter.
// They must agree number for number, and a number is never used twice. With OUT (build/overture): every role is in its art.json too.
import fs from 'node:fs';
import {ROLES} from '../../studio/movie-roles.mjs';
import './movie-abi.mjs';
const here = new URL('../../', import.meta.url), header = fs.readFileSync(new URL('engine/movie-roles.h', here), 'utf8');
const c = [...header.matchAll(/^\s*X\(\s*(\d+),\s*(\w+),\s*"([^"]+)",\s*(\w+)\)/gm)].map(m => [Number(m[1]), m[3], m[4], m[2]]);
const fail = m => { console.error('movie roles: ' + m); process.exit(1); };
if (c.length !== ROLES.length) fail(`${c.length} in the header, ${ROLES.length} in the exporter`);
const seen = new Set();
c.forEach(([id, name, kind, cname], i) => {
  const [jid, jname, jkind] = ROLES[i];
  if (id !== jid || name !== jname || kind !== jkind) fail(`${id} ${name} ${kind} in the header, ${jid} ${jname} ${jkind} in the exporter`);
  if (cname !== name.replace(/-/g, '_')) fail(`${cname} should be ${name.replace(/-/g, '_')}`);
  if (!id || seen.has(id)) fail(`the number ${id} is taken twice, or is 0`); seen.add(id);
  if (!['ART', 'PART', 'WORDS'].includes(kind)) fail(`${name}: no kind ${kind}`);
});
const count = Number((header.match(/#define MOVIE_ROLE_COUNT (\d+)u/) || [])[1]);
if (count !== Math.max(...seen) + 1) fail(`MOVIE_ROLE_COUNT is ${count}, it should be ${Math.max(...seen) + 1}`);
if (process.argv[2]) {
  const art = JSON.parse(fs.readFileSync(process.argv[2] + '/movie/art.json', 'utf8')), have = new Set([...art.arts.map(a => a.name), ...art.parts.map(p => p.name), ...art.joints.map(j => j.name)]);
  for (const [, name] of ROLES) if (!have.has(name)) fail(`the role ${name} is not in ${process.argv[2]}/movie/art.json`);
}
console.log(`  ${c.length} roles agree`);
