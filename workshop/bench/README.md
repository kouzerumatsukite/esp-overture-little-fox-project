# A race of picture formats

`art-codecs.py ESP8266EMU SHOW.json [DOUBLE.json]` draws the same pictures of a show in ten formats, one emulated ESP8266 for each, and counts cycles for a dot: straight, mirrored, upside down, smaller, bigger, and turned by 10, 45 and 90 degrees. Each twice: with nothing at hand, and again like the next frame. All of them must see the same dots, or it stops.

What it says about Peek! (January 2027, emulator only, one look for a dot):

- Small pieces packed as LZ4 blocks are as fast as raw dots: the time for unpacking comes back, as less has to come from the flash.
- Long strips fall apart when a picture is turned that is bigger than the 24 KB of room: every dot needs another strip. Squares of 32 x 32 do not.
- Tiles with few colors need no memory, but are slower and bigger.
