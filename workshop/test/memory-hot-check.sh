#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/../.."
tmp=$(mktemp -d); trap 'rm -rf "$tmp"' EXIT
cc="${CC:-gcc}"
for mode in 0 1;do
  "$cc" -std=c11 -O2 -Iengine -DBAYER_RAM="$mode" workshop/test/ram-bayer-check.c -o "$tmp/bayer"
  "$tmp/bayer"
done
"$cc" -O2 -Iplayer -DCOLOR_ART=1 -DPDM_HOT_CACHE=0 -Daudio_encode=encode_old -Daudio_encode_start=encode_old_start -Daudio_volume=volume_old -Daudio_one_pair=one_old -c player/encode.c -o "$tmp/old.o"
"$cc" -O2 -Iplayer -DCOLOR_ART=1 -DPDM_HOT_CACHE=1 -Daudio_encode=encode_new -Daudio_encode_start=encode_new_start -Daudio_volume=volume_new -Daudio_one_pair=one_new -c player/encode.c -o "$tmp/new.o"
"$cc" -O2 -Iplayer -DCOLOR_ART=1 workshop/test/pdm-hot-check.c "$tmp/old.o" "$tmp/new.o" -o "$tmp/pdm"
"$tmp/pdm"

"$cc" -std=c11 -O2 -Wall -Wextra -Iplayer workshop/test/fast-div-check.c -o "$tmp/div"
"$tmp/div"
"$cc" -std=c11 -O2 -Wall -Wextra -DCOLOR_ART=1 -DST_PALETTE=3 -Iengine workshop/test/word-color-check.c -o "$tmp/word-color"
"$tmp/word-color"
"$cc" -std=c11 -O2 -Wall -Wextra -Iplayer workshop/test/mod-word-check.c -o "$tmp/mod-word"
"$tmp/mod-word"
