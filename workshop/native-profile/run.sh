#!/usr/bin/env bash
set -euo pipefail
here=$(cd "$(dirname "$0")" && pwd)
src=$(cd "${1:-$here/../..}" && pwd)
out=$(mktemp -d)
trap 'rm -rf "$out"' EXIT
cd "$out"
flags=(-std=c11 -Wall -Wextra -Werror -DTFT=1 -DTFT_NATIVE=1 -DTFT_COLOR=1
       -I"$src/engine" -I"$src/player")
if [[ -f $src/engine/field.h ]]; then
    flags+=(-DWITH_FIELDS)
else
    echo 'Progressive only (no field.h in target)' >&2
fi
gcc "${flags[@]}" -O2 -fstack-usage -c "$here/probe.c" "$src/engine/tft.c"
gcc probe.o tft.o -o probe
size probe.o tft.o >&2
cat ./*.su >&2
./probe > trace.csv
cat trace.csv
python3 "$here/report.py" trace.csv >&2
gcc "${flags[@]}" -O1 -g -fsanitize=address,undefined -fno-sanitize-recover=all -no-pie \
    "$here/probe.c" "$src/engine/tft.c" -o checked
./checked >/dev/null
