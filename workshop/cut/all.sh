#!/usr/bin/env bash
# Cuts all sheets again and writes overture/art/*.png. Later scripts replace pictures of earlier ones, so the order matters.
# The original sheets are in ../../sheets, or set SHEETS=/full/path/to/them.
set -euo pipefail; cd "$(dirname "$0")"; export PYTHONDONTWRITEBYTECODE=1; art=../../overture/art
for n in cutall cut2 cut3 cut4 cut5 cut6 cut7 cut8 cut9 cut10 cut11 cut12 cut13 cut14 cut15 kit; do echo "== $n"; python3 $n.py; done
rm -f "$art"/{pines-far,pines-near,forest,kouzy-clarinet,kouzy-trot,cutiedot-trot,kouzy-run,kouzy-flee,cutiedot-run,cutiedot-back,kouzy-sit,cutiedot-sit,kouzy-slope}.png   # replaced by the forest layers, the new clarinet and the parts, or not drawn
bash sleepers.sh
bash stage.sh
