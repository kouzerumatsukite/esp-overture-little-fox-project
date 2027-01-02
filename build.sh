#!/usr/bin/env bash
# Build the demo for the ESP8266: ./build.sh   ->  build/overture-demo.bin, flash it at 0x0
# ./build.sh FILE.tlfs.json takes a project that you exported from the TLFS Studio first.
# PC=1 builds build/overture/host instead: host VIDEO SOUND PLANES. The pictures come from overture/gen.py (python3 with numpy, opencv, cairocffi).
# MOVIE=1 builds the same firmware with the show as one movie package inside (studio/export-movie.mjs, engine/movie.c), instead of as C.
# MOVIE=1 CACHE_MOVIE=1 builds an experimental read-only TLFS player without the embedded movie.
# TFT=ili9341 or TFT=st7735 builds build/overture-demo-ili9341.bin (or -st7735) for a colour TFT instead of the SSD1306; see engine/tft.c.
set -euo pipefail
here="$(cd "$(dirname "$0")" && pwd)"; name=overture; src="$here/player"; engine="$here/engine"; demo="$here/overture"
export ST_RGBA="${ST_RGBA:-0}"
if [[ $ST_RGBA != 0 && ( $ST_RGBA != 1 || ${TFT:-} != st7735 || ${PC:-0} != 0 ) ]]; then
  echo "ST_RGBA=1 needs a compiled ST7735 build" >&2; exit 2
fi
default_palette=0
if [[ ${COLOR_ART:-0} = 1 && ${TFT:-} = st7735 && $ST_RGBA = 0 && ${PC:-0} != 1 ]]; then
  default_palette=3
fi
export ST_PALETTE="${ST_PALETTE:-$default_palette}"
if [[ $ST_PALETTE != 0 && ( $ST_PALETTE != [123] || $ST_RGBA != 0 || ( ${TFT:-} != st7735 && ! ( $ST_PALETTE = 3 && ( ${PC:-0} = 1 || ( ${TFT:-} = ili9341 && ${MOVIE:-0} = 1 && ${ILI_DOUBLE:-1} = 0 ) ) ) ) ) ]]; then
  echo "ST_PALETTE=1, 2 or 3 needs a compiled ST7735 build without ST_RGBA (or ST_PALETTE=3 with PC=1, or with MOVIE=1 TFT=ili9341 ILI_DOUBLE=0)" >&2; exit 2
fi
export COLOR_ART="${COLOR_ART:-$((ST_RGBA || ST_PALETTE))}"
if [[ $ST_PALETTE != 0 && $COLOR_ART != 1 ]]; then echo "ST_PALETTE requires COLOR_ART=1" >&2; exit 2; fi
if [[ $ST_RGBA = 1 && $COLOR_ART != 1 ]]; then echo "ST_RGBA requires COLOR_ART=1" >&2; exit 2; fi
[[ "$COLOR_ART" = 0 || "$COLOR_ART" = 1 ]] || { echo "COLOR_ART must be 0 or 1" >&2; exit 2; }
if [ "$COLOR_ART" = 1 ]; then
  [[ "${MOVIE:-0}" = 0 || $ST_PALETTE = 3 ]] || { echo "A movie in colour needs TFT=st7735, ST_PALETTE=3 with PC=1, or TFT=ili9341 ILI_DOUBLE=0 ST_PALETTE=3" >&2; exit 2; }
  [[ "${PC:-0}" = 1 || "${TFT:-}" = st7735 || "${TFT:-}" = ili9341 ]] || { echo "COLOR_ART=1 needs PC=1 or a TFT" >&2; exit 2; }
  export TFT_COLOR=1
fi
serial=0
export DOUBLE_ART=0
if [[ $COLOR_ART = 1 && ${PC:-0} != 1 ]]; then
  serial=1
  if [[ ${TFT:-} = ili9341 ]]; then export DOUBLE_ART="${ILI_DOUBLE:-1}"; fi
fi
if [[ $DOUBLE_ART != 0 && ( $DOUBLE_ART != 1 || $serial != 1 || ${TFT:-} != ili9341 || ${TFT_SCALE:-2} != 2 ) ]]; then
  echo "Double artwork requires a compiled color ILI9341 at scale 2" >&2; exit 2
