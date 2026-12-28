#!/usr/bin/env python3
"""What the chip image is made of: python3 build-report.py BUILD/overture IMAGE.bin OUT.json [SCREEN]

Reads the linker map (demo.map) and the ELF of ./build.sh and writes machine-readable sizes: every output
section, every input object, and the composition of code against generated movie data (art = asset,
songs/cues = song, story/studio tables = timeline; code that the generators wrote counts as generated_code).
It also works out what is left of RAM, instruction RAM and the mapped flash window, which is where a
movie pack would have to fit (ROADMAP.md, R0). Standard library only.
"""
import hashlib, json, pathlib, re, sys

out_dir, image, report = map(pathlib.Path, sys.argv[1:4])
screen = sys.argv[4] if len(sys.argv) > 4 else 'ssd1306'
text = (out_dir / 'demo.map').read_text(errors='replace')

# Memory map of player/player.ld and player/board.h.
DRAM, DRAM_LEN = 0x3FFE8000, 0x14000
IRAM_LEN = 0x8000
FLASH_BASE, FLASH_MAPPED, FLASH_IMAGE_OFFSET = 0x40200000, 0x100000, 0x10000
ROM_DATA = 0x3FFFC000                     # the ROM's own data and the stack live above this

DATA = {'art.o': 'asset', 'songs.o': 'song', 'cues.o': 'song', 'story.o': 'timeline', 'studio.o': 'timeline'}
CODE_SECTIONS = ('.text', '.literal', '.iram', '.irom.text.literal', '.nosdk.entry')

def kind(obj, section):
    name = pathlib.PurePath(re.sub(r'\(.*\)$', '', obj)).name
    if name in DATA:
        return 'generated_code' if section.startswith(CODE_SECTIONS) and not section.startswith('.irom.text.data') else DATA[name]
    return 'code'

body = text.split('Linker script and memory map', 1)[1]
symbols = {m.group(2): int(m.group(1), 16) for m in re.finditer(r'^\s+0x([0-9a-f]+)\s+(_\w+) = \.', body, re.M)}
out_sections, objects, composition = {}, {}, {}
current = None
lines = body.splitlines()
i = 0
while i < len(lines):
    line = lines[i]
    m = re.match(r'^(\.[\w.]+)\s+0x([0-9a-f]+)\s+0x([0-9a-f]+)', line)
    if m:
        current = m.group(1); out_sections[current] = int(m.group(3), 16); composition.setdefault(current, {})
        i += 1; continue
    m = re.match(r'^(\.[\w.]+)$', line)                # a long name: its address and size are on the next line
    if m and i + 1 < len(lines):
        n = re.match(r'^\s+0x([0-9a-f]+)\s+0x([0-9a-f]+)', lines[i + 1])
        if n: current = m.group(1); out_sections[current] = int(n.group(2), 16); composition.setdefault(current, {}); i += 2; continue
    if current:
        m = re.match(r'^ (\S+)\s+0x([0-9a-f]+)\s+0x([0-9a-f]+)\s+(\S+)$', line)
        f = re.match(r'^ \*fill\*\s+0x([0-9a-f]+)\s+0x([0-9a-f]+)', line)
        if f:
            sec, size, obj = '*fill*', int(f.group(2), 16), ''
        elif not m:
            m2 = re.match(r'^ (\S+)$', line)
            n = re.match(r'^\s{2,}0x([0-9a-f]+)\s+0x([0-9a-f]+)\s+(\S+)$', lines[i + 1]) if m2 and i + 1 < len(lines) else None
            if m2 and n:
                sec, size, obj = m2.group(1), int(n.group(2), 16), n.group(3); i += 1
            else:
                sec = size = obj = None
        else:
            sec, size, obj = m.group(1), int(m.group(3), 16), m.group(4)
        if sec is not None and size:
            if sec == '*fill*':
                k, key = 'padding', '*fill*'
            else:
                k, key = kind(obj, sec), re.sub(r'^.*/', '', obj)
            composition[current][k] = composition[current].get(k, 0) + size
            o = objects.setdefault(key, {})
            o[current] = o.get(current, 0) + size
    i += 1

keep = ('.text', '.spare', '.irom0.text', '.data', '.bss')
sections = {k: out_sections.get(k, 0) for k in keep}
for k in keep:                                        # what the map gives per section must add up
    got = sum(composition.get(k, {}).values())
    composition.setdefault(k, {})['unaccounted'] = sections[k] - got if sections[k] - got else 0
    if not composition[k]['unaccounted']: del composition[k]['unaccounted']

irom_end = symbols.get('_irom0_end', FLASH_BASE)
bss_end = symbols.get('_bss_end', DRAM)
first_free = (irom_end - FLASH_BASE + 4095) & ~4095          # flash_free() in player/boot.c
movie = {k: composition['.irom0.text'].get(k, 0) for k in ('asset', 'song', 'timeline', 'generated_code')}
sha = lambda p: hashlib.sha256(pathlib.Path(p).read_bytes()).hexdigest()
board = (pathlib.Path(__file__).resolve().parents[2] / 'player/board.h').read_text()
scratch = re.search(r'#define TRACKER_SCRATCH_START (\w+)', board)

info = {
    'screen': screen,
    'image': {'bin': image.name, 'bin_bytes': image.stat().st_size, 'bin_sha256': sha(image),
              'elf_bytes': (out_dir / 'demo.elf').stat().st_size, 'elf_sha256': sha(out_dir / 'demo.elf')},
    'sections': sections,
    'iram': {'size': IRAM_LEN, 'text': sections['.text'], 'spare_for_words': sections['.spare'],
             'free': IRAM_LEN - sections['.text'] - sections['.spare']},
    'dram': {'size': DRAM_LEN, 'data': sections['.data'], 'bss': sections['.bss'], 'bss_end': hex(bss_end),
             'free_below_rom_data': ROM_DATA - bss_end,
             'stack': 'starts at 0x3FFFFFF0, above the ROM data; workshop/test/stack-depth.py measures its deepest point'},
    'flash': {'mapped_window': FLASH_MAPPED, 'image_offset': FLASH_IMAGE_OFFSET, 'irom0_end': hex(irom_end),
              'first_free_sector': hex(first_free), 'free_mapped_bytes': FLASH_MAPPED - first_free},
    'composition': composition,
    'movie_data_in_flash': dict(movie, total=sum(movie.values()),
        note='bytes in .irom0.text that come from the generated art/songs/cues/story/studio objects'),
    'mapped_slot': {
        'free_after_this_image': FLASH_MAPPED - first_free,
        'estimate_if_movie_data_moved_out': FLASH_MAPPED - first_free + sum(movie.values()),
        'note': 'estimate only: a standalone player still needs its loader and runtime accessors (R1-R4)'},
    'loader_scratch': {'TRACKER_SCRATCH_START': scratch.group(1) if scratch else None, 'bytes': 0,
                       'note': 'no movie loader yet; the tracker scratch area is disabled in default builds'},
    'objects': dict(sorted(objects.items())),
}
report.write_text(json.dumps(info, indent=1) + '\n')
print(f"{image.name}: {info['image']['bin_bytes']} B; irom0 " + ', '.join(f'{k} {v}' for k, v in composition['.irom0.text'].items())
      + f"; IRAM free {info['iram']['free']} B; DRAM free {info['dram']['free_below_rom_data']} B; mapped free {info['flash']['free_mapped_bytes']} B")
