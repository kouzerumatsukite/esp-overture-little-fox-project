#!/usr/bin/env bash
# Local/emulator-only synthetic image; never flash this image to real hardware.
set -euo pipefail
cd "$(dirname "$0")/../.."
emu="${1:?pass esp8266emu executable}"
cc="${XTENSA_CC:-xtensa-lx106-elf-gcc}"
tmp=$(mktemp -d);trap 'rm -rf "$tmp"' EXIT
flags=(-O2 -std=gnu11 -mlongcalls -mtext-section-literals -ffreestanding -fno-builtin -fno-tree-loop-distribute-patterns -ffunction-sections -fdata-sections -Iplayer -DTLFS_BATCH_READ_PROBE=1 -DTRACKER_SCRATCH_START=0 -DQUAD=0 -DSTEREO=0 -DOUTPUT_DAC=0 -DFLASH_MHZ=80)
"$cc" "${flags[@]}" -c player/boot.c -o "$tmp/boot.o"
"$cc" "${flags[@]}" -c workshop/test/batched-read-chip.c -o "$tmp/test.o"
sed 's/^  \.irom0\.text/  .spare (NOLOAD) : ALIGN(4) { *(.spare) } >iram : bss\n&/' player/player.ld > "$tmp/test.ld"
"$cc" -nostdlib -mlongcalls -Wl,--gc-sections -T player/rom_addresses.ld -T "$tmp/test.ld" "$tmp/boot.o" "$tmp/test.o" -lgcc -o "$tmp/probe.elf"
esptool=esptool;command -v "$esptool" >/dev/null || esptool=esptool.py
if [[ "$("$esptool" version 2>/dev/null)" =~ v?5\.[0-9] ]];then image=(--flash-mode dio --flash-freq 40m --flash-size 4MB);else image=(--flash_mode dio --flash_freq 40m --flash_size 4MB);fi
"$esptool" --chip esp8266 elf2image "${image[@]}" -o "$tmp/probe-" "$tmp/probe.elf" >/dev/null
python3 - "$tmp" <<'PY'
from pathlib import Path
import sys
p=Path(sys.argv[1]);b=bytearray(b'\xff'*4194304)
for at,fn in [(0,'probe-0x00000.bin'),(0x10000,'probe-0x10000.bin')]:
 a=(p/fn).read_bytes();b[at:at+len(a)]=a
b[0x180000:0x180000+2048]=bytes((i*37+(i>>4))&255 for i in range(2048))
(p/'probe.bin').write_bytes(b)
PY
"$emu" --quiet --flash "$tmp/probe.bin" --flash-out "$tmp/after.bin" --no-stdin --speed 0 --max-seconds 2 --uart-log "$tmp/uart.txt" >/dev/null 2>&1
grep -F 'BATCH_READ PASS' "$tmp/uart.txt"
! grep -Eq 'CRASH|BATCH_READ FAIL' "$tmp/uart.txt"
test ! -e "$tmp/after.bin"