fi
extended="${ILI_EXTENDED:-0}"
[[ "$extended" = 0 || "$extended" = 1 ]] || { echo "ILI_EXTENDED must be 0 or 1" >&2; exit 2; }
stage="${ILI_STAGE:-0}"
interlace="${INTERLACE:-0}"
[[ "$stage" = 0 || ( "$stage" = 1 && "$extended" = 0 ) ]] || { echo "ILI_STAGE=1 excludes extended mode" >&2; exit 2; }
[[ "$interlace" = 0 || ( "$interlace" = 1 && "$stage" = 1 ) ]] || { echo "INTERLACE=1 requires ILI_STAGE=1" >&2; exit 2; }
fullscreen="${ILI_FULLSCREEN:-$((extended || stage))}"
[[ "$stage" = 0 || "$fullscreen" = 1 ]] || { echo "ILI_STAGE requires native strips" >&2; exit 2; }
[[ "$extended" = 0 || "$fullscreen" = 1 ]] || { echo "ILI_EXTENDED requires full-panel native strips" >&2; exit 2; }
export ILI_FULLSCREEN="$fullscreen"
[[ "$fullscreen" = 0 || ( "$fullscreen" = 1 && "$DOUBLE_ART" = 1 ) ]] || { echo "ILI_FULLSCREEN=1 requires the compiled color ILI9341" >&2; exit 2; }
export ART_PALETTE="$ST_PALETTE"
if [[ $DOUBLE_ART = 1 ]]; then export ART_PALETTE=3; fi
cache="${CACHE_MOVIE:-0}"
fs_movie="${FS_MOVIE:-0}"
[[ "$fs_movie" = 0 || "$fs_movie" = 1 ]] || { echo "FS_MOVIE must be 0 or 1" >&2; exit 2; }
movie_copy="${MOVIE_COPY:-0}"                              # the player copies a new movie from LittleFS into its cache
[[ "$movie_copy" = 0 || ( "$movie_copy" = 1 && "$fs_movie" = 1 ) ]] || { echo "MOVIE_COPY=1 needs FS_MOVIE=1" >&2; exit 2; }
if [ "$fs_movie" = 1 ] && [ "$cache" != 1 ]; then echo "FS_MOVIE=1 needs CACHE_MOVIE=1" >&2; exit 2; fi
[[ "$cache" = 0 || "$cache" = 1 ]] || { echo "CACHE_MOVIE must be 0 or 1" >&2; exit 2; }
if [ "$cache" = 1 ]; then
  [[ "${MOVIE:-0}" = 1 && "${PC:-0}" != 1 ]] || { echo "CACHE_MOVIE=1 needs MOVIE=1 and a chip build" >&2; exit 2; }
