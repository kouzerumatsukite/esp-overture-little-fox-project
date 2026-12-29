#!/usr/bin/env bash
# Build the demo for the ESP8266: ./build.sh   ->  build/overture-demo.bin, flash it at 0x0
# ./build.sh FILE.tlfs.json takes a project that you exported from the TLFS Studio first.
# PC=1 builds build/overture/host instead: host VIDEO SOUND PLANES. The pictures come from overture/gen.py (python3 with numpy, opencv, cairocffi).
# MOVIE=1 builds the same firmware with the show as one movie package inside (studio/export-movie.mjs, engine/movie.c), instead of as C.
# TFT=ili9341 or TFT=st7735 builds build/overture-demo-ili9341.bin (or -st7735) for a colour TFT instead of the SSD1306; see engine/tft.c.
set -euo pipefail
here="$(cd "$(dirname "$0")" && pwd)"; name=overture; src="$here/player"; engine="$here/engine"; demo="$here/overture"
[ $# -eq 0 ] || cp "$1" "$here/overture/studio/overture.fox.json"
top="${OUT_DIR:-$here/build}"; out="$top/$name"; mkdir -p "$out"
node "$here/music/song-of-show.mjs" "$out"                 # the Overture, or the song that the project brings
mode="${PACK_ROWS:-1}"
[[ "$mode" = 0 || "$mode" = 1 ]] || { echo "PACK_ROWS must be 0 or 1" >&2; exit 2; }
if [[ ! -f "$out/arts.json" || ! -f "$out/art.c" || ! -f "$out/tables.c" || ! -f "$out/movie/art.json" || ! -f "$out/pack-mode" || "$(<"$out/pack-mode")" != "$mode" ]] ||
   [[ -n "$(find "$demo" "$here/build.sh" "$out/beats.json" "$out/song.json" -newer "$out/art.c" ! -name '*.c' ! -name '*.h' ! -name '*.fox.json' ! -name '*.tlfs.json' ! -name 'chip-load.json' -type f -print -quit)" ]]; then
  rm -f "$out/pack-mode"
  PYTHONDONTWRITEBYTECODE=1 python3 "$demo/gen.py" "$out" "$out/song.json"
  echo "$mode" > "$out/pack-mode"
fi
node "$here/studio/build.mjs" "$out"                     # the story and its scenes: overture/studio/overture.fox.json
mapfile -t songs <"$out/songs.list"; bank="$out/bank.json"; grep -q "ROOM [1-9]" "$out/cues.h" || bank=   # a bank that nothing uses stays out
SIDES=1 BANK="$bank" node "$here/music/song-to-c.mjs" "$out" "${songs[@]/#/$out/}"
movie="${MOVIE:-0}"; [[ "$movie" = 0 || "$movie" = 1 ]] || { echo "MOVIE must be 0 or 1" >&2; exit 2; }
if [ "$movie" = 1 ]; then                                # the show as content: one movie, and the player's own tables
  node "$here/studio/export-movie.mjs" "$out" --c "$out/movie_pack.c"
  EMPTY_CATALOG=1 node "$here/music/song-to-c.mjs" "$out/player" >/dev/null
  content=("$out"/{tables,movie_pack}.c "$out/player/songs.c" "$engine/movie.c" "$src/esptb.c")
else content=("$out"/{art,songs,story,studio,cues}.c); fi
# Optional sampling; defaults are the original, nearest-neighbor renderer.
bilinear="${BILINEAR:-0}"; aa="${AA:-0}"; tft_filter="${TFT_FILTER:-0}"
[[ "$bilinear" = 0 || "$bilinear" = 1 ]] && [[ "$aa" = 0 || "$aa" = 2 ]] && [[ "$tft_filter" = 0 || "$tft_filter" = 1 ]] || {
  echo "BILINEAR=0|1 AA=0|2 TFT_FILTER=0|1" >&2; exit 2;
}
filters=(-DBILINEAR="$bilinear" -DAA="$aa" -DTFT_FILTER="$tft_filter")
if [ "${PC:-0}" = 1 ]; then
  gcc -O2 -g -Wall -Wextra "${filters[@]}" ${SANITIZE:+-fsanitize=address,undefined} -I"$demo" -I"$engine" -I"$src" -I"$out" -DMOVIE="$movie" -o "$out/host" "$engine"/{host,sync,quant,sounds,show}.c -I"$here/studio/code" "$demo/scenes.c" "${content[@]}" "$src"/{player,font}.c
  exit
fi
cc="${XTENSA_CC:-xtensa-lx106-elf-gcc}"
screen=(-DOLED=1); panel=("$src"/{oled,oled_port}.c); looks=("$engine"/{quant,grey}.c); bin="$top/$name-demo.bin"
case "${TFT:-}" in
  "") ;;
  ili9341|st7735) n=1; [ "$TFT" = st7735 ] && n=2; screen=(-DTFT="$n"); panel=(); looks=("$engine/tft.c"); bin="$top/$name-demo-$TFT.bin"
    for k in TFT_SPI_DIV TFT_SCALE TFT_FLIP TFT_RGB TFT_INVERT TFT_X_OFF TFT_Y_OFF TFT_DC TFT_RST TFT_LOOK TFT_W TFT_H TFT_MADCTL; do
      [ -z "${!k:-}" ] || screen+=(-D"$k=${!k}"); done ;;
  *) echo "TFT must be ili9341 or st7735" >&2; exit 2 ;;
