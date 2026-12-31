'use strict';

const el = id => document.getElementById(id);
const v = el('v');
const storageKey = 'peek-polish-v3-reviews';
// Append new tasks/groups to preserve the numeric IDs in existing saved reviews.
const groups = ['Scenery', 'Acting', 'Cuts & sound', 'Checks', 'Bonus', 'Assets'];
const bonusGroup = 4;
const names = [];
const tasks = [];
let current, range, base, edits = {};

// Each moment also identifies a row of the thumbnail strip. Keep these tied to
// the v3 cut. Descriptions and playback ranges come from the project checklist.
const moments = [10.8, 28.75, 38.7, 4.88, 18.5, 29.7, 44.95, 49.85, 14.65,
  31.1, 11.4, 29.72, 27.7, 45.0, 52.36, 55.42, 54.85,
  // A0–A8: scene-local review moments in the same 56-second cut.
  4.88, 4.88, 10.8, 18.5, 29.7, 38.7, 44.95, 49.85, 52.36];
// The existing thumbnail strip remains 17 rows; new tasks reuse relevant stills.
const thumbRows = [...Array.from({length: 17}, (_, i) => i), 3, 3, 0, 4, 5, 2, 6, 7, 15];
const thumbCount = 17;

function parse(markdown) {
  base = markdown.replace(/\[([^\]]+)\]\([^)]+\)/g, '$1').replace(/\x60/g, '');
  for (const line of base.split('\n')) {
    if (line.startsWith('### ')) names.push(line.slice(4));
    const row = line.match(/^- \[([ x])\] \*\*(.+?)\*\* · (.+?) · (.+)$/);
    if (row) {
      const [, checked, title, scene, time] = row;
      const spans = Array.from(time.matchAll(/00:(\d+)–00:(\d+)/g), m => [+m[1], +m[2]]);
      const id = tasks.length;
      const group = names.length - 1;
      tasks.push({id, title, scene, time, spans, group});
      if (!edits[id]) edits[id] = {done: checked === 'x'};
    } else if (line.startsWith('  ') && tasks.length) {
      tasks.at(-1).desc = line.trim();
    }
  }
  if (tasks.length !== moments.length || tasks.length !== thumbRows.length || names.length !== groups.length ||
      tasks.some(t => !t.desc || (t.group !== bonusGroup && !t.spans.length))) {
    throw Error('Check the scene ranges and thumbnail list for this cut.');
  }
}

function saveLocal() {
  try {
    localStorage.setItem(storageKey, JSON.stringify(edits));
    el('notice').textContent = 'Saved in this browser.';
  } catch {
    el('local').textContent = 'Storage unavailable. Save the checklist before closing.';
    el('notice').textContent = 'Use Save checklist to keep edits.';
  }
}

function exportNotes() {
  let i = -1;
  const doc = base.split('\n').map(line => {
    if (/^- \[[ x]\] /.test(line)) {
      i++;
      return line.replace(/\[[ x]\]/, edits[i].done ? '[x]' : '[ ]');
    }
    const note = edits[i]?.note?.trim();
    if (line.startsWith('  ') && note) return line + '\n  > ' + note.split('\n').join('\n  > ');
    return line;
  }).join('\n');
  const link = document.createElement('a');
  link.href = URL.createObjectURL(new Blob([doc], {type: 'text/markdown;charset=utf-8'}));
  link.download = 'Peek-polish-checklist.md';
  link.click();
  setTimeout(() => URL.revokeObjectURL(link.href), 60000);
}

function progress() {
  const core = tasks.filter(t => t.group !== bonusGroup);
  const n = core.filter(t => edits[t.id].done).length;
  el('count').textContent = n + ' / ' + core.length + ' done';
  el('track').replaceChildren(...core.map((t, i) => {
    const bar = document.createElement('i');
    if (i < n) bar.className = 'fill';
    return bar;
  }));
  el('next').disabled = n === core.length;
  el('next').textContent = n === core.length ? 'Core tasks complete ✓' : 'Next open task →';
}

function cue(span, play, label) {
  v.pause();
  range = span;
  el('scene').textContent = label;
  el('range').textContent = span.map(t => '00:' + String(t).padStart(2, '0')).join('–');
  if (!v.src) return;
  v.currentTime = play ? span[0] : moments[current];
  if (play) v.play().catch(() => { el('err').textContent = 'Use the video controls to play the preview.'; });
}

function endCue() {
  if (range && range[1] < 56 && v.currentTime >= range[1] && !v.paused) {
    v.pause();
    v.currentTime = range[1] - 1 / 16;
    range = null;
  }
}
v.addEventListener('timeupdate', endCue);
v.addEventListener('play', () => {
  function check() {
    endCue();
    if (!v.paused) requestAnimationFrame(check);
  }
  requestAnimationFrame(check);
});
v.addEventListener('seeking', () => {
  if (range && (v.currentTime < range[0] - .01 || v.currentTime > range[1] + .15)) {
    range = null;
    el('range').textContent = '00:00–00:56';
  }
});
v.addEventListener('error', () => {
  el('err').textContent = 'Preview unavailable. You can still use the checklist.';
});

