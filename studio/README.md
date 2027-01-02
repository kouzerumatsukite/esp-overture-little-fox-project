# TLFS Studio

New project downloads use `.tlfs.json` (The Little Fox Show). Existing `.fox.json` projects can still be opened. Rig/map JSON and tracker song files are unchanged.

Open [`index.html`](index.html) in a browser. Nothing to install, and it works without a server.

![The scene studio with a 320 × 240 screen](../docs/studio.png)

| Tab | |
|---|---|
| **Show** | The whole Overture with its music, or your own show with a song from the tracker. The story is text on the right and blocks on the timeline: type, or drag a block to another beat, and see it at once. |
| **Rig** | Pose body parts, hang them on each other, turn, scale and **bend** them, arrange frames, and let it calculate in-betweens. Metatiles from the tile studio can be parts, too. |
| **Tiles** | Paint maps out of tiles and things, small or up to 512 × 128 tiles. Select some tiles and make a **metatile**: change it once, and every map that holds it changes. Reads and writes the demo's `world.txt`. |
| **Scene** | Put rigs, maps, pictures and words together, with keys on a timeline, distances, a camera that follows, and triggers. Foxes stand on the ground, lean on slopes and glide over every edge, along an easing. Moving and turning can have different easings. |

The preview shows the real picture of the screen: OLED (1, 2, 3 or 4 bits, so 2 to 16 shades) or TFT (16 or 8 bits), dithered or not, at 100 % or bigger, with **Antialias**, **Bilinear** and how small the chip keeps its sprites. It can be hidden, and "Wide stage" hides the panels as well. Screens from 128 × 48 to 480 × 320 are in the list, others can be typed in.

For the Overture movie, **Antialias** (2×2 coverage) and **Bilinear** are now available in both Show and Scene and share a saved setting. Choose OLED or the exact chip preview in Show to see the shared fixed-point renderer; **TFT filter** adds the optional enlargement filter on ILI9341 (disabled for native 1× ST7735). Dither can be switched independently. Full-color artwork previews use the corresponding browser sampling controls, not the actual tinted chip palette. Firmware build flags are documented in the [main README](../README.md); preview settings do not change the project JSON.

## Files

