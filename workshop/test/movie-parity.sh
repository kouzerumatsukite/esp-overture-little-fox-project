#!/usr/bin/env bash
# The show from C and the same show from a movie package must be the same, picture for picture and sample for sample.
# Builds the PC player twice (./build.sh as it always was, and MOVIE=1 with the show in overture.tlfsmovie), plays the whole show with both
# and compares every logical frame (the 128 x 48 picture as the scenes make it, and the 16 rows of the scroller), every planes frame
# and all of the sound. BILINEAR=1 AA=2 compare the filtered pictures. Needs what ./build.sh PC=1 needs. Prints the hashes it compared.
set -euo pipefail
cd "$(dirname "$0")/../.."
tmp=$(mktemp -d); trap 'rm -rf "$tmp"' EXIT
export PC=1 SANITIZE=1 UBSAN_OPTIONS=halt_on_error=1:print_stacktrace=1 ASAN_OPTIONS=detect_leaks=0
for movie in 0 1; do
  OUT_DIR="$tmp/$movie" MOVIE=$movie ./build.sh >"$tmp/build-$movie.log" 2>&1 || { cat "$tmp/build-$movie.log"; exit 1; }
  if [ "$movie" = 1 ]; then
    MOVIE_FIXTURE_OUT="$tmp/fixture.tlfsmovie" node workshop/test/movie-bounds.mjs "$tmp/$movie/overture/host" "$tmp/$movie/overture/overture.tlfsmovie"
    if [ "${BILINEAR:-0}" = 0 ] && [ "${AA:-0}" = 0 ]; then
      node workshop/test/movie-check.mjs "$tmp/$movie/overture/host" "$tmp/$movie/overture/overture.tlfsmovie" "$tmp/fixture.tlfsmovie"
      gcc -std=c11 -Wall -Wextra -Werror -O2 -g -fsanitize=address,undefined -Iengine engine/tlfs-source.c workshop/test/tlfs-source.c -o "$tmp/tlfs-source"
      "$tmp/tlfs-source" "$tmp/$movie/overture/overture.tlfsmovie"
      gcc -std=c11 -Wall -Wextra -Werror -O2 -g -fsanitize=address,undefined -Iengine engine/tlfs-source.c engine/tlfs-cache.c workshop/test/tlfs-cache.c -o "$tmp/tlfs-cache"
      "$tmp/tlfs-cache" "$tmp/$movie/overture/overture.tlfsmovie"
      node workshop/test/movie-export-limits.mjs "$tmp/$movie/overture"
      node workshop/test/movie-library.mjs "$tmp/$movie/overture" "$tmp/$movie/overture/host"
    fi
    args=(--movie "$tmp/$movie/overture/overture.tlfsmovie")
  else args=(); fi
  for bits in 0 3; do "$tmp/$movie/overture/host" "${args[@]}" "$tmp/video-$bits.$movie" "$tmp/sound-$bits.$movie" "$bits"; done
done
frames=$(( $(wc -c < "$tmp/video-0.0") / (128 * 48 + 256) )); [ "$frames" -gt 8000 ] || { echo "only $frames frames"; exit 1; }
for f in video-0 sound-0 video-3 sound-3; do
  a=$(sha256sum < "$tmp/$f.0" | cut -c1-16); b=$(sha256sum < "$tmp/$f.1" | cut -c1-16)
  [ "$a" = "$b" ] || { echo "$f differs: C $a, movie $b"; cmp "$tmp/$f.0" "$tmp/$f.1" | head -1; exit 1; }
  echo "  $f  $a  the same"
done
echo "The show from C and from $(basename "$tmp/1/overture/overture.tlfsmovie") ($(( $(wc -c < "$tmp/1/overture/overture.tlfsmovie") / 1024 )) KB) match: $frames frames, $(( $(wc -c < "$tmp/sound-0.0") / 2 )) samples (BILINEAR=${BILINEAR:-0} AA=${AA:-0})"
