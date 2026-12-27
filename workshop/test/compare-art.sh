#!/usr/bin/env bash
# Compare the final panel pixels for the entire project, including dialogue.
set -euo pipefail
cd "$(dirname "$0")/../.."
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
export PC=1 SANITIZE=1 UBSAN_OPTIONS=halt_on_error=1
for mode in 0 1; do
  echo "Building with PACK_ROWS=$mode"
  OUT_DIR="$tmp" PACK_ROWS=$mode ./build.sh >"$tmp/build.log" || { cat "$tmp/build.log"; exit 1; }
  out="$tmp/overture"
  gcc -O2 -g -Wall -Wextra -fsanitize=address,undefined -ffunction-sections -fdata-sections \
    -Wl,--gc-sections -Iengine -Ioverture -Iplayer -Istudio/code -I"$out" \
    workshop/test/check-rows.c "$out/art.c" -o "$tmp/check-rows"
  count=$(node -p "JSON.parse(require('fs').readFileSync(process.argv[1])).length" "$out/arts.json")
  "$tmp/check-rows" "$count" >"$tmp/dots.$mode"
  if (( mode )); then
    cmp "$tmp/dots.0" "$tmp/dots.1"
    echo "$count sheets match with margins, clipping, mirroring and wrap checked"
  fi
  for bits in 2 3 4; do
    "$tmp/overture/host" "$tmp/$bits.$mode" "$tmp/sound-$bits.$mode" "$bits"
    test -s "$tmp/$bits.$mode" && test -s "$tmp/sound-$bits.$mode" || exit 1
    if (( mode )); then
      cmp "$tmp/$bits.0" "$tmp/$bits.1"
      cmp "$tmp/sound-$bits.0" "$tmp/sound-$bits.1"
      echo "$((1<<bits)) shades match, $(($(wc -c < "$tmp/$bits.1") / 8192)) frames"
    fi
  done
done
