#!/usr/bin/env bash
# The backcloth is the same 8:3 composition on both displays.
set -euo pipefail
root=$(cd "$(dirname "$0")/../.." && pwd)
mkdir -p "$root/studio/full" "$root/overture/art"
for name in woodland-stage twilight-bay; do
  convert "${SHEETS:-$root/sheets}/$name.png" -filter Lanczos \
    \( +clone -resize '1024x384!' -quality 95 -write "$root/studio/full/$name.webp" +delete \) \
    -resize '128x48!' -colorspace Gray -colorspace sRGB -depth 8 -strip \
    "PNG32:$root/overture/art/$name.png"
done