- **Export → The whole project** gives one `.tlfs.json` with everything in it, your own pictures as well. **Import** opens it in any other browser. You can also drop files anywhere on the page.
- Import also takes single rigs (`.rig.json`), maps (`.map.json`), `world.txt` and pictures. Those are added to what is open. One undo takes any import back.
- [`projects/`](projects) and [`rigs/`](rigs) are listed in the Open window. To share something, export it and [upload it here](https://github.com/kouzerumatsukite/esp-overture-little-fox-project/upload/main/studio/projects).

## Watch Peek!

[Replay the scenes and take notes](https://kouzerumatsukite.github.io/esp-overture-little-fox-project/roadmap/) or use the [Peek! polish checklist](../docs/peek-polish.md) to choose an edit.

Choose **Open → peek** in Studio, then press **Play** in **Show**. In [Peek! • The Telltale Tail](projects/peek.tlfs.json), Kouzy tries to hide from CutieDot. The seven scenes follow the seven sections of [Peek! (Kouzy’s Theme)](https://github.com/kouzerumatsukite/esp32-macro-tracker/blob/5f189b6/dist/kouzy-theme.mjs), composed and programmed by Claude for ESP32 Macro Tracker. The project includes the tracker song and uses six rows per beat.

In **Scene**, choose a scene and scrub the timeline to see how the actions fit together.

| Start | Scene | What to try |
| --- | --- | --- |
| 0 s | `peek` | In [CutieDot searches](rigs/cutiedot-searches.rig.json), watch who looks where: Kouzy only comes up while she looks away. |
| 8 s | `tiptoe` | [Kouzy sneaks in a bush](rigs/kouzy-sneaks.rig.json), one step to every beat, until [he is caught](rigs/kouzy-caught.rig.json) and [the bush flies off](rigs/bush-flies-off.rig.json). [CutieDot copies every step](rigs/cutiedot-sneaks.rig.json), [finds out](rigs/cutiedot-finds-out.rig.json) and [runs after him](rigs/cutiedot-chases.rig.json). The camera moves in for the guilty smile. |
| 16 s | `slip` | The camera races through the trees to a clearing with sunset, mountains and a lantern, until [Kouzy trips](rigs/kouzy-trips.rig.json) over a branch. [CutieDot cares](rigs/cutiedot-cares.rig.json) has her whole reaction, from the chase to the hidden giggle. |
| 24 s | `alibi` | Scrub to 4.75 seconds. The [firefly](rigs/golden-firefly.rig.json) has its own path between the foxes’ noses. Move it independently of [the sneeze](rigs/firefly-sneeze.rig.json). |
| 32 s | `cheeks` | In [Two by the bay](rigs/two-by-the-bay.rig.json), the foxes turn one at a time before they look at each other. |
| 40 s | `tail` | Watch the firefly land on **The telltale tail** behind the bush. The tail has its own keys. |
| 48 s | `encore` | [a high five that knocks both over](rigs/big-high-five.rig.json) starts one second after the foxes run onstage, then [a hug and goodbye](rigs/hug-and-goodbye.rig.json). |

The [glasses](../sheets/kouzy-catches-glasses.png), [duets](../sheets/peek-duets.png) and [landscapes](../sheets/peek-places.png) come from generated sheets. The bay scene uses the original [seated poses](../sheets/together-sitting.png). The project includes the cutouts, so you can import it on its own.

## Pose the foxes

In **Open**, choose **Kouzy peeks**, **Kouzy adjusts glasses**, **Kouzy blushes**, **CutieDot waves**, **CutieDot sends love** or **CutieDot giggles**. Each rig loops for two seconds at 16 fps. The files include their own cutouts from the front and pose sheets in `sheets/`.

In **Rig**, turn the head to move the halo with it, or select the halo to change its tilt independently. Select the left and right paws separately in the blush and giggle rigs. In **Scene**, put two rigs on the same timeline and offset one by four frames to make one fox react a quarter second later.

## Preview a jump

Under **Open**, choose **cutiedot jumps**, **cutiedot walks uphill** or **cutiedot walks downhill**. You can also import the matching file from `rigs/`. All three reuse the built-in CutieDot parts. The jump plays once at 15 frames per second. The two eight-frame walks loop at 9 and 11 frames per second on slopes that rise or fall one dot every two dots across.

In **Rig**, set **Preview speed** to ½× or ¼× to inspect paw contact. This setting only affects playback in the editor. **Speed** still sets the exported frame rate. Stop selects the current key frame. A calculated in-between belongs to the preceding key.

With **Loop** off, the last key stays on screen. Press Play there to replay from the beginning. Onion skin and the comma and period keys respect the ends of the animation. With **Loop** on, both ends join as before.

## The Overture

The demo is a project like any other, `overture/studio/overture.fox.json`, and the page opens with it. It holds the **story** (who says what, effects, the walk, and which scene is on) and the **scenes**. In the scene studio their time is in beats, and besides rigs, maps and pictures they have two more kinds of elements:

- **Pictures of the demo**, everything in `overture/art`, as grey as the chip has it. They can have several frames, by the second or on the beat, repeat to both sides, and make room for a portrait.
- **Layers of the demo**, things that code draws: mist, rays, the curtain, the orchestra, Kouzy on his way through the world. Each has the few fields that mean something for it, and they can have keys like everything else. [`layers.js`](layers.js) lists them, and `demo_layer()` in [`overture/scenes.c`](../overture/scenes.c) draws them.

**Full art**, in the list of looks, shows the demo with the original drawings: in colour, 1024 x 384 dots instead of 128 x 48. It is still the demo's code that draws; it tells [`full.js`](full.js) which picture goes where, and `full/` has the same pictures eight times as big. What has no drawing, such as mist and rays, is read from the small picture and laid over the big one as light. The yellow words stay as the display has them. After a new sheet, `python3 ../workshop/cut/full.py` makes `full/` again.

What you see is not a copy of the demo: `live-data.js` is `scenes.c`, the player and the song as WebAssembly. **Nothing has to be built to see a change.** To get it onto the chip: Export, The whole project, then `./build.sh overture.tlfs.json` in the main folder. A file has a line for every key, so a change is easy to see in the repository.

Only these need [`make-live.sh`](make-live.sh) (clang and wasm-ld) after `./build.sh`: new pictures in `overture/art`, a new `world.txt`, another song, and new layers or hooks in C. A new layer is a line in `layers.js` and a `case` in `demo_layer()`.

**Hooks** are triggers that the demo's code hears. A trigger of a scene with "The code hears it" and the name of a hook calls `demo_hook()` in [`overture/scenes.c`](../overture/scenes.c) from the moment one of its flags (or a `fire` line of the story) fires it, in every picture, with how long ago that was and its arguments. "Make it a hook of the demo" in the trigger's panel sets the name and the arguments. There is one so far, `sparkle`: a star (`kind=0`) or a glint (`kind=1`) that twinkles once where you put it, as fast as its speed says. A new hook is a line in `DEMO_HOOKS` of `layers.js` and a `case` in `demo_hook()`.

The CPU graph of these scenes was measured in the emulator (`overture/chip-load.json`, how busy the chip is in each half beat), so it does not know your changes yet.

Scenes of other projects work as well: `overture/studio/NAME.tlfs.json` (or the older `.fox.json`), and `scene 60-84 NAME iris` in the story. They are not in the live picture. Words of the scene studio stay out of the demo, because the story has its own letters.

## The camera, and distances

A scene has one camera, with keys for **across**, **down** and **into the picture**. Everything else only says how far away it is, and moves by itself when the camera does. So a walk or a flight through a gate is two or three keys on the camera, and none on the pictures.

- **How far away** (Moves with the camera): 1 is where the foxes are. 0.5 is twice as far away and moves half as much, 2 is close to us and moves twice as much, and 0 goes with the camera and never moves, like a title. Pictures of the demo get their usual distance when you put them on the stage.
- **Into the picture %** on the camera flies forwards. At 50 % half of the way to the foxes is left: they are twice as big, mountains only a little bigger, and close plants already fly past and are gone. At 100 % we are where the foxes were. Below 0 the camera goes back.
- Things can have it, too: a fox with 100 % has walked away from us, as far as we were from him, and is half as big. Look at Kouzy in the scene `gates`.
- Layers that code draws follow the camera, too, if they are somewhere (not the title, petals or twinkles). The adventure (`world`) already walks along with Kouzy by itself, and the orchestra goes from one friend to the next; the camera comes on top of that. To get closer to him, put a key on the camera with 30 % into the picture, and about -12 across, so that he stays where he is.

The chip does the same sum: `left` in [`code/fox_scene.h`](code/fox_scene.h). In C, a layer calls `look(q, distance)` and then draws as if there was no camera; `blit()`, `piece()`, `alive()` and `strip()` do the rest.

**Camera attachment and sprite effects.** In Scene select an element. Camera attachment chooses World / parallax (the existing depth) or Attached to camera (screen coordinates, unaffected by camera pan, zoom and travel into the picture). Attachment does not rewrite any position or size keys. Code layers that use the studio camera can also ignore it; their own story-driven motion still runs. Other procedural layers expose only the parameters that their code reads.

Flash white % is a keyframed tint for artwork, rigs, pictures, maps and text (0 = unchanged, 100 = pure white before light). It follows the movement easing and keeps transparency. Artwork also has Opacity %, independently of Light %. The demo's gate traveller now has its flash authored in the scene, not tied to an asset name or song beat. Existing projects without these fields use their original camera/depth, zero flash, and full art opacity; old Overture projects also restore the traveller's flash when imported. The generated C tables expose these values in `FoxSprite.white` and `FoxSprite.transparent` (0–255, the latter inverse opacity).

## Another song

**Song**, in the tab Show, takes an `.esptm` from the [ESP32 Macro Tracker](https://github.com/kouzerumatsukite/esp32-macro-tracker) (Export, Project file). You can also drop one on the page. It plays with the same player as the chip, up to ten minutes. Then either this show gets the new song, or a new show begins, with a first small scene to go on from.

The story and all scenes count in **beats of the song**: "Rows in a beat" says how many rows of the tracker that is, usually 4. The timeline shows how loud the song is, and the little meters show its voices, 0 to 15, which rings and flying notes can follow.

**The words act, too.** In a `say` line, words in square brackets say how: `say 28-32 none - [left spaced run] Run!`

| Word | What it does |
| --- | --- |
| `left` `center` `right` | where the line stands |
| `spaced` | its letters move apart |
| `spread` | they move apart more and more: gl i  d   e |
| `typed` | says it slowly, letter by letter, and the dots take their time |
| `quick` | like `typed`, but faster |
| `swing` | hangs and swings like a sign |
| `glide` | sails in and out, letter after letter |
| `run` | runs in from the left, and off to the right |
| `big` | the big letters |
| `shake` | shakes every way, up, down and sideways (with a place, a spacing or `typed`) |
| `quiver` | stands still, but now and then one letter slips by one dot |
| `wave` `bounce` `tremble` `drop` `slide` `fade` `sink` `pop` `float` `still` | as before |

One move, one place and one kind of spacing go together, and `typed` with any of them. Place and spacing are for lines without a frame (speaker `none`, or `big`).

**A quiet moment.** `hush 42.5-47.7 10%` turns the song down between these beats, or off without a number, and lets it come back. The sounds (`sfx`) stay as loud as they are. `pause 40-52` lets the song wait at beat 40: twelve beats later it goes on from where it was, and the show is that much longer.

**The music goes on from scene to scene.** A scene can bring a song of its own: open it with "Keep it for single scenes" (or choose "Another song" at Music in the tab Scene). It begins with that scene and plays on until another scene brings one, and "The song of the show" starts the first one again. The beats just go on counting. A scene that is not in the story goes on with the music from where you last heard it, also while it loops.

## Sounds

A second `.esptm` can be a box of sounds: **every macro is a sound**, and its notes are left out. A macro bank of the tracker (`-macros.json`) works, too. [`sounds/little-fox-sounds.esptm`](sounds) is one to begin with: 25 sounds, ten of them the silly ones of Peek!, made by [`../music/little-fox-sounds.mjs`](../music/little-fox-sounds.mjs), and you can open it in the tracker and change them.

- In the tab **Scene** they are on the shelf. Tap one and it plays at the gold line; every key of it is one more time. A key has a note (C-4 is as it was made) and a loudness, and "Hold" lets the macro repeat, as in the tracker. Hung on a trigger, it plays whenever that is fired.
- In the tab **Show** the story has a line for them: `sfx 60 jump C-4 80%`.
- A macro with a release plays that after itself. Three sounds are heard at once; a fourth one takes the place of the one that is over first.
- Videos have them, and the chip plays them beside the song ([`../engine/sounds.c`](../engine/sounds.c)). That takes about 0.7 KB of its memory, and nothing if the show has no sounds. The C export of a single scene leaves them out.

The song travels inside the project. `./build.sh NAME.tlfs.json` builds that show for the chip, song and all. [`esptm.js`](esptm.js) is the tracker's own code out of `../music`, bundled by [`make-esptm.mjs`](make-esptm.mjs).

## Videos

**Video**, in the tab Show or under Export, makes an MP4 with the music: the whole show or some beats of it, in full art, as the OLED shows it, or in white on black, up to 2560 x 1440. Scenes without music can be filmed from the scene studio. It is not a screen recording: every picture is drawn and encoded one after the other by the browser itself, so nothing stutters and nothing leaves the computer.

It needs a browser with WebCodecs, such as Chrome, Edge, or a new Firefox or Safari. The sound is AAC where the browser has it, otherwise Opus (Chrome on Linux). Browsers do not let a page film pictures that were opened from a folder, so for full art start `python3 -m http.server` in the main folder and open `localhost:8000/studio`. [`video.js`](video.js) has the encoder and a small MP4 writer.

## Triggers, for code

An element can wait for a trigger instead of playing from the beginning. A trigger has a name, can hide its elements again after some time, and accepts the arguments you tick: position, first frame, speed, size, turn, visibility, mirror. Up to four more can be its own, with a name you give them, such as `power` or `kind`: whole numbers for your code. Flags on the timeline fire it for trying out, each with its own values, and "Fire" works while the scene plays.

**The code hears it**, ticked on a trigger, goes the other way: then its flags belong to the scene. The export keeps them, and `fox_play()` fires each of them at its time and calls your function with its arguments, so the scene can tell the game when to shake, where to throw a spark or how strong the wind gets. A trigger like that does not need to show anything. In the timeline it says "(code)".

**Export → This scene for ESP8266 and ESP32 (C)** writes one header with keys, triggers and pictures. **Only what the scene uses goes in**: rigs that nobody plays, hidden elements, unused parts and tiles stay out, pictures are cut to their edges, and the same picture is kept once. The export says how much that is; the little walk needs 23 KB for an OLED and 158 KB for a 320 × 240 TFT.

[`code/fox_scene.h`](code/fox_scene.h) plays it, and [`code/fox_art.h`](code/fox_art.h) draws it, a few rows at a time, with turned and scaled parts, in shades for an OLED or RGB565 for a TFT. Both use whole numbers only and no memory of their own. On a bare ESP8266, `#define FOX_WIDE` before them makes all tables whole words, so that they can stay in flash, and `FOX_POLL()` is called all the time while it draws.

```c
#include "a_walk_in_the_forest.h"
FoxPlayer play;
static uint16_t rows[320 * 16];                               // uint8_t for an OLED

fox_begin(&play, &a_walk_in_the_forest, millis());

FoxArgs a = fox_args(); a.has = FOX_X | FOX_START; a.x = 90; a.start = 3;
fox_fire(&play, A_WALK_IN_THE_FOREST_HELLO, millis(), &a);    // NULL instead of &a: its own values

const uint32_t now = millis();                                // the same time for the whole picture
for (int y = 0; y < 240; y += 16) { fox_paint(&play, &a_walk_in_the_forest_art, now, rows, y, 16); send(rows, y, 16); }
```

**Only keys and triggers (C)** leaves the pictures out, for a program that draws its own: `fox_draw(&play, now, sprite, NULL)` tells your function what to draw, where, how big, how far turned and which frame.

The triggers that the code hears, and their own arguments, have names in the export as well:

```c
static void heard(uint8_t trigger, const FoxArgs *a, uint32_t late, void *user) {   // late: so many ms after its flag
  if (trigger == A_WALK_IN_THE_FOREST_SHAKE) shake(a->x, a->speed, a->value[A_WALK_IN_THE_FOREST_SHAKE_POWER]);
}
fox_play(&play, millis(), heard, NULL);                       // once a picture, before fox_paint or fox_draw
if (fox_since(&play, A_WALK_IN_THE_FOREST_SHAKE, millis()) < 300) ...   // ms since it was fired, -1: not yet
```

A scene that loops fires them again with every turn. `fox_fire()` takes the own arguments too: `a.has = FOX_VALUE(0); a.value[0] = 3;`.

What a trigger does not accept is ignored. A rig's frames can be exported as a colour strip or as an RGB565 array.

## The CPU graph

Above the timeline is how busy the chip is with every picture. The gold line is 100 %, the time of one picture. What crosses it turns red and takes longer than one picture. Choose the chip and the pictures a second, add the milliseconds your other work takes (music, input), and say whether the program waits while a TFT is being fed.

It counts what `fox_art.h` would do for every picture. The cost of each step was fitted to 585 pictures timed on the emulated ESP8266 of [espemu](https://github.com/kouzerumatsukite/espemu), slow flash included: 3 % off on average, 20 % at worst. 80 MHz and the ESP32 are only scaled from that. On an OLED, turning shades into bits is not counted, so put that into the other work.

## How it is made

`common.js` (pictures, bending, maps, project, undo), `rig.js`, `tiles.js`, `scene.js`, `pack.js` (pictures for the chip), `files.js` (import, export, sheet cutter, start). `make-parts.py` and `make-tiles.py` cut `parts.js` and `tiles-data.js` out of the sheets in `../sheets`. `make-list.py` writes `files.json`, the list for when GitHub cannot be asked.

Tested in Chrome with mouse and touch. [`../workshop/test/studio.mjs`](../workshop/test/studio.mjs) exports every kind of project, rig and map, imports it in a fresh browser and checks that the data, every rig frame, every map and the scenes come back the same. The C player was compared with the studio at 65 moments of a scene with triggers, zoom, slopes and every kind of movement: 544 sprites, all with the same frame. What it draws was compared with the preview (Antialias and Bilinear off) at 29 moments each on two screens: on average 1 to 5 of 100 pixels differ, where something lands one pixel beside. It has not run on a real board yet.
