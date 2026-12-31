#!/usr/bin/env bash
# Each runner builds two independent firmware variants concurrently. Never
# share generated output dirs; artifacts keep the old public names.
set -euo pipefail
screen=${1:?screen}
group=${2:?compiled or movie}
case "$screen" in ssd1306|ili9341|st7735) ;; *) exit 2;; esac
case "$group" in compiled) variants=(nearest filtered);; movie) variants=(movie movie-cache);; *) exit 2;; esac
root=$(cd "$(dirname "$0")/../.." && pwd)
out="${CI_VARIANT_OUT:-$root/ci-build}"
mkdir -p "$out"
build_one() {
  local v=$1 movie=0 cache=0 bilinear=0 aa=0 tft_filter=0 tft=$screen binary
  [[ "$screen" != ssd1306 ]] || tft=
  case "$v" in
    filtered) bilinear=1; aa=2; tft_filter=1;;
    movie) movie=1;;
    movie-cache) movie=1; cache=1;;
  esac
  binary="overture-demo${tft:+-$tft}.bin"
  [[ "$cache" = 0 ]] || binary="tlfs-player${tft:+-$tft}.bin"
  mkdir -p "$out/$v"
  cd "$root"
  env OUT_DIR="$out/$v" TFT="$tft" MOVIE="$movie" CACHE_MOVIE="$cache" BILINEAR="$bilinear" AA="$aa" TFT_FILTER="$tft_filter" ./build.sh
  test -s "$out/$v/$binary"
}
pids=()
for v in "${variants[@]}"; do
  (build_one "$v") >"$out/$v.log" 2>&1 &
  pids+=("$!")
done
rc=0
for i in "${!variants[@]}"; do
  v=${variants[i]}
  if wait "${pids[i]}"; then echo "PASS $screen $v"; else echo "FAIL $screen $v"; rc=1; fi
  cat "$out/$v.log"
done
exit "$rc"
