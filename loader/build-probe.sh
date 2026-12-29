#!/usr/bin/env bash
# Build the R4 probe firmware: loader/build-probe.sh  ->  build/tlfs-probe.bin, flash it at 0x0 (with the rest of a
# provisioned chip, see loader/README.md). Needs xtensa-lx106-elf-gcc (with picolibc's headers, which LittleFS
# includes) and esptool, as ./build.sh does. The image must end before the layout's cache: the link checks it.
set -euo pipefail
here="$(cd "$(dirname "$0")/.." && pwd)"; out="${OUT_DIR:-$here/build}/tlfs-probe"; mkdir -p "$out"
cc="${XTENSA_CC:-xtensa-lx106-elf-gcc}"
flags=(-Os -std=gnu11 -Wall -Wextra -mlongcalls -mtext-section-literals -ffreestanding -fno-builtin -fno-tree-loop-distribute-patterns
  -ffunction-sections -fdata-sections -I"$here/player" -I"$here/engine" -I"$here/loader"
  -DTRACKER_SCRATCH_START=0 -DQUAD=0 -DSTEREO=0 -DOUTPUT_DAC=0 -DFLASH_MHZ="${FLASH_MHZ:-80}"
  ${TLFS_DEVICE_PATH:+-DTLFS_DEVICE_PATH="\"$TLFS_DEVICE_PATH\""}
  -DLFS_READONLY -DLFS_NO_MALLOC -DLFS_NO_DEBUG -DLFS_NO_WARN -DLFS_NO_ERROR -DLFS_NO_ASSERT)
objects=()
for f in "$here"/player/boot.c "$here"/loader/{probe,tlfs-device}.c "$here"/engine/{tlfs-source,tlfs-cache}.c "$here"/loader/littlefs/{lfs,lfs_util}.c; do
  o="$out/$(basename "$f" .c).o"; "$cc" "${flags[@]}" -c "$f" -o "$o"; objects+=("$o"); done
end="$(sed -n 's/^#define TLFS_LAYOUT_FW_END *\(0x[0-9a-fA-F]*\)u.*/\1/p' "$here/engine/tlfs-layout.h")"
[ -n "$end" ] || { echo "no TLFS_LAYOUT_FW_END in engine/tlfs-layout.h" >&2; exit 2; }
{ cat "$here/player/player.ld"; echo "ASSERT(_irom0_end <= 0x40200000 + $end, \"the probe reaches into the TLFS cache\")"; } > "$out/probe.ld"
"$cc" -nostdlib -mlongcalls -Wl,--gc-sections -Wl,-Map="$out/probe.map" -T "$here/player/rom_addresses.ld" -T "$out/probe.ld" "${objects[@]}" -lgcc -o "$out/probe.elf"
esptool=esptool; command -v esptool >/dev/null || esptool=esptool.py
if [[ "$("$esptool" version 2>/dev/null)" =~ v?5\.[0-9] ]]; then image=(--flash-mode dio --flash-freq 40m --flash-size 4MB)
else image=(--flash_mode dio --flash_freq 40m --flash_size 4MB); fi
"$esptool" --chip esp8266 elf2image "${image[@]}" -o "$out/probe-" "$out/probe.elf" >/dev/null
bin="${OUT_DIR:-$here/build}/tlfs-probe.bin"
node -e '
const fs = require("fs"), [a, b, out] = process.argv.slice(1), image = Buffer.alloc(0x10000 + fs.statSync(b).size, 255);
fs.readFileSync(a).copy(image); fs.readFileSync(b).copy(image, 0x10000); fs.writeFileSync(out, image);
console.log(out + "  " + (image.length / 1024).toFixed(0) + " KB, flash it at 0x0");' "$out/probe-0x00000.bin" "$out/probe-0x10000.bin" "$bin"
"${cc%gcc}size" -A "$out/probe.elf" | awk '/^\.(text|irom0|data|bss)/ {printf "  %-12s %7d B\n", $1, $2}'
