# Overture for a Small Fox

[Home](https://kouzerumatsukite.github.io/esp-overture-little-fox-project/) · [Scene editor](https://kouzerumatsukite.github.io/esp-overture-little-fox-project/studio/#scene) · [Web flasher](https://kouzerumatsukite.github.io/esp-overture-little-fox-project/flasher/) · [Peek! roadmap](https://kouzerumatsukite.github.io/esp-overture-little-fox-project/roadmap/) · [Player roadmap](ROADMAP.md) · [About](https://kouzerumatsukite.github.io/esp-overture-little-fox-project/#about)

**TLFS — The Little Fox Show** is the movie engine, Studio, player and shared asset format family. *Overture for a Small Fox* is its first show. ESP8266/ESP32 describe hardware targets, not the format namespace.

New project exports use `.tlfs.json`; existing `.fox.json` projects remain readable. The draft playback formats are `.tlfsmovie` (TLFM), `.tlfsref` (TLFR), `.tlfslib` (TLFL) and headerless `.tlfsobj` shared objects. Re-export old draft binary packages and libraries from editable sources; renaming alone is not sufficient. Tracker `.esptm` and `.esptb` are unchanged.

The beginning of a game that does not exist yet, for an **ESP8266** and a small **OLED**. Three minutes, sixteen voices of music, one small golden fox who follows a tune into a dark wood.

**[Play Overture in Studio](https://kouzerumatsukite.github.io/esp-overture-little-fox-project/studio/#show)** or [watch Peek! on the homepage](https://kouzerumatsukite.github.io/esp-overture-little-fox-project/#shows).

![Stills from the demo](docs/stills.png)

- **Real greys** on an ordinary black and white SSD1306: 8 shades, about 33 pictures a second with a 9.984 ms plane period
- A small **tile engine**: the map is a text file, story and scenes are data from its own studio, and the fox finds his own way over the hills
- **Dialogues** with faces, moving letters and speech bubbles, all in time with the orchestra
- **No SDK, no Wi-Fi, no operating system.** Just the bare chip.

Direction by [Kouzy](https://github.com/kouzerumatsukite). Art by ChatGPT. Music, story, scene and code by Claude. The song was made in the [ESP32 Macro Tracker](https://github.com/kouzerumatsukite/esp32-macro-tracker), and the greys come from [Minespclone](https://github.com/kouzerumatsukite/Minespclone).

> **It runs on a real board!** First seen on 28 December 2026, on Kouzy's ESP8266 with a yellow and blue SSD1306. If you try it on yours, please tell us how it looks!

![The demo on Kouzy's breadboard: "This game is so pretty!" and "HELLO...?" on a small yellow and blue OLED](docs/real-board.jpg)

## Try it

The [browser flasher](https://kouzerumatsukite.github.io/esp-overture-little-fox-project/flasher/) installs the ESP8266 build for the SSD1306 OLED. Use a USB data cable and desktop Chrome or Edge with Web Serial. Back up your board first. You can also install the same image with esptool.

Flash [`ready-to-flash/overture-demo.bin`](ready-to-flash) at address 0:

    esptool.py --port /dev/ttyUSB0 write_flash 0x0 ready-to-flash/overture-demo.bin

| Part | Pin of the ESP8266 |
| --- | --- |
| OLED SDA | **D7** (GPIO13) |
| OLED SCL | **D6** (GPIO12) |
| OLED VCC, GND | 3V3, GND |
| Sound | GPIO3 (RX) |

A piezo buzzer can go straight on the sound pin, a bare speaker or headphones cannot. The [player's README](https://github.com/kouzerumatsukite/esp32-macro-tracker/blob/main/esp8266/README.md) shows how to connect an amplifier. An OLED on D2 (SDA) and D1 (SCL) works too, but those pins are too slow for greys, so there it shows dots.

**The FLASH button:** a tap changes between 4, 8 and 16 shades (more shades flicker more). Holding it for 0.6 s makes every plane 0.5 ms longer. Try that if dark bands move over the picture. The serial port (115200) says what is set.

The OLED scheduler writes the artwork in the dark. For about 55% of a plane the MUX is parked on the 16 scroller rows, and then pages 0–5 of the next plane are written. At the deadline the MUX is released to 64 rows for 45% of the plane, about one scan of the panel, so each row of the artwork is lit once, from a plane that is complete; a new scroller is written while the scan is in the artwork. Release-to-release timing is 9.984 ms per plane. Only a very late park extends the period to leave a 16-row interval. A complete picture owns all its planes; if rendering misses a boundary, the whole old picture repeats. Animation uses committed audio-clock snapshots and measured presentation cadence. The 100% profiling reference is 29.952 ms; the UART reports newly flushed pictures and late releases. `workshop/test/espemu-scan.patch` gives espemu's OLED a scan (`SCAN=4490`: 64 rows take that many microseconds, a guess): there no plane has old rows in it, where 72% had some when the artwork was written during the scan. The panel clock is not readable, so validate this on Kouzy's actual panel.

### On a colour TFT

The same demo also runs on an **ILI9341** (320 × 240, twice as big) or an **ST7735** (160 × 128): build it with `TFT=ili9341 ./build.sh` or `TFT=st7735 ./build.sh`, which makes `build/overture-demo-ili9341.bin` or `-st7735.bin`. A TFT has real shades, so nothing flickers; they become colours, and the words above the picture keep their own.

| Part | Pin of the ESP8266 |
| --- | --- |
| TFT SCK (CLK) | **D5** (GPIO14) |
| TFT SDA (MOSI, DIN) | **D7** (GPIO13) |
| TFT CS | **D8** (GPIO15) |
| TFT DC (A0, RS) | **D1** (GPIO5) |
| TFT RST | **D2** (GPIO4), or 3V3 with `TFT_RST=-1` |
| TFT VCC, LED, GND | 3V3, 3V3, GND |
| Sound | GPIO3 (RX) |

A tap on FLASH gives other colours: warm light, yellow and blue as on the OLED, or white. Panels differ, so these can be changed when building: `TFT_SPI_DIV=4` (the speed, 80 MHz divided by it: try a bigger one if dots are wrong), `TFT_FLIP=1` (upside down), `TFT_RGB=1` (red and blue swapped), `TFT_INVERT=1` (light shown as dark), `TFT_X_OFF` and `TFT_Y_OFF` (ST7735 panels that begin a dot or two in), `TFT_DC` and `TFT_RST` (4, 5 or 12). The TLFS Studio shows it as the chip does: choose **ILI9341** or **ST7735, as the chip shows it** in the tab Show. It has not run on a real TFT yet.

## Build it

    ./build.sh          # makes build/overture-demo.bin

Needs `xtensa-lx106-elf-gcc`, esptool, node, and python3 with numpy, opencv-python and cairocffi. `GREY_BITS=2|3|4` sets the shades at the start. `GREY_SPI_DIV=10` is the speed of the OLED: if the picture has wrong dots, try 16 or 20. The firmware defaults to `VOLUME=250` (250%, with rounded-off peaks, for a small buzzer). Override with `VOLUME=100` for the previous level.

`PC=1 ./build.sh` makes `build/overture/host` instead, which draws the same pictures into a file.

### The show as a movie package

`./build.sh` also writes the show as plain content (`build/overture/movie/`), and `node studio/export-movie.mjs build/overture` packs it into one file, `build/overture/overture.tlfsmovie`: pictures, parts, the world, beats, story, the scenes of the TLFS Studio and the songs, without any C. `MOVIE=1 ./build.sh` builds the same firmware with that package inside it instead of the generated C; `MOVIE=1 PC=1 ./build.sh` does the same for the PC. `./workshop/test/movie-parity.sh` plays the whole show both ways and checks that every picture and every sample is the same. The format is in [docs/espmovie-format.md](docs/espmovie-format.md), the plan towards a player that loads movies by itself in the [roadmap](ROADMAP.md). The normal build stays as it was.

For **movie development** use a directory with separate JSON files for pictures, parts, joints, scenes, story and songs. For **optimized playback** repack it into one deterministic binary. The original TLFS Studio and Macro Tracker projects remain the highest-level editable source.

```sh
# Generate the stock development folder (new/empty directory).
PC=1 ./build.sh
node studio/export-movie.mjs build/overture --unpacked build/movie-dev
# After editing an individual file, repack without regenerating artwork or C.
node studio/export-movie.mjs --from-unpacked build/movie-dev --out build/edited.tlfsmovie
# Build the PC player once, then test any trusted development package.
PC=1 MOVIE=1 ./build.sh
build/overture/host --movie build/edited.tlfsmovie video.raw sound.raw 0
```

The folder is normalized JSON, not a replacement for the original artwork or Studio projects.

### A show in a folder on the chip

The player can also live on the chip alone, with the show as a folder in LittleFS. Then a changed show needs no new firmware:

```sh
./movie.sh --player                              # once: build/movies/fox-player-st7735.bin
./movie.sh studio/projects/peek.tlfs.json        # build/movies/peek/show/, and the same as littlefs.bin
esptool.py write_flash 0x0 build/movies/fox-player-st7735.bin 0x200000 build/movies/peek/littlefs.bin
# after a change in the project: make the folder again, and flash only that
./movie.sh studio/projects/peek.tlfs.json && esptool.py write_flash 0x200000 build/movies/peek/littlefs.bin
```

- `movie.sh` plays the whole show on the PC, keeps only the pictures it uses, and checks that the small movie looks and sounds the same as the whole one. Peek! is 293 KB in colour instead of 898 KB, the Overture 727 KB. The chip can look at 764 KB of it directly. A bigger movie, up to 1788 KB, keeps the pictures that it shows least in a part behind that, and reads them from there in small pieces; `movie.sh` sorts them by itself. In colour the pictures are packed as well, so Peek! with all its close-ups takes 806 KB instead of 1146.
- It is in colour for the ST7735. `TFT= ./movie.sh …` makes greys for the SSD1306. A movie in colour needs the colour player, a grey one the grey player.
- When it starts, the player compares the folder with its copy in the mapped part of the flash. If they differ, it checks the new movie, copies only the 4 KB pieces that changed, compares every byte, and then plays. If the power goes in between, the next start does it again. Meanwhile the screen says *Loading...*, with a bar and the name of the piece that it is at. The first time, Peek! takes about 36 seconds; a start without a change takes 6 (in the emulator).
- **Not tried on a real board yet.** This layout uses 0x040000 to 0x100000 for the copy, up to 0x200000 if the movie is bigger than 764 KB, and 0x200000 to 0x3F8000 for LittleFS, so flashing it replaces the all-in-one demo and whatever else is there.

### Optional picture filtering

The firmware and the movie's OLED/chip preview default to nearest-neighbor, just as before. Enable one or several flags when building:

| Build flag | Effect |
| --- | --- |
| `BILINEAR=1` | Four neighboring source texels for scaled or fractionally placed artwork (also rotated packed rig/map sprites). Coverage is interpolated with luma, so transparency does not produce black halos. |
| `AA=2` | Four spatial samples (2×2) per transformed artwork pixel, with coverage-aware blending. Can be combined with bilinear; aligned 1× artwork keeps its sharp pixels. In colour, scenes from the studio have a quick way for it: dots that need no mixing are only looked at. Peek! runs at 29 to 66 pictures a second with it, and at 40 to 72 without (in the emulator). The movie players in colour have it on; `AA=0 ./movie.sh --player` leaves it out. `TFT=ili9341 ./movie.sh --player` makes one for the ILI9341: it plays the same folder, every dot twice as big, at 22 to 32 pictures a second. |
| `TFT_FILTER=1` | Interpolate luma at the physical panel's pixel centers before RGB565 conversion; only changes a TFT enlarged by `TFT_SCALE>1`. Text remains sharp. |

For example, `TFT=ili9341 BILINEAR=1 AA=2 TFT_FILTER=1 ./build.sh`, or `AA=2 ./build.sh` for OLED. Set flags to 0 for the original nearest renderer. These options do not enlarge the framebuffer; the extra samples cost CPU time. Default TFT builds convert the 128×48 luma canvas to tinted RGB565. For original artwork colors, add `COLOR_ART=1` to the compiled TFT build. See [filtered color, MP4 recordings and the FPS/CPU monitor](docs/color-prototype.md). **Show → ILI9341/ST7735, as the chip shows it** matches the device path. The generic full-color TFT previews are artistic previews. The switches in Studio are local preview settings, not modifications to the exported movie or build flags.

Use Actions → ESP8266 frame CPU profile → Run workflow → sampling to measure each option across all three displays. Nearest is the automatic profile; optional filters may miss the 33.39 FPS budget.


The build shares identical rows of sprite pixels by default. Use `PACK_ROWS=0 ./build.sh` to compare with the rectangular layout. Run `./workshop/test/compare-art.sh` to check both layouts on the host at 4, 8 and 16 shades. See the [workshop notes](workshop/README.md) for details.

## Change it

![The studio plays the whole demo, with the story beside it](docs/studio-show.png)

No C needed for these, just build again:

- [`overture/world.txt`](overture/world.txt) is the map, a letter for every tile.
- **Story and scenes** are one project of the [TLFS Studio](studio), [`overture/studio/overture.fox.json`](overture/studio). Open [`studio/index.html`](studio) in a browser: the tab **Show** plays the whole demo with its music, and every change can be seen at once, because the page runs the same C code as the chip. **Full art** shows it with the original drawings, in colour and eight times as big. When you like it, export the whole project and run `./build.sh overture.fox.json`. Times are beats of the song, so the story slows down and rushes with the orchestra.
- **Your own song:** the studio opens `.esptm` files of the [ESP32 Macro Tracker](https://github.com/kouzerumatsukite/esp32-macro-tracker) and starts a new show for them, which builds for the chip in the same way. A scene can bring a song of its own, and a file of macros becomes a box of [sounds](studio#sounds) for the timeline.
- [`overture/art/`](overture/art) has every picture as a PNG with transparency, frames side by side. `FRAMES` in `overture/gen.py` says how many.
- Foxes who trot, run or walk on slopes are built from **parts**: head, tail, scarf, halo and a body for every step (`PARTS` in `gen.py`, and `overture/joints.json` for where they go). Kouzy runs happily and scared on the same legs, and CutieDot borrows his body, tail and halo in her own shades. Every different face has its own picture.

The orchestra: a fox plays the violin, a rabbit the cello, a badger the bass, a deer the horn, an owl the trumpet, a squirrel the harp, a raccoon the drum and a mouse the cymbals. Each of them plays when their voice of the song does. The clarinet is Kouzy, and the flute is a secret until the fifth scene.

## Roadmap: a reusable movie player

The firmware can now be separate from its movie data ([a show in a folder on the chip](#a-show-in-a-folder-on-the-chip)), so far in the emulator. Next come real boards, and TLFS Studio exporting the folder by itself. See the [roadmap](ROADMAP.md), [playback format design](docs/espmovie-format.md) and [content loader design](docs/content-loader.md).

## Help with it

Want to animate a fox without any code, or change the demo itself? Open the [TLFS Studio](https://kouzerumatsukite.github.io/esp-overture-little-fox-project/studio/) in your browser, or [`studio/index.html`](studio) from a copy of this repository. The **TLFS Studio** plays and edits the whole demo, and has a rig studio for poses, a tile studio for maps, and a scene studio that puts them together with a timeline, a camera and triggers for your code, for OLEDs and for TFTs.

[`workshop/README.md`](workshop/README.md) has the state of things, open jobs for coders, writers and artists, and the tools for testing.

## What is where

| Folder | |
| --- | --- |
| `overture/` | The demo: layers in C, story and scenes, map, pictures |
| `engine/` | Greys (`grey.c`, `quant.c`), sprites and transitions (`draw.h`), music sync (`sync.c`), and `main.c` |
| `player/` | Start-up code and the sound player, from the tracker |
| `music/` | The song and what packs it, from the tracker |
| `sheets/` | Kouzy's original sheets |
| `studio/` | The TLFS Studio, a page for the whole demo, rigs, maps and scenes |
| `workshop/` | Notes and tools |

## Licence

MIT, see [LICENSE](LICENSE). Credits for the start-up code are in [CREDITS.md](CREDITS.md).

Experimental R4 cache-only player (`MOVIE=1 CACHE_MOVIE=1 ./build.sh`): see [content loader design](docs/content-loader.md). This is a read-only emulator bring-up, not a LittleFS uploader or a supported board-update path.
