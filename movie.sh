#!/usr/bin/env bash
# Makes a movie folder for the chip from a project of the TLFS Studio:
#
#   ./movie.sh studio/projects/peek.tlfs.json          ->  build/movies/peek/show/          the movie, one file for each part of it
#                                                          build/movies/peek/littlefs.bin   the same folder as a LittleFS image, for 0x200000
#                                                          build/movies/peek/peek.tlfsmovie the same in one file
#   ./movie.sh --player                                ->  build/movies/fox-player-st7735.bin, the player without a show, for 0x0
#
# In colour for the ST7735; TFT=ili9341 ./movie.sh --player makes the player for the bigger ILI9341, which takes the same folder.
# DOUBLE=1 TFT=ili9341 ./movie.sh PROJECT makes PROJECT-double, with twice as many dots each way: 256 x 96 on the ILI9341, interlaced (MOVIE_FIELDS=0 ... --player: not).
# TFT= ./movie.sh ... makes it in greys for the SSD1306; its player shows 16 of them (GREY_BITS=3: 8, with more pictures a second). The movie has only the pictures that the show uses:
# the PC plays all of it once, sees which ones that are, and then checks that the small movie looks and sounds the same as the whole one.
# Needs what ./build.sh needs for PC=1. Only --player needs the compiler for the ESP8266. Your project file is only read.
set -euo pipefail
here="$(cd "$(dirname "$0")" && pwd)"; movies="${MOVIES_DIR:-$here/build/movies}"; screen="${TFT-st7735}"
# The players in colour smooth their pictures (AA=0 ./movie.sh --player: not). The show is packed the same way for all of them.
squares=--squares; [ "${SQUARES:-1}" = 1 ] || squares=            # SQUARES=0: for a player that does not know them yet
case "$screen" in st7735) look=(COLOR_ART=1 ST_PALETTE=3); chip=(AUDIO_BUFFERS=7 COLOR_ART=1 TFT=st7735 AA="${AA-2}"); sub=/palette-rgba;;
  ili9341) look=(COLOR_ART=1 ST_PALETTE=3); chip=(AUDIO_BUFFERS=7 COLOR_ART=1 ST_PALETTE=3 TFT=ili9341 ILI_DOUBLE=0 AA="${AA-2}"); sub=/palette-rgba;; "") look=(COLOR_ART=0 ST_PALETTE=0); chip=(TFT= GREY_BITS="${GREY_BITS:-4}"); sub=; squares=;;
  *) echo "movie.sh: TFT is st7735 or ili9341, or empty for the SSD1306" >&2; exit 2;; esac