function jump() {
  if (innerWidth <= 810) el('player').scrollIntoView({block: 'start'});
}

function card(t) {
  const item = document.createElement('article');
  const picked = current === t.id;
  item.className = 'item';
  item.classList.toggle('on', picked);
  item.classList.toggle('done', edits[t.id].done);
  item.innerHTML = '<div class="row"><button class="open"><span class="thumb"></span>' +
    '<span class="txt"><small></small><b></b></span></button><label><input type="checkbox"></label></div>';
  item.querySelector('.thumb').style.setProperty('--slice', 100 * thumbRows[t.id] / (thumbCount - 1) + '%');
  item.querySelector('small').textContent = t.time;
  item.querySelector('b').textContent = t.title;
  const box = item.querySelector('input');
  box.setAttribute('aria-label', 'Complete ' + t.title);
  box.checked = edits[t.id].done;
  box.onchange = () => {
    edits[t.id].done = box.checked;
    item.classList.toggle('done', box.checked);
    progress();
    saveLocal();
  };
  const button = item.querySelector('.open');
  button.setAttribute('aria-pressed', picked);
  button.onclick = () => {
    if (picked) {
      jump();
      el('watch').click();
    } else {
      select(t);
    }
  };
  if (picked) {
    const detail = document.createElement('div');
    detail.className = 'detail';
    detail.innerHTML = '<div class="hint"></div><p></p>' +
      '<textarea aria-label="Review notes" rows="1" placeholder="Add a note or a result…"></textarea>';
    detail.querySelector('.hint').textContent = t.scene;
    detail.querySelector('p').textContent = t.desc;
    const area = detail.querySelector('textarea');
    area.value = edits[t.id].note || '';
    area.oninput = () => {
      edits[t.id].note = area.value;
      saveLocal();
    };
    item.appendChild(detail);
  }
  return item;
}

function select(t, scroll = true) {
  current = t.id;
  const label = t.spans.length ? t.scene : 'Current ending';
  const [first, second] = t.spans.length ? t.spans : [[48, 56]];
  const duration = first[1] - first[0];
  el('watch').textContent = second ? '▶︎ Sneeze' : !t.spans.length ? '▶︎ Current ending'
    : duration === 56 ? '▶︎ Full show' : '▶︎ Replay ' + duration + 's';
  el('watch2').hidden = !second;
  el('full').hidden = duration === 56;
  el('full').onclick = () => cue([0, 56], true, 'Full show');
  el('watch').onclick = () => cue(first, true, label);
  el('watch2').onclick = () => cue(second, true, label);
  cue(first, false, label);
  Array.from(el('nav').children).forEach((b, i) => b.setAttribute('aria-pressed', i === t.group));
  el('group').textContent = names[t.group];
  el('list').replaceChildren(...tasks.filter(q => q.group === t.group).map(card));
  progress();
  if (scroll) jump();
}

// The mobile preview is small enough to buffer once. A blob also makes
// frame seeking work on simple static hosts without HTTP range support.
async function loadPreview() {
  const controls = document.querySelectorAll('.controls button');
  controls.forEach(button => button.disabled = true);
  el('err').textContent = 'Loading the 2.1 MB preview…';
  const response = await fetch('../site/peek.mp4');
  if (!response.ok) throw Error('Missing preview');
  v.src = URL.createObjectURL(await response.blob());
  v.addEventListener('loadedmetadata', () => {
    el('err').textContent = '';
    v.currentTime = tasks[current].spans.length ? moments[current] : 54.85;
    controls.forEach(button => button.disabled = false);
  }, {once: true});
}

async function init() {
  try {
    const saved = JSON.parse(localStorage.getItem(storageKey));
    if (saved && typeof saved === 'object') edits = saved;
  } catch { /* Notes can still be exported when storage is unavailable. */ }
  const response = await fetch('../docs/peek-polish.md');
  if (!response.ok) throw Error('Missing checklist');
  parse(await response.text());
  groups.forEach((title, i) => {
    const button = document.createElement('button');
    button.textContent = title;
    const group = tasks.filter(t => t.group === i);
    button.onclick = () => select(group.find(t => !edits[t.id].done) || group[0]);
    el('nav').appendChild(button);
  });
  el('next').onclick = () => {
    const queue = tasks.slice(current + 1).concat(tasks.slice(0, current + 1));
    const next = queue.find(t => t.group !== bonusGroup && !edits[t.id].done);
    if (next) select(next);
  };
  el('save').onclick = exportNotes;
  el('save').disabled = false;
  select(tasks.find(t => t.group !== bonusGroup && !edits[t.id].done) || tasks[0], false);
  el('problem').hidden = true;
  loadPreview().catch(() => {
    el('err').textContent = 'Preview unavailable. You can still use the checklist.';
  });
}
init().catch(error => console.error(error));
