#!/usr/bin/env python3
"""Deepest stack of a whole run, from espemu's line counters: python3 stack-depth.py LINES.txt BUILD/overture OUT.json

espemu --line-profile LINES.txt counts the writes to every address without changing the program or its
timing. The stack starts at 0x3FFFFFF0 and grows down; the ROM keeps its own data below 0x3FFFE000, so the
lowest address written above that floor is the deepest the stack went. Also reports writes to the free
DRAM between .bss and the ROM data (nothing should use it today).
"""
import json, pathlib, re, sys
lines, out_dir, report = pathlib.Path(sys.argv[1]), pathlib.Path(sys.argv[2]), pathlib.Path(sys.argv[3])
TOP, FLOOR, ROM_DATA = 0x40000000, 0x3FFFE000, 0x3FFFC000
m = re.search(r'^\s+0x([0-9a-f]+)\s+_bss_end = \.', (out_dir / 'demo.map').read_text(errors='replace'), re.M)
bss_end = int(m.group(1), 16)
stack, free_dram, dropped = [], [], 0
for line in lines.read_text(errors='replace').splitlines():
    if line.startswith('# dropped'): dropped = int(line.split()[2])
    if line.startswith('#') or not line.strip(): continue
    f = line.split()
    addr, write = int(f[0], 16), int(f[3])
    if not write: continue
    if FLOOR <= addr < TOP: stack.append(addr)
    elif bss_end <= addr < ROM_DATA: free_dram.append(addr)
if not stack: raise SystemExit('no stack writes in the line profile')
low = min(stack)
info = {'deepest_stack_bytes': TOP - low, 'lowest_stack_address': hex(low), 'stack_start': '0x3FFFFFF0',
        'room_above_rom_data': low - FLOOR, 'floor': hex(FLOOR),
        'writes_between_bss_and_rom_data': len(free_dram), 'lowest_free_dram_write': hex(min(free_dram)) if free_dram else None,
        'line_profile_dropped_accesses': dropped,
        'note': 'espemu line counters over the whole run; the measured program is the unchanged profile build'}
report.write_text(json.dumps(info, indent=1) + '\n')
print(f"deepest stack {info['deepest_stack_bytes']} B (lowest write {info['lowest_stack_address']}), {info['room_above_rom_data']} B above {hex(FLOOR)}; dropped {dropped}")
