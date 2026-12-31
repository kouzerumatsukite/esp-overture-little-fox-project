#!/usr/bin/env bash
set -euo pipefail
out=$(realpath "${1:?generated ST palette artwork directory}")
cd "$(dirname "$0")/../.."
tmp=$(mktemp -d);trap 'rm -rf "$tmp"' EXIT
"${CC:-gcc}" -O2 -g -fsanitize=address,undefined --param asan-globals=0 -no-pie \
  -ffunction-sections -fdata-sections -Wl,--gc-sections -Iengine -Iplayer -Ioverture -I"$out" -Istudio/code \
  -DCOLOR_ART=1 -DST_PALETTE=3 -DSERIAL_CONTROL=1 -DMOVIE=0 -DTFT=2 -DST_FAST_SPANS=1 \
  -DST_VIEW_X=34 -DST_WORD_SPANS="${ST_WORD_SPANS:-1}" -DDOUBLE_ART=0 -DILI_FULLSCREEN=0 \
  workshop/test/word-span-check.c -o "$tmp/check"
ASAN_OPTIONS=detect_leaks=0 UBSAN_OPTIONS=halt_on_error=1 "$tmp/check"
