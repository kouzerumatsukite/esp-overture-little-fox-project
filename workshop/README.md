# Workshop: notes for reviewers

How the demo is wired, built and changed is in the [main README](../README.md). Read that first.

| Folder | |
|---|---|
| `cut/` | `all.sh` cuts the sheets in `../sheets` into `../overture/art/*.png`. It gives exactly the pictures in the repo. |
| `beats/` | `beats.mjs` finds the beats of the song for `../overture/beats.json`. Only needed when the song's tempo changes. It agrees with the file in the repo to within 3 ms. |
| [`../studio/`](../studio) | **The TLFS Studio** for rigs, maps and scenes. Its export "Strip for the demo" goes into `../overture/art`, with the number of frames in `FRAMES` of `gen.py`, and "Export as world.txt" replaces `../overture/world.txt`. |
| `test/` | `look.sh 49 146` (stills at beats of the song), `video.sh` (film), `chip.sh` (whole run in the emulator), `studio.mjs` (every TLFS Studio file exported and imported again in a headless Chrome; needs `npm i puppeteer`, see its first lines), `tft-check.c` (the TFT output, dot for dot, on the PC) |

These need gcc and ffmpeg as well.

## Scene check · 28 December 2026, 07:41 WITA

The woodland theatre and twilight bay share one 8:3 composition across both displays. Run `bash workshop/cut/stage.sh` from the root to turn the two source paintings in `sheets/` into 128 × 48 OLED layers and 1024 × 384 Studio layers. Keep the theatre floor at the bottom and the bay horizon near row 31. The moon, reflections, spotlights and performers move separately.

The sleeping pair in `sheets/sleeping-foxes.png` supplies both displays. Run `bash workshop/cut/sleepers.sh` with ImageMagick installed to remake just those poses. Each fox occupies 42 × 38 dots on the OLED and 336 × 304 pixels in Studio. Keep the canvas and paw baseline fixed when replacing the artwork. After editing the art or renderer, run `./build.sh && bash studio/make-live.sh` to refresh the compiled scene data.

Scrub these beats in the Studio show after a change. Check the full-colour and OLED views, including the dialogue portraits.

| Beats | What to look for |
|---|---|
| 20, 27, 46 | The invitation clears the face. The title stands out. Kouzy enters the gate to the left of his portrait. |
| 77–81 | Follow the landing and recovery. Check the halo at the apex. |
| 94.5–111 | Kouzy calls out in daylight. The camera rises past the treetops, follows the sunset and returns to him at the thunder. |
| 118–159 | Check the peekaboo animals, the flinch at the last pair of eyes, then the shadow behind him in the chase. |
| 177–192 | CutieDot waves and raises the flute. Both players keep their instruments through the exchange. |
| 193–204, 218, 233, 246 | The eight players answer CutieDot. Check the owl, bunny, squirrel, raccoon and mouse in their own spotlights. |
| 250–256 | The band fills two tiers. Both foxes jump in front of the confetti and settle together. Check their paws in OLED mode. |
| 257–278 | Both foxes walk downhill before sitting together. The moon and its reflection drift right while the shore dims. |
| 281, 284, 287, 289 | Check the two scarves and halos. The curtain leaves the last line visible before closing. |

Scrub into each transition from both directions. Studio redraws both sides on a seek. The chip alternates which side it refreshes to stay within the frame budget. Studio also uses fractional transforms where the player rounds to fixed point. Small differences in motion and shading are expected. Studio uses the chip's beat rounding for the artwork and dialogue while keeping the original audio clock.

## Reproduce a rendering check

Run `./workshop/test/compare-art.sh` from the project root with the dependencies for a PC build. It uses a temporary directory, changes the packing mode in that directory, then removes the files. Allow about 600 MiB of temporary space for the stock show. GCC needs AddressSanitizer and UndefinedBehaviorSanitizer.

The test compares every dot of each art strip in both formats, checks clipping and mirrored drawing against a point sampler, and scrolls through a wrap. It also compares the entire rendered video and sound byte for byte for all three shade settings. The two layouts share the same renderer, so check the reference picture digest too when changing drawing code.

