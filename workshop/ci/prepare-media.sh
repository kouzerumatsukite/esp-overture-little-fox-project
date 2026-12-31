#!/usr/bin/env bash
# CI-only portable encoder. Keep this separate from firmware/toolchain bundles.
set -euo pipefail
archive=$(realpath -m "${1:?output archive}")
tmp=$(mktemp -d); trap 'rm -rf "$tmp"' EXIT
root="$tmp/media"; mkdir -p "$root"/{python,bin} "$(dirname "$archive")"
# The wheel carries an x86-64 standalone FFmpeg plus its license information.
# Keep the complete wheel payload; nothing is linked into demo firmware.
python -m pip --disable-pip-version-check install --retries 3 --timeout 30 --only-binary=:all: --no-deps --target "$root/python" imageio-ffmpeg==0.6.0
mapfile -t encoders < <(find "$root/python/imageio_ffmpeg/binaries" -type f -name 'ffmpeg-*' -print)
[[ ${#encoders[@]} = 1 && -x "${encoders[0]}" ]] || { echo "Expected one executable bundled encoder" >&2; exit 1; }
ln -s "../${encoders[0]#"$root/"}" "$root/bin/ffmpeg"
# Exercise the same high-rate PDM-decimation and H.264/AAC path as panel-video.py
# with synthetic test signal and pixels, without any project music.
"$root/bin/ffmpeg" -version
python - "$tmp" <<'PY'
from pathlib import Path
import sys
p=Path(sys.argv[1])
(p/'pdm.raw').write_bytes(bytes([1,255])*153847)
(p/'video.bgra').write_bytes(bytes([0,0,0,255])*16*16*3)
PY
"$root/bin/ffmpeg" -v error -y -f u8 -ar 3076923 -ac 1 -i "$tmp/pdm.raw" -af 'aresample=48000,adelay=0S,apad' -t 0.1 -f s16le "$tmp/panel.pcm"
test "$(stat -c %s "$tmp/panel.pcm")" = 9600
"$root/bin/ffmpeg" -v error -y -f rawvideo -pix_fmt bgra -s 16x16 -framerate 30 -i "$tmp/video.bgra" -f s16le -ar 48000 -ac 1 -i "$tmp/panel.pcm" -c:a aac -b:a 160k -vf 'scale=32:32:flags=neighbor' -c:v libx264 -crf 15 -pix_fmt yuv420p -movflags +faststart "$tmp/probe.mp4"
test -s "$tmp/probe.mp4"
tar -czf "$archive" -C "$root" .
(cd "$(dirname "$archive")"; sha256sum "$(basename "$archive")" > "$(basename "$archive").sha256")
du -h "$archive"
