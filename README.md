# Overture for a Small Fox

The beginning of a game that does not exist yet, for an **ESP8266** and a small **OLED**. Three minutes, sixteen voices of music, one small golden fox who follows a tune into a dark wood.

**[▶ Play it in your browser](https://kouzerumatsukite.github.io/esp-overture-little-fox-project/)**, with the original art, and change anything you like in the Fox studio.

![Stills from the demo](docs/stills.png)

- **Real greys** on an ordinary black and white SSD1306: 8 shades, 33 pictures a second
- A small **tile engine**: the map is a text file, story and scenes are data from its own studio, and the fox finds his own way over the hills
- **Dialogues** with faces, moving letters and speech bubbles, all in time with the orchestra
- **No SDK, no Wi-Fi, no operating system.** Just the bare chip.

Direction by [Kouzy](https://github.com/kouzerumatsukite). Art by ChatGPT. Music, story, scene and code by Claude. The song was made in the [ESP32 Macro Tracker](https://github.com/kouzerumatsukite/esp32-macro-tracker), and the greys come from [Minespclone](https://github.com/kouzerumatsukite/Minespclone).

> **It runs on a real board!** First seen on 28 December 2026, on Kouzy's ESP8266 with a yellow and blue SSD1306. If you try it on yours, please tell us how it looks!

![The demo on Kouzy's breadboard: "This game is so pretty!" and "HELLO...?" on a small yellow and blue OLED](docs/real-board.jpg)

## Try it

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

## Build it

    ./build.sh          # makes build/overture-demo.bin

Needs `xtensa-lx106-elf-gcc`, esptool, node, and python3 with numpy, opencv-python and cairocffi. `GREY_BITS=2|3|4` sets the shades at the start. `GREY_SPI_DIV=10` is the speed of the OLED: if the picture has wrong dots, try 16 or 20. `VOLUME=250` makes it louder, for a small buzzer; the usual is 100.

`PC=1 ./build.sh` makes `build/overture/host` instead, which draws the same pictures into a file.

The build shares identical rows of sprite pixels by default. Use `PACK_ROWS=0 ./build.sh` to compare with the rectangular layout. Run `./workshop/test/compare-art.sh` to check both layouts on the host at 4, 8 and 16 shades. See the [workshop notes](workshop/README.md) for details.

## Change it

![The studio plays the whole demo, with the story beside it](docs/studio-show.png)

No C needed for these, just build again:

- [`overture/world.txt`](overture/world.txt) is the map, a letter for every tile.
- **Story and scenes** are one project of the [Fox studio](studio), [`overture/studio/overture.fox.json`](overture/studio). Open [`studio/index.html`](studio) in a browser: the tab **Show** plays the whole demo with its music, and every change can be seen at once, because the page runs the same C code as the chip. **Full art** shows it with the original drawings, in colour and eight times as big. When you like it, export the whole project and run `./build.sh overture.fox.json`. Times are beats of the song, so the story slows down and rushes with the orchestra.
- **Your own song:** the studio opens `.esptm` files of the [ESP32 Macro Tracker](https://github.com/kouzerumatsukite/esp32-macro-tracker) and starts a new show for them, which builds for the chip in the same way. A scene can bring a song of its own, and a file of macros becomes a box of [sounds](studio#sounds) for the timeline.
- [`overture/art/`](overture/art) has every picture as a PNG with transparency, frames side by side. `FRAMES` in `overture/gen.py` says how many.
- Foxes who trot, run or walk on slopes are built from **parts**: head, tail, scarf, halo and a body for every step (`PARTS` in `gen.py`, and `overture/joints.json` for where they go). Kouzy runs happily and scared on the same legs, and CutieDot borrows his body, tail and halo in her own shades. Every different face has its own picture.

The orchestra: a fox plays the violin, a rabbit the cello, a badger the bass, a deer the horn, an owl the trumpet, a squirrel the harp, a raccoon the drum and a mouse the cymbals. Each of them plays when their voice of the song does. The clarinet is Kouzy, and the flute is a secret until the fifth scene.

## Help with it

Want to animate a fox without any code, or change the demo itself? Open the [Fox studio](https://kouzerumatsukite.github.io/esp-overture-little-fox-project/) in your browser, or [`studio/index.html`](studio) from a copy of this repository. The **Fox studio** plays and edits the whole demo, and has a rig studio for poses, a tile studio for maps, and a scene studio that puts them together with a timeline, a camera and triggers for your code, for OLEDs and for TFTs.

[`workshop/README.md`](workshop/README.md) has the state of things, open jobs for coders, writers and artists, and the tools for testing.

## What is where

| Folder | |
| --- | --- |
| `overture/` | The demo: layers in C, story and scenes, map, pictures |
| `engine/` | Greys (`grey.c`, `quant.c`), sprites and transitions (`draw.h`), music sync (`sync.c`), and `main.c` |
| `player/` | Start-up code and the sound player, from the tracker |
| `music/` | The song and what packs it, from the tracker |
| `sheets/` | Kouzy's original sheets |
| `studio/` | The Fox studio, a page for the whole demo, rigs, maps and scenes |
| `workshop/` | Notes and tools |

## Licence

MIT, see [LICENSE](LICENSE). Credits for the start-up code are in [CREDITS.md](CREDITS.md).
