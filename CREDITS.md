# Credits

## Start-up code (`player/`)

From [Minespclone](https://github.com/kouzerumatsukite/Minespclone), Copyright (c) 2026 Kouzerumatsukite, and [nosdk8266](https://github.com/cnlohr/nosdk8266), Copyright (c) 2016 CNLohr, both under the MIT License:

> Permission is hereby granted, free of charge, to any person obtaining a copy
> of this software and associated documentation files (the "Software"), to deal
> in the Software without restriction, including without limitation the rights
> to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
> copies of the Software, and to permit persons to whom the Software is
> furnished to do so, subject to the following conditions:
>
> The above copyright notice and this permission notice shall be included in all
> copies or substantial portions of the Software.
>
> THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
> IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
> FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
> AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
> LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
> OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
> SOFTWARE.

## From the ESP32 Macro Tracker

`player/` and `music/` are from the [ESP32 Macro Tracker](https://github.com/kouzerumatsukite/esp32-macro-tracker), Copyright (c) 2026 Kouzerumatsukite, MIT License, taken at commit `0fa5344`. The only change is in `music/song-to-c.mjs`, which packs this one song instead of all of them.

`player/esptb.c` and `player/esptb.h`, the checks of a song file (ESPTB), are from the same repository at commit `5f189b6`, unchanged.

The small font "kouzuNx7" in `player/font.c` is by Kouzerumatsukite, from Minespclone.

## R4 loader (`loader/`)

`loader/littlefs/` is [LittleFS](https://github.com/littlefs-project/littlefs) 2.9.3, unchanged, under the BSD 3-Clause License; its notice is in [loader/littlefs/LICENSE.md](loader/littlefs/LICENSE.md). Copyright (c) 2022, The littlefs authors. Copyright (c) 2017, Arm Limited. All rights reserved.

`loader/tlfs-device.c` adapts the LittleFS mount and reader of the ESP32 Macro Tracker's `esp8266/src/files.c` at commit `5f189b6` (Copyright (c) 2026 Kouzerumatsukite, MIT License, above). The LittleFS place and block size follow Minespclone's `platforms/nosdk8266/shim/FS.h` at commit `7264fb4` (MIT). [loader/README.md](loader/README.md) lists what was changed.

