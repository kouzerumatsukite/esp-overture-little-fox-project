#!/usr/bin/env bash
# Usage: workshop/test/pair-span-check.sh BUILD/overture
set -euo pipefail
out=$(realpath "${1:?generated ILI stage artwork directory}")
cd "$(dirname "$0")/../.."
tmp=$(mktemp -d);trap 'rm -rf "$tmp"' EXIT
cc="${CC:-gcc}"
for mode in 0 1 2 3 4;do
  # Suppress ASan registration of otherwise dead scene globals; their
  # actual assets aren't linked into this isolated fixture. Full-show
  # replay tests with the actual generated art retain global ASan.
  "$cc" -O2 -g -fsanitize=address,undefined --param asan-globals=0 -no-pie \
    -ffunction-sections -fdata-sections -Wl,--gc-sections -Iengine -Iplayer -Ioverture -I"$out" -Istudio/code \
    -DCOLOR_ART=1 -DST_PALETTE=3 -DSERIAL_CONTROL=1 -DMOVIE=0 -DTFT=1 -DDOUBLE_ART=1 \
    -DILI_FULLSCREEN=1 -DILI_STAGE=1 -DINTERLACE=1 -DILI_FAST_SPANS=1 -DILI_PAIR_SPANS="$mode" \
    -DILI_WRAP_SPANS=1 -DART_CACHE_BYTES=256 -DART_BATCH_READ=0 \
    workshop/test/pair-span-check.c -o "$tmp/check"
  ASAN_OPTIONS=detect_leaks=0 UBSAN_OPTIONS=halt_on_error=1 "$tmp/check"
done
