# Workshop: notes for reviewers

How the demo is wired, built and changed is in the [main README](../README.md). Read that first.

| Folder | |
|---|---|
| `cut/` | `all.sh` cuts the sheets in `../sheets` into `../overture/art/*.png`. It gives exactly the pictures in the repo. |
| `beats/` | `beats.mjs` finds the beats of the song for `../overture/beats.json`. Only needed when the song's tempo changes. It agrees with the file in the repo to within 3 ms. |
| `rig/` | **The fox rig studio**: open `index.html` in a browser. Drag, turn and scale parts, hang them on each other, arrange frames, let it calculate in-betweens, and cut new parts out of any sheet. Its export "Strip for the demo" goes into `../overture/art`, with the number of frames in `FRAMES` of `gen.py`. `make-parts.py` fills its shelf from the sheets. |
| `test/` | `look.sh 49 146` (stills at beats of the song), `video.sh` (film), `chip.sh` (whole run in the emulator) |

These need gcc and ffmpeg as well.

## State

Checked in the emulator (espemu main, `36cf93e`), 181 seconds:
- 33 pictures a second in all 65 reports, no gap in the sound
- 7 of about 18000 grey planes slightly late; the slowest picture takes 28.2 of 30 ms (around 1:51)
- on a simulated panel at 102, 105 and 112 Hz every row of every plane is lit exactly once

**No real board has run any of this yet.** The emulator's timing is good but not proof, above all for the greys.

## Jobs that somebody can take

1. **Pack the art.** The program uses 831 of the 960 KB that the ESP8266 can see at once, and 680 KB of it is art: one byte a dot, 4 bits light and 4 bits cover. About half of the dots are empty. Skipping empty runs and storing solid dots in 4 bits would halve it (counted, not built).
   Where: `words`/`emit` in `overture/gen.py`; `blit`, `piece`, `stretch` and `strip` in `overture/scenes.c`.
   Watch out for: `mirror`, zoom, strips that wrap around, and flash that can only be read in whole 32-bit words.
   Done when: `v.raw` from `look.sh` has the same md5 as before (`b030762d234a2f547c67fe2fc2d1dfb3`) and `chip.sh` is not slower.
2. **More foxes in parts.** Trots, runs and slopes took 99 KB as whole pictures and take 25 KB as parts: see `cut/kit.py`, and `piece` and `fox` in `overture/scenes.c`. Next would be the upright walks and the jumps: check first whether two sheets have the same poses.
   **Kouzy's rule: every different expression is kept.** Share legs, tails and heads with the same face, but never replace one face by another, and do not forget small things like drops of sweat.
3. **The slowest picture**, where day turns into night (beats 98-111): both skies are drawn on top of each other there.
4. **Real hardware.** SDA GPIO13 (D7), SCL GPIO12 (D6), sound GPIO3 (RX). Tap FLASH for 4, 8 or 16 shades, hold it for slower planes. Which looks best, and does it flicker?
5. **Unused parts of the sheets:** roots, stony earth, the new grass edges and the log bridge from `forest-tiles-day`.
6. **Story and map** need no C at all: `overture/story.txt` and `overture/world.txt`, explained at their tops. Mistakes are reported with their line number.
7. **Missing art:** CutieDot has no jump pictures, and on slopes she has one face, turned from her level head. If new sheets have the same poses as Kouzy's, only her heads have to be stored.

Jobs 1-3 touch the same drawing code, so one person should take them. 4-7 can go on at the same time.

## Please keep in mind

- `grey.c` has an exact timetable (when the panel is parked, filled and released). Moving anything there shows as wrong or flickering rows.
- Every drawing loop must call `demo_poll()` every few dozen microseconds. Otherwise planes come late.
- Whole numbers only, and about 5 KB of stack.
- Poses come alive by moving their rows by whole dots (`alive` in `scenes.c`): `moods` says how fast every expression breathes and wags. Half dots smear the glasses, so faces only move by whole ones.
- A head can also be tilted without a new picture: cut it into 8 x 8 tiles and move each by whole dots. Tested, not used yet. It is crisp, but ears and cheeks get small steps, so a drawn head is better where there is one.
- After changing pictures or story, run `look.sh`; it builds with sanitizers. After changing drawing code, run `chip.sh` as well.

## Rough edges

- `scenes.c` is dense and has many numbers tuned by eye.
- The cutting scripts grew sheet by sheet: each one loads the previous one, and later ones replace pictures. They work, but a tidy version would be nice.
- The greys were judged on screenshots, not on glass.
