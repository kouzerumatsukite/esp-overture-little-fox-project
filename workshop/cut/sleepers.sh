#!/usr/bin/env bash
# One crop scale and baseline for both sleeping poses and both displays.
set -euo pipefail
root=$(cd "$(dirname "$0")/../.." && pwd)
sheet=${SHEETS:-$root/sheets}/sleeping-foxes.png
cut_pose() {
  convert "$sheet" -crop "792x720+$2+101" +repage -filter Lanczos \
    \( +clone -resize '336x304!' -quality 95 -write "$root/studio/full/$1-asleep.webp" +delete \) \
    -resize '42x38!' -colorspace Gray -colorspace sRGB -depth 8 -strip \
    "PNG32:$root/overture/art/$1-asleep.png"
}
cut_pose kouzy 22
cut_pose cutiedot 958