fi
if [[ -n "${TLFS_PREPARED_CONTENT:-}" && $# != 0 ]]; then echo "Prepared content cannot be used with a custom project" >&2; exit 2; fi
[ $# -eq 0 ] || cp "$1" "$here/overture/studio/overture.fox.json"
top="${OUT_DIR:-$here/build}"; if [ "$COLOR_ART" = 1 ]; then top="$top/color"; fi
if [[ $DOUBLE_ART = 1 ]]; then top="${OUT_DIR:-$here/build}/double"; fi
if [[ $fullscreen = 1 ]]; then top="${OUT_DIR:-$here/build}/fullscreen"; fi
if [[ $stage = 1 ]]; then top="${OUT_DIR:-$here/build}/stage"; fi
if [[ $interlace = 1 ]]; then top="${OUT_DIR:-$here/build}/stage-interlace"; fi
if [[ $extended = 1 ]]; then top="${OUT_DIR:-$here/build}/extended"; fi
if [[ $ST_RGBA = 1 ]]; then top="${OUT_DIR:-$here/build}/rgba"; fi
if [[ $ST_PALETTE = 1 ]]; then top="${OUT_DIR:-$here/build}/palette"; fi
if [[ $ST_PALETTE = 2 ]]; then top="${OUT_DIR:-$here/build}/palette-a2"; fi
if [[ $ST_PALETTE = 3 ]]; then top="${OUT_DIR:-$here/build}/palette-rgba"; fi
out="$top/$name"; mkdir -p "$out"
mode="${PACK_ROWS:-1}"
[[ "$mode" = 0 || "$mode" = 1 ]] || { echo "PACK_ROWS must be 0 or 1" >&2; exit 2; }
movie="${MOVIE:-0}"; [[ "$movie" = 0 || "$movie" = 1 ]] || { echo "MOVIE must be 0 or 1" >&2; exit 2; }
prepared="${TLFS_PREPARED_CONTENT:-}"
if [[ -n "$prepared" ]]; then
  [[ $# = 0 && "$COLOR_ART" = 0 && "$mode" = 1 && "${PC:-0}" = 0 ]] || {
    echo "TLFS_PREPARED_CONTENT requires default monochrome packed-row firmware" >&2; exit 2;
  }
  python3 "$here/workshop/ci/content-bundle.py" restore "$prepared" "$out"
else
  node "$here/music/song-of-show.mjs" "$out"                 # the Overture, or the song that the project brings
  if [[ ! -f "$out/arts.json" || ! -f "$out/art.c" || ! -f "$out/tables.c" || ! -f "$out/movie/art.json" || ! -f "$out/pack-mode" || "$(<"$out/pack-mode")" != "$mode" ]] ||
     [[ -n "$(find "$demo" "$here/studio/full" "$here/build.sh" "$out/beats.json" "$out/song.json" -newer "$out/art.c" ! -name '*.c' ! -name '*.h' ! -name '*.fox.json' ! -name '*.tlfs.json' ! -name 'chip-load.json' -type f -print -quit)" ]]; then
    rm -f "$out/pack-mode"
    PYTHONDONTWRITEBYTECODE=1 python3 "$demo/gen.py" "$out" "$out/song.json"
    echo "$mode" > "$out/pack-mode"
  fi
  node "$here/studio/build.mjs" "$out"                     # the story and its scenes: overture/studio/overture.fox.json
  mapfile -t songs <"$out/songs.list"; bank="$out/bank.json"; grep -q "ROOM [1-9]" "$out/cues.h" || bank=   # a bank that nothing uses stays out
  SIDES=1 BANK="$bank" node "$here/music/song-to-c.mjs" "$out" "${songs[@]/#/$out/}"
fi
if [ "$movie" = 1 ]; then                                # the show as content: one movie, and the player's own tables
  if [[ -z "$prepared" ]]; then EMPTY_CATALOG=1 node "$here/music/song-to-c.mjs" "$out/player" >/dev/null; fi
  content=("$out/tables.c" "$out/player/songs.c" "$engine/movie.c" "$src/esptb.c")
  if [ "$cache" = 1 ]; then
    if [[ -z "$prepared" ]]; then node "$here/studio/export-movie.mjs" "$out" --any-size; fi   # beside the player, which carries no movie
    content+=("$engine"/{tlfs-source,tlfs-cache,tlfs-boot}.c)
    if [ "$fs_movie" = 1 ]; then content+=("$here"/loader/tlfs-device.c "$here"/loader/littlefs/{lfs,lfs_util}.c); fi
    if [ "$movie_copy" = 1 ]; then content+=("$here"/loader/stage-model.c); fi
  else
    if [[ -z "$prepared" ]]; then node "$here/studio/export-movie.mjs" "$out" --c "$out/movie_pack.c" $([ "${PC:-0}" != 1 ] || echo --any-size); fi
    content=("$out"/{tables,movie_pack}.c "$out/player/songs.c" "$engine/movie.c" "$src/esptb.c")
  fi
else content=("$out"/{art,songs,story,studio,cues}.c); fi
# Optional sampling; defaults are the original, nearest-neighbor renderer.
bilinear="${BILINEAR:-0}"; aa="${AA:-0}"; tft_filter="${TFT_FILTER:-0}"
[[ "$bilinear" = 0 || "$bilinear" = 1 ]] && [[ "$aa" = 0 || "$aa" = 2 ]] && [[ "$tft_filter" = 0 || "$tft_filter" = 1 ]] || {
  echo "BILINEAR=0|1 AA=0|2 TFT_FILTER=0|1" >&2; exit 2;
}
[[ "${ST_FULLSCREEN:-0}" =~ ^[01]$ && "${ST_INTERLACE:-0}" =~ ^[01]$ ]] || { echo "ST_FULLSCREEN and ST_INTERLACE must be 0 or 1" >&2; exit 2; }
[[ "${MOVIE_FIELDS:-1}" =~ ^[01]$ ]] || { echo "MOVIE_FIELDS must be 0 or 1" >&2; exit 2; }
[[ "${ILI_INTERLACE:-0}" =~ ^[01]$ ]] || { echo "ILI_INTERLACE must be 0 or 1" >&2; exit 2; }
[[ "${ST_CLASSIC:-0}" =~ ^[01]$ ]] || { echo "ST_CLASSIC must be 0 or 1" >&2; exit 2; }
[[ "${ST_BATCH_STRIPS:-1}" =~ ^[01]$ && "${ST_FAST_SPANS:-1}" =~ ^[01]$ ]] || { echo "ST_BATCH_STRIPS and ST_FAST_SPANS must be 0 or 1" >&2; exit 2; }
[[ "${ST_WORD_SPANS:-2}" =~ ^[0123]$ ]] || { echo "ST_WORD_SPANS must be 0, 1, 2, or 3" >&2; exit 2; }
legacy_fields="${ILI_LEGACY_FIELDS:-0}"
if [[ "${ILI_INTERLACE:-0}" = 1 ]]; then legacy_fields=1; fi
[[ "$legacy_fields" =~ ^[01]$ ]] || { echo "ILI_LEGACY_FIELDS must be 0 or 1" >&2; exit 2; }
[[ "$legacy_fields" = 0 || ( "$stage" = 0 && "$extended" = 0 ) ]] || { echo "Legacy ILI field renderer excludes stage and extended canvas" >&2; exit 2; }
ili_spans="${ILI_FAST_SPANS:-1}"; ili_batch="${ILI_BATCH_STRIPS:-1}"; ili_pair="${ILI_PAIR_SPANS:-1}"; ili_wrap="${ILI_WRAP_SPANS:-1}"
[[ "$ili_pair" =~ ^[01234]$ && "$ili_wrap" =~ ^[01]$ ]] || { echo "ILI_PAIR_SPANS must be 0, 1, 2, 3, or 4; ILI_WRAP_SPANS 0 or 1" >&2; exit 2; }
[[ "$ili_spans" = 0 || "$ili_spans" = 1 ]] && [[ "$ili_batch" = 0 || "$ili_batch" = 1 ]] || {
  echo "ILI_FAST_SPANS and ILI_BATCH_STRIPS must be 0 or 1" >&2; exit 2;
}
art_cache="${ART_CACHE_BYTES:-$((stage ? 256 : 128))}"
[[ "$art_cache" = 128 || "$art_cache" = 256 || "$art_cache" = 512 ]] || { echo "ART_CACHE_BYTES must be 128, 256 or 512" >&2; exit 2; }
[[ "$stage" = 1 || "$art_cache" = 128 ]] || { echo "Expanded artwork cache requires ILI_STAGE=1" >&2; exit 2; }
[[ "$art_cache" = 128 || "${ART_BATCH_READ:-1}" = 1 ]] || { echo "Expanded IRAM cache requires batched reads" >&2; exit 2; }
hot_audio="${HOT_AUDIO_POLL:-$((stage && art_cache==256))}"
[[ "${BAYER_RAM:-1}" =~ ^[01]$ && "${PDM_HOT_CACHE:-0}" =~ ^[01]$ && "$hot_audio" =~ ^[012]$ ]] || {
  echo "BAYER_RAM/PDM_HOT_CACHE must be 0 or 1; HOT_AUDIO_POLL must be 0, 1 or 2" >&2; exit 2;
}
[[ "$art_cache" != 512 || "$hot_audio" = 0 ]] || { echo "512-byte stage lines leave insufficient IRAM for HOT_AUDIO_POLL" >&2; exit 2; }
filters=(-DMOVIE_FIELDS="${MOVIE_FIELDS:-1}" -DILI_LEGACY_FIELDS="$legacy_fields" -DST_WORD_SPANS="${ST_WORD_SPANS:-2}" -DST_BATCH_STRIPS="${ST_BATCH_STRIPS:-1}" -DST_FAST_SPANS="${ST_FAST_SPANS:-1}" -DST_CLASSIC="${ST_CLASSIC:-0}" -DILI_INTERLACE="${ILI_INTERLACE:-0}" -DST_FULLSCREEN="${ST_FULLSCREEN:-0}" -DST_INTERLACE="${ST_INTERLACE:-0}" -DST_VIEW_X="${ST_VIEW_X:-34}" -DHOT_AUDIO_POLL="$hot_audio" -DART_CACHE_BYTES="$art_cache" -DART_BATCH_READ="${ART_BATCH_READ:-1}" -DBAYER_RAM="${BAYER_RAM:-1}" -DPDM_HOT_CACHE="${PDM_HOT_CACHE:-0}" -DILI_FAST_SPANS="$ili_spans" -DILI_PAIR_SPANS="$ili_pair" -DILI_WRAP_SPANS="$ili_wrap" -DILI_BATCH_STRIPS="$ili_batch" -DILI_STAGE="$stage" -DINTERLACE="$interlace" -DILI_EXTENDED="$extended" -DILI_FULLSCREEN="$fullscreen" -DILI_VIEW_X="${ILI_VIEW_X:-32}" -DST_PALETTE="$ART_PALETTE" -DST_RGBA="$ST_RGBA" -DSERIAL_CONTROL="$serial" -DDOUBLE_ART="$DOUBLE_ART" -DBILINEAR="$bilinear" -DAA="$aa" -DTFT_FILTER="$tft_filter" -DCOLOR_ART="$COLOR_ART")
if [ "${PC:-0}" = 1 ]; then
  gcc -O2 -g -Wall -Wextra "${filters[@]}" ${SANITIZE:+-fsanitize=address,undefined} -I"$demo" -I"$engine" -I"$src" -I"$out" -DMOVIE="$movie" -DMOVIE_TRACK -o "$out/host" "$engine"/{host,sync,quant,sounds,show}.c -I"$here/studio/code" "$demo/scenes.c" "${content[@]}" "$src"/{player,font}.c
  exit
fi
cc="${XTENSA_CC:-xtensa-lx106-elf-gcc}"
screen=(-DOLED=1); panel=("$src"/{oled,oled_port}.c); looks=("$engine"/{quant,grey}.c); bin="$top/$name-demo.bin"
case "${TFT:-}" in
  "") ;;
  ili9341|st7735) n=1; [ "$TFT" = st7735 ] && n=2; screen=(-DTFT="$n"); panel=(); looks=("$engine/tft.c"); bin="$top/$name-demo-$TFT.bin"
    for k in TFT_SPI_DIV TFT_SCALE TFT_FLIP TFT_RGB TFT_INVERT TFT_X_OFF TFT_Y_OFF TFT_DC TFT_RST TFT_LOOK TFT_W TFT_H TFT_MADCTL TFT_COLOR TFT_NATIVE TFT_MONITOR; do
      [ -z "${!k:-}" ] || screen+=(-D"$k=${!k}"); done ;;
  *) echo "TFT must be ili9341 or st7735" >&2; exit 2 ;;
esac
if [ "$cache" = 1 ]; then
  bin="$top/tlfs-player${TFT:+-$TFT}.bin"
  if [ "$fs_movie" = 1 ]; then bin="$top/tlfs-fs-player${TFT:+-$TFT}.bin"; fi
  if [ "$movie_copy" = 1 ]; then bin="$top/fox-player-${TFT:-ssd1306}.bin"; fi
  # Single candidate boundary comes from the layout header, not the movie.
  cache_end=$(awk '$2=="TLFS_LAYOUT_FW_END"{sub(/u$/,"",$3); print $3}' "$engine/tlfs-layout.h")
  [[ "$cache_end" =~ ^0x[0-9a-fA-F]+$ ]] || exit 2
fi
flags=(-O2 -std=gnu11 -Wall -Wextra -mlongcalls -mtext-section-literals -ffreestanding -fno-builtin -fno-tree-loop-distribute-patterns
  -ffunction-sections -fdata-sections -I"$demo" -I"$engine" -I"$src" -I"$out" -I"$here/studio/code"
  -DMOVIE="$movie" -DCACHE_MOVIE="$cache" -DFS_MOVIE="$fs_movie" -DMOVIE_COPY="$movie_copy" -DTRACKER_SCRATCH_START=0 -DQUAD=0 -DSTEREO=0 -DOUTPUT_DAC=0 -DPDM_TABLE=1 -DVOLUME="${VOLUME:-250}" ${AUDIO_BUFFERS:+-DBUFFERS="${AUDIO_BUFFERS}u"} -DFLASH_MHZ="${FLASH_MHZ:-80}" "${filters[@]}" "${screen[@]}" ${FRAME_PROFILE:+-DFRAME_PROFILE} ${GREY_SPI_DIV:+-DGREY_SPI_DIV="$GREY_SPI_DIV"} ${GREY_PLANE_US:+-DGREY_PLANE_US="$GREY_PLANE_US"} ${GREY_BITS:+-DGREY_BITS="$GREY_BITS"})
if [ "$fs_movie" = 1 ]; then
  [ "$movie_copy" = 0 ] || flags+=(-DTLFS_DEVICE_PATH='"/show"')     # one folder, one show
  flags+=(-I"$here/loader" -DLFS_READONLY -DLFS_NO_MALLOC -DLFS_NO_DEBUG -DLFS_NO_WARN -DLFS_NO_ERROR -DLFS_NO_ASSERT)
fi
objects=()
for f in "$src"/{boot,audio,encode}.c ${panel[@]+"${panel[@]}"} "$src"/{font,player}.c "$engine"/{main,sync}.c "${looks[@]}" "$engine"/{sounds,show}.c "$demo/scenes.c" "${content[@]}"; do
  o="$out/$(basename "$f" .c).o"
  extra=()
  case "$f" in "$here"/loader/*|"$engine"/tlfs-*|"$src"/esptb.c) extra=(-Os);; esac
  "$cc" "${flags[@]}" "${extra[@]}" -c "$f" -o "$o"; objects+=("$o"); done
# The player's memory map, and the instruction RAM that is left over for whole words.
sed 's/^  \.irom0\.text/  .spare (NOLOAD) : ALIGN(4) { *(.spare) } >iram : bss\n&/; s/\*(\.irom\.text\.data)/*(.irom.text.data .irom.text.data.*)/' "$src/player.ld" > "$out/demo.ld"
if [ "$cache" = 1 ]; then
  # Flash code starts at physical 0x10000. Limit its linker region.
  flash_len=$(printf '0x%x' "$((cache_end-0x10000))")
  sed -i "s/len = 0xF0000/len = $flash_len/" "$out/demo.ld"
  grep -q "len = $flash_len " "$out/demo.ld"
fi
"$cc" -nostdlib -mlongcalls -Wl,--gc-sections -Wl,-Map="$out/demo.map" -T "$src/rom_addresses.ld" -T "$out/demo.ld" "${objects[@]}" -lgcc -o "$out/demo.elf"
esptool=esptool; command -v esptool >/dev/null || esptool=esptool.py
if [[ "$("$esptool" version 2>/dev/null)" =~ v?5\.[0-9] ]]; then image=(--flash-mode dio --flash-freq 40m --flash-size 4MB)
else image=(--flash_mode dio --flash_freq 40m --flash_size 4MB); fi
"$esptool" --chip esp8266 elf2image "${image[@]}" -o "$out/demo-" "$out/demo.elf" >/dev/null
if [ "$cache" = 1 ]; then
  # Check complete elf2image segments too; linker bounds alone aren't enough.
  first=$(wc -c < "$out/demo-0x00000.bin")
  last=$(wc -c < "$out/demo-0x10000.bin")
  (( first <= 0x10000 && 0x10000+last <= cache_end )) || { echo "TLFS player exceeds candidate firmware reservation" >&2; exit 1; }
fi
node -e '
const fs = require("fs"), [a, b, out] = process.argv.slice(1), image = Buffer.alloc(0x10000 + fs.statSync(b).size, 255);
fs.readFileSync(a).copy(image); fs.readFileSync(b).copy(image, 0x10000); fs.writeFileSync(out, image);
console.log("\n" + out + "  " + (image.length / 1024).toFixed(0) + " KB" + (process.env.CACHE_MOVIE === "1" ? ", experimental, tried in the emulator only" : ", flash it at 0x0"));' "$out/demo-0x00000.bin" "$out/demo-0x10000.bin" "$bin"
if [[ $DOUBLE_ART = 1 || $ST_RGBA = 1 ]]; then
  bank="$out/double.bin"
  if [[ $ST_RGBA = 1 ]]; then bank="$out/rgba.bin"; fi
  PYTHONPATH="$demo${PYTHONPATH:+:$PYTHONPATH}" python3 - "$bin" "$bank" <<'PYCODE'
import sys
from pathlib import Path
image, bank = map(Path,sys.argv[1:])
if bank.name == 'double.bin':
    from double_art import BASE as base
elif bank.name == 'rgba.bin':
    from rgba_art import BASE
    base = BASE
if image.stat().st_size > base or base + bank.stat().st_size > 0x3f8000:
    raise SystemExit("External artwork flash regions overlap")
image.write_bytes(image.read_bytes().ljust(base,b'\xff') + bank.read_bytes())
print("Image with artwork:", image.stat().st_size, "bytes")
PYCODE
fi
"${cc%gcc}size" -A "$out/demo.elf" | awk '/^\.(text|spare|irom0|data|bss)/ {printf "  %-12s %7d B\n", $1, $2}'
