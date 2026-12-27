# Workshop: notes for reviewers

How the demo is wired, built and changed is in the [main README](../README.md). Read that first.

| Folder | |
|---|---|
| `cut/` | `all.sh` cuts the sheets in `../sheets` into `../overture/art/*.png`. It gives exactly the pictures in the repo. |
| `beats/` | `beats.mjs` finds the beats of the song for `../overture/beats.json`. Only needed when the song's tempo changes. It agrees with the file in the repo to within 3 ms. |
| `test/` | `look.sh 49 146` (stills at beats of the song), `video.sh` (film), `chip.sh` (whole run in the emulator) |

These need gcc and ffmpeg as well.

## State

Checked in the emulator (espemu main, `36cf93e`), 181 seconds:
- 33 pictures a second in all 65 reports, no gap in the sound
- 7 of about 18000 grey planes slightly late; the slowest picture takes 28.0 of 30 ms (around 1:51)
- on a simulated panel at 102, 105 and 112 Hz every row of every plane is lit exactly once

**No real board has run any of this yet.** The emulator's timing is good but not proof, above all for the greys.

## Jobs that somebody can take

1. **Pack the art.** The program uses 897 of the 960 KB that the ESP8266 can see at once, and 750 KB of it is art: one byte a dot, 4 bits light and 4 bits cover. About half of the dots are empty. Skipping empty runs and storing solid dots in 4 bits would halve it (counted, not built).
   Where: `words`/`emit` in `overture/gen.py`; `blit`, `piece`, `stretch` and `strip` in `overture/scenes.c`.
   Watch out for: `mirror`, zoom, strips that wrap around, and flash that can only be read in whole 32-bit words.
   Done when: `v.raw` from `look.sh` has the same md5 as before (`75e1ae65ce9b3c3076a6e8a3cf53bf82`) and `chip.sh` is not slower.
2. **More foxes in parts.** The two trots took 33 KB as whole pictures and take 7 KB as parts, see `cut/kit.py`, `piece` and `trot`. Next would be the runs (`kouzy-run`, `kouzy-flee`, `cutiedot-run`) and the upright walks: check first whether two sheets have the same poses. Slopes and jumps need a tilted head.
3. **Quick win:** `cutiedot-back`, `kouzy-sit` and `cutiedot-sit` are in the program, but nothing draws them (19 KB). The linker does not drop them.
4. **The slowest picture**, where day turns into night (beats 98-111): both skies are drawn on top of each other there.
5. **Real hardware.** SDA GPIO13 (D7), SCL GPIO12 (D6), sound GPIO3 (RX). Tap FLASH for 4, 8 or 16 shades, hold it for slower planes. Which looks best, and does it flicker?
6. **Unused parts of the sheets:** roots, stony earth, the new grass edges and the log bridge from `forest-tiles-day`.
7. **Story and map** need no C at all: `overture/story.txt` and `overture/world.txt`, explained at their tops. Mistakes are reported with their line number.
8. **Missing art:** CutieDot has no slope or jump pictures. If hers have the same poses as Kouzy's, only her head has to be stored.

Jobs 1-4 touch the same drawing code, so one person should take them. 5-8 can go on at the same time.

## Please keep in mind

- `grey.c` has an exact timetable (when the panel is parked, filled and released). Moving anything there shows as wrong or flickering rows.
- Every drawing loop must call `demo_poll()` every few dozen microseconds. Otherwise planes come late.
- Whole numbers only, and about 5 KB of stack.
- After changing pictures or story, run `look.sh`; it builds with sanitizers. After changing drawing code, run `chip.sh` as well.

## Rough edges

- `scenes.c` is dense and has many numbers tuned by eye.
- The cutting scripts grew sheet by sheet: each one loads the previous one, and later ones replace pictures. They work, but a tidy version would be nice.
- The greys were judged on screenshots, not on glass.