[ $# = 1 ] || { sed -n '2,9p' "$0" | cut -c3- >&2; exit 2; }
work="$movies/.work${sub:-/grey}"; mkdir -p "$work"
# ./build.sh takes a project by putting it into overture/studio, and the Studio's copy of the show follows; both come back whatever happens.
mine=(overture/studio/overture.fox.json studio/overture-project.js); kept="$work/kept"
if [ "$1" = --player ]; then
  env "${chip[@]}" MOVIE=1 CACHE_MOVIE=1 FS_MOVIE=1 MOVIE_COPY=1 PC=0 OUT_DIR="$work/player" "$here/build.sh" >"$work/player.log" 2>&1 || { tail -20 "$work/player.log" >&2; exit 1; }
  cp "$work/player$sub/fox-player-${screen:-ssd1306}.bin" "$movies/"; echo "$movies/fox-player-${screen:-ssd1306}.bin  $(($(wc -c <"$movies/fox-player-${screen:-ssd1306}.bin") / 1024)) KB, flash it at 0x0"; exit
fi
[ -f "$1" ] || { echo "movie.sh: there is no $1" >&2; exit 1; }
name="$(basename "$1")"; name="${name%.json}"; name="${name%.tlfs}"; name="${name%.fox}"; name="$(printf %s "$name" | tr -c 'A-Za-z0-9._-' -)"
[ "${DOUBLE:-0}" != 1 ] || name="$name-double"
to="$movies/$name"; mkdir -p "$to"
mkdir -p "$kept"; for f in "${mine[@]}"; do cp -p "$here/$f" "$kept/"; done
trap 'for f in "${mine[@]}"; do cp -p "$kept/$(basename "$f")" "$here/$f"; done' EXIT
project="$work/project.json"; cp "$1" "$project"
# DOUBLE=1: pictures with two dots for each dot of a scene, for 256 x 96 on the ILI9341. What is borrowed from the Overture comes from its big sheets.
if [ "${DOUBLE:-0}" = 1 ]; then python3 "$here/studio/own-art.py" "$1" "$project"; export FINE=2; else unset DOUBLE; fi
env "${look[@]}" TFT= PC=1 MOVIE=1 OUT_DIR="$work/pc" "$here/build.sh" "$project" >"$work/pc.log" 2>&1 || { tail -20 "$work/pc.log" >&2; exit 1; }
out="$work/pc$sub/overture"; host="$out/host"
played() { "$host" "$@" >(sha256sum >"$work/picture.sum") >(sha256sum >"$work/sound.sum") 0; wait; sleep .2; cat "$work/picture.sum" "$work/sound.sum"; }
whole="$(played --roles "$work/roles" --dots "$work/dots")"
packed() { node "$here/studio/export-movie.mjs" "$out" --roles "$work/roles" --dots "$work/dots" $squares $([ ! -s "$work/keep" ] || echo --keep "$work/keep") $([ ! -s "$work/plain" ] || echo --plain "$work/plain") --out "$to/$name.tlfsmovie" >/dev/null; }
rm -f "$work/keep" "$work/plain"; packed
# In colour the pictures are packed in squares, and the chip has room for 22 unpacked ones. Those that are drawn all the time would be unpacked again and
# again: 20 KB at a time, they stay as they are, until two squares or less are unpacked for a picture of the show (KEEP: another number). SQUEEZE=1: not, for the smallest movie.
if [ -n "$squares" ] && [ "${SQUEEZE:-0}" != 1 ]; then for _ in 1 2 3 4 5 6 7 8; do
  many="$(FAR_REPORT=1 "$host" --movie "$to/$name.tlfsmovie" --unpacks "$work/unpacks" /dev/null /dev/null 0 2>&1 | sed -n 's/^squares: \([0-9]*\).*/\1/p')"
  [ "${many:-0}" -gt "${KEEP:-2}" ] || break
  cp "$work/keep" "$work/kept-before" 2>/dev/null || : >"$work/kept-before"
  node "$here/studio/quick-pictures.mjs" "$out" "$work/unpacks" "$work/keep" 20 >/dev/null
  packed 2>/dev/null || { cp "$work/kept-before" "$work/keep"; packed; break; }      # no more room where the chip can look directly
done
  # Big pictures need many squares. What room is left goes to the busiest ones: their squares stay as they are, and only have to be fetched.
  if [ "${DOUBLE:-0}" = 1 ]; then "$host" --movie "$to/$name.tlfsmovie" --unpacks "$work/unpacks" /dev/null /dev/null 0 >/dev/null 2>&1
    for spare in 16 48 96; do node "$here/studio/quick-pictures.mjs" "$out" "$work/unpacks" "$work/keep" $((1788 - $(wc -c <"$to/$name.tlfsmovie") / 1024 - spare)) "$work/plain.new" >/dev/null
      mv "$work/plain.new" "$work/plain"; if packed 2>/dev/null; then break; fi; rm "$work/plain"; done; [ -s "$work/plain" ] || packed
  fi
fi
"$host" --check "$to/$name.tlfsmovie" >/dev/null || { "$host" --check "$to/$name.tlfsmovie" >&2; exit 1; }
[ "$(played --movie "$to/$name.tlfsmovie")" = "$whole" ] || { echo "movie.sh: the small movie does not look like the whole one" >&2; exit 1; }
rm -rf "$to/show"; node "$here/loader/tools/split-movie.mjs" "$to/$name.tlfsmovie" "$to/show" >/dev/null
tool="$movies/.work/provision"; [ "$tool" -nt "$here/loader/tools/provision.c" ] || gcc -O2 -I"$here/engine" -I"$here/loader" "$here"/loader/tools/provision.c "$here"/engine/tlfs-{source,cache}.c "$here"/loader/littlefs/{lfs,lfs_util}.c -o "$tool"
"$tool" --folder "$to/show" --path /show --no-cache --out "$work/chip" >/dev/null; mv "$work/chip-littlefs.bin" "$to/littlefs.bin"; rm -f "$work"/chip-*
echo "$name: $(($(wc -c <"$to/$name.tlfsmovie") / 1024)) KB of 1788, $(wc -l <"$work/roles") pictures of the engine, same pictures and sound as the whole show"
echo "  $to/show/          the folder"
echo "  $to/littlefs.bin   flash it at 0x200000"