| Revised scenes | Frames | MD5 of host video |
|---|---:|---|
| 4 shades | 8,890 | `7d94f4c976ad363b2730adc4de6bdb44` |
| 8 shades | 8,890 | `ec135d957b276022731ec72d0f8ca1f7` |
| 16 shades | 8,890 | `a730aba68327e5101a90b2bfcb2b0289` |

To reproduce the last line, run `./workshop/test/look.sh 54 140 185 286` and `md5sum workshop/test/out/v.raw`. A changed story or new drawing can legitimately change the digest.

### Sprite storage

`overture/pack_rows.py` chooses a layout for each sheet after cropping and sharing duplicate frames. It trims zero bytes from both ends of each row and stores repeated byte sequences just once. The high bit of the frame offset marks a row directory. Each row takes one aligned 32-bit read for its byte offset (16 bits), left margin (8 bits) and length (8 bits). Positions are relative to the existing crop box. The low and high nibbles of every stored pixel retain their light and coverage values.

The rectangular format remains available for wide images, data beyond the 16-bit offset limit and any sheet where the directory would cancel the saving. Parts keep their original layout. No scanline buffer or heap allocation is needed. The renderer skips the empty edges and splits scrolling strips at each wrap. The Studio sampler uses the same decoder when rebuilt.

## Test build · 28 December 2026, 03:01 WITA

Both builds ran for 181 simulated seconds on espemu `36cf93e` with the workshop panel patch, Xtensa GCC 12.2, esptool 5.7 and the stock 8 shades. All 65 reports on each build showed 33 pictures/s with no sound gaps.

| Measurement | Original `03088c3` | Packed and clipped |
|---|---:|---:|
| Flash image, bytes | 919,320 | 821,992 |
| Slowest picture, ms | 20.892 | 20.002 |
| Releases over 200 µs late | 2 | 9 |
| 99th percentile release interval, ms | 10.059 | 10.168 |

Treat this as a test build until the display timing is checked on hardware. At 102 Hz the simulated row counts on the first two planes varied by up to two exposures over the observation window. At 105 and 112 Hz the spread was at most one exposure. The panel model reported 0.00% rows with another plane's picture at all three rates. This cannot establish flicker on glass. The extra misses cluster around 112–136 seconds, worth checking before a release. The published binary and prebuilt WebAssembly bundle are unchanged.

## Earlier board report

**One real board has run it so far** (28 December 2026, a yellow and blue SSD1306): the greys are there, and in a film of 56 s the sound stays with the song to within 10 ms. How much it flickers for the eye, and other displays, are still to be looked at.

## Jobs that somebody can take

1. **Pack the art further.** Opaque pixels could use four bits. Measure the CPU cost against the current byte-addressable rows, especially during the day-to-night transition. Keep the host output identical and check the chip timing.
2. **More foxes in parts.** Trots, runs and slopes took 99 KB as whole pictures and take 25 KB as parts: see `cut/kit.py`, and `piece` and `fox` in `overture/scenes.c`. Next would be the upright walks and the jumps: check first whether two sheets have the same poses.
   **Kouzy's rule: every different expression is kept.** Share legs, tails and heads with the same face, but never replace one face by another, and do not forget small things like drops of sweat.
3. **The slowest picture**, where day turns into night (beats 98-111): both skies are drawn on top of each other there.
4. **Real hardware.** SDA GPIO13 (D7), SCL GPIO12 (D6), sound GPIO3 (RX). Tap FLASH for 4, 8 or 16 shades, hold it for slower planes. Which looks best, and does it flicker?
5. **Unused parts of the sheets:** roots, stony earth, the new grass edges and the log bridge from `forest-tiles-day`.
6. **Story and map** need no C at all: the story and the scenes in the [TLFS Studio](../studio) (tab Show), and `overture/world.txt`, explained at its top. Mistakes are reported with their line number.
7. **Missing art:** CutieDot has editable jump and slope rigs in the studio. The stock story still uses her existing slope parts and does not play her jump. Distinct expressions on the slopes would help. If new sheets have the same poses as Kouzy's, only her heads have to be stored.

Jobs 1-3 touch the same drawing code, so one person should take them. 4-7 can go on at the same time.

## Please keep in mind

- After changing `cut/`, run `cut/full.py` as well: it makes `studio/full`, the same pictures in colour for the studio.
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