esac
flags=(-O2 -std=gnu11 -Wall -Wextra -mlongcalls -mtext-section-literals -ffreestanding -fno-builtin -fno-tree-loop-distribute-patterns
  -ffunction-sections -fdata-sections -I"$demo" -I"$engine" -I"$src" -I"$out" -I"$here/studio/code"
  -DMOVIE="$movie" -DTRACKER_SCRATCH_START=0 -DQUAD=0 -DSTEREO=0 -DOUTPUT_DAC=0 -DPDM_TABLE=1 -DVOLUME="${VOLUME:-250}" -DFLASH_MHZ="${FLASH_MHZ:-80}" "${filters[@]}" "${screen[@]}" ${FRAME_PROFILE:+-DFRAME_PROFILE} ${GREY_SPI_DIV:+-DGREY_SPI_DIV="$GREY_SPI_DIV"} ${GREY_PLANE_US:+-DGREY_PLANE_US="$GREY_PLANE_US"} ${GREY_BITS:+-DGREY_BITS="$GREY_BITS"})
objects=()
for f in "$src"/{boot,audio,encode}.c ${panel[@]+"${panel[@]}"} "$src"/{font,player}.c "$engine"/{main,sync}.c "${looks[@]}" "$engine"/{sounds,show}.c "$demo/scenes.c" "${content[@]}"; do
  o="$out/$(basename "$f" .c).o"; "$cc" "${flags[@]}" -c "$f" -o "$o"; objects+=("$o"); done
# The player's memory map, and the instruction RAM that is left over for whole words.
sed 's/^  \.irom0\.text/  .spare (NOLOAD) : ALIGN(4) { *(.spare) } >iram : bss\n&/; s/\*(\.irom\.text\.data)/*(.irom.text.data .irom.text.data.*)/' "$src/player.ld" > "$out/demo.ld"
"$cc" -nostdlib -mlongcalls -Wl,--gc-sections -Wl,-Map="$out/demo.map" -T "$src/rom_addresses.ld" -T "$out/demo.ld" "${objects[@]}" -lgcc -o "$out/demo.elf"
esptool=esptool; command -v esptool >/dev/null || esptool=esptool.py
if [[ "$("$esptool" version 2>/dev/null)" =~ v?5\.[0-9] ]]; then image=(--flash-mode dio --flash-freq 40m --flash-size 4MB)
else image=(--flash_mode dio --flash_freq 40m --flash_size 4MB); fi
"$esptool" --chip esp8266 elf2image "${image[@]}" -o "$out/demo-" "$out/demo.elf" >/dev/null
node -e '
const fs = require("fs"), [a, b, out] = process.argv.slice(1), image = Buffer.alloc(0x10000 + fs.statSync(b).size, 255);
fs.readFileSync(a).copy(image); fs.readFileSync(b).copy(image, 0x10000); fs.writeFileSync(out, image);
console.log("\n" + out + "  " + (image.length / 1024).toFixed(0) + " KB, flash it at 0x0");' "$out/demo-0x00000.bin" "$out/demo-0x10000.bin" "$bin"
"${cc%gcc}size" -A "$out/demo.elf" | awk '/^\.(text|spare|irom0|data|bss)/ {printf "  %-12s %7d B\n", $1, $2}'
