#!/usr/bin/env python3
"""A race of picture formats on emulated ESP8266s: art-codecs.py ESP8266EMU SHOW.json [SHOW.json with bigger pictures]
SHOW.json: overture/movie/show.json of a colour build with MOVIE=1. Sizes count all its pictures; a few of them are drawn. Needs numpy and lz4."""
import json, os, re, struct, subprocess, sys, tempfile, collections
from concurrent.futures import ThreadPoolExecutor
import numpy as np, lz4.block
CODECS = ['raw', 'far raw', 'tiles 8x8', 'tiles 4x4', 'runs', 'LZ 256', 'LZ 1024', 'LZ 4096', 'LZ 16x16', 'LZ 32x32']
WAYS = ['straight', 'mirrored', 'upside down', 'smaller', 'bigger', 'turned 10', 'turned 45', 'turned 90']
here = os.path.dirname(os.path.abspath(__file__)); top = os.path.join(here, '..', '..')
def pictures(path):
    seen, out = set(), []
    for scene in json.load(open(path))['scenes']:
        a = scene['art']; key = hash(tuple(a['pixels'])); dots = np.array(a['pixels'], np.int64).astype(np.uint32).view(np.uint8)
        for (at, w, h, *_), name in zip(a['pics'], a['names']):
            if w * h and (key, at, w, h) not in seen: seen.add((key, at, w, h)); out.append((name, dots[at:at + w * h].reshape(h, w).copy()))
    return out
words = lambda b: bytes(b) + b'\0' * (-len(b) % 4)
def tiles(a, T):
    h, w = a.shape; W, H = -(-w // T), -(-h // T); table, data, have = [], bytearray(), {}
    for y in range(H):
        for x in range(W):
            t = np.zeros((T, T), np.uint8); q = a[y * T:y * T + T, x * T:x * T + T]; t[:q.shape[0], :q.shape[1]] = q
            few = [int(v) for v in np.unique(t)]; n = len(few); f = t.ravel()
            if n == 1: table.append(few[0]); continue
            if T == 4: kind = 1 if n == 2 else 2 if n <= 4 else 8
            else: kind = 1 if n == 2 else 2 if n <= 4 else 4 if n <= 16 else 8
            if kind == 8: b = f.tobytes()
            else:
                v = 0
                for i, c in enumerate(f): v |= few.index(int(c)) << i * kind
                if T == 4 and kind == 1: b = bytes(few) + v.to_bytes(2, 'little')
                else: b = bytes(few).ljust(16 if kind == 4 else 4, b'\0') + v.to_bytes(T * T * kind // 8 + 3 & ~3, 'little')
            if b not in have: have[b] = len(data) // 4; data += b
            table.append(kind << 28 | have[b])
    return table, bytes(data), W
def runs(a):
    table, data = [], bytearray()
    for r in a:
        r = [int(v) for v in r]; table.append(len(data)); i = 0; lit = []
        def flush():
            for k in range(0, len(lit), 128): q = lit[k:k + 128]; data.append(len(q) - 1); data.extend(q)
            lit.clear()
        while i < len(r):
            j = i
            while j < len(r) and r[j] == r[i] and j - i < 129: j += 1
            if j - i >= 3: flush(); data.extend((j - i + 126, r[i])); i = j
            else: lit.append(r[i]); i += 1
        flush()
    return table, words(data) + b'\0' * 4, 0
def lz(a, P):
    b = a.tobytes(); table, data = [], bytearray()
    for i in range(0, len(b), P):
        q = b[i:i + P].ljust(P, b'\0'); z = lz4.block.compress(q, mode='high_compression', compression=12, store_size=False)
        if len(z) >= P: z = q
        table.append(len(z) << 20 | len(data) // 4); data += words(z)
    return table, bytes(data), 0
def blocks(a, T):
    h, w = a.shape; W, H = -(-w // T), -(-h // T); q = np.zeros((H * T, W * T), np.uint8); q[:h, :w] = a
    t, d, _ = lz(q.reshape(H, T, W, T).swapaxes(1, 2), T * T); return t, d, W
def pack(codec, a): return blocks(a, 16 if codec == 8 else 32) if codec > 7 else ([], words(a.tobytes()), 0) if codec < 2 else tiles(a, 8 if codec == 2 else 4) if codec < 4 else runs(a) if codec == 4 else lz(a, 256 << 2 * (codec - 5))
def blob(codec, pics):
    head, body = [len(pics)], b''; at = 1 + 6 * len(pics)
    for a in pics:
        t, d, wide = pack(codec, a); d += b'\0' * (-len(d) % 128) if codec == 1 else b''
        start = at + len(body) // 4; body += struct.pack(f'<{len(t)}I', *t) + d
        head += [a.shape[1], a.shape[0], start, start + len(t), wide, len(d)]
    return struct.pack(f'<{len(head)}I', *head) + body
def sh(*c): r = subprocess.run(c, capture_output=True, text=True); assert r.returncode == 0, ' '.join(c) + '\n' + r.stdout + r.stderr; return r.stdout
def race(codec, emu, pics, tmp):
    d = os.path.join(tmp, str(codec)); os.mkdir(d); f = lambda n: os.path.join(d, n); cc = os.environ.get('XTENSA_CC', 'xtensa-lx106-elf-gcc'); player = os.path.join(top, 'player')
    flags = '-O2 -std=gnu11 -Wall -Wextra -mlongcalls -mtext-section-literals -ffreestanding -fno-builtin -fno-tree-loop-distribute-patterns -ffunction-sections -fdata-sections -DTRACKER_SCRATCH_START=0 -DQUAD=0 -DSTEREO=0 -DOUTPUT_DAC=0 -DFLASH_MHZ=80'.split() + ['-I' + player, f'-DCODEC={codec}']
    sh(cc, *flags, '-c', os.path.join(player, 'boot.c'), '-o', f('boot.o')); sh(cc, *flags, '-c', os.path.join(here, 'art-codecs.c'), '-o', f('race.o'))
    open(f('race.ld'), 'w').write(open(os.path.join(player, 'player.ld')).read().replace('  .irom0.text', '  .spare (NOLOAD) : ALIGN(4) { *(.spare) } >iram : bss\n  .irom0.text', 1))
    sh(cc, '-nostdlib', '-mlongcalls', '-Wl,--gc-sections', '-T', os.path.join(player, 'rom_addresses.ld'), '-T', f('race.ld'), f('boot.o'), f('race.o'), '-lgcc', '-o', f('race.elf'))
    tool = 'esptool' if subprocess.run('command -v esptool', shell=True, capture_output=True).returncode == 0 else 'esptool.py'
    s = '-' if re.search(r'v?5\.\d', subprocess.run([tool, 'version'], capture_output=True, text=True).stdout) else '_'
    sh(tool, '--chip', 'esp8266', 'elf2image', f'--flash{s}mode', 'dio', f'--flash{s}freq', '40m', f'--flash{s}size', '4MB', '-o', f('race-'), f('race.elf'))
    image = bytearray(b'\xff' * 4194304); b = blob(codec, pics); assert len(b) < 0x80000
    for at, q in ((0, open(f('race-0x00000.bin'), 'rb').read()), (0x10000, open(f('race-0x10000.bin'), 'rb').read()), (0x80000, b), (0x180000, b)): image[at:at + len(q)] = q
    open(f('chip.bin'), 'wb').write(image)
    subprocess.run([emu, '--quiet', '--flash', f('chip.bin'), '--no-stdin', '--speed', '0', '--max-seconds', '40', '--uart-log', f('uart.txt')], capture_output=True)
    text = open(f('uart.txt'), errors='replace').read(); assert 'DONE' in text, CODECS[codec] + ' did not finish: ' + text[-400:]
    return [tuple(map(int, l.split()[1:])) for l in text.splitlines() if l.startswith('R ')]
if __name__ == '__main__':
    emu, shows = sys.argv[1], [pictures(p) for p in sys.argv[2:]]
    find = lambda s, n: next(a for name, a in s if name == n)
    names = [('a background', shows[0], 'Garden • Sky and moon'), ('a face', shows[0], 'Kouzy: PEEK!'), ('a small fox', shows[0], 'CutieDot runs on two legs 5')]
    if len(shows) > 1: names.append(('a double face', shows[1], 'Kouzy: PEEK!'))
    pics = [find(s, n) for _, s, n in names]
    result = {'pictures': [(n, p.shape[1], p.shape[0]) for (n, _, _), p in zip(names, pics)], 'ways': WAYS, 'codecs': CODECS, 'size': [[sum(4 * len(t) + len(d) for t, d, _ in (pack(c, a) for _, a in s)) for c in range(len(CODECS))] for s in shows]}
    with tempfile.TemporaryDirectory() as tmp, ThreadPoolExecutor(os.cpu_count()) as pool: rows = [r for q in pool.map(lambda c: race(c, emu, pics, tmp), range(len(CODECS))) for r in q]
    same = collections.defaultdict(set)
    for r in rows: same[r[1], r[2]].add((r[3], r[8]))
    assert all(len(v) == 1 for v in same.values()), f'not all of them saw the same picture: {[k for k, v in same.items() if len(v) > 1]}'
    result['rows'] = rows; json.dump(result, open(os.environ.get('OUT', 'art-codecs.json'), 'w'))
    for s, z in zip(('all pictures', 'all of them double'), result['size']): print(s, ' '.join(f'{n} {v / 1024:.0f} KB' for n, v in zip(CODECS, z)))
    for p, (n, w, h) in enumerate(result['pictures']):
        print(f'\n{n}, {w} x {h}: cycles for a dot, the first time / again\n{"":12}' + ''.join(f'{w_:>14}' for w_ in WAYS))
        for c, name in enumerate(CODECS): print(f'{name:12}' + ''.join(f'{r[4] / r[3]:8.0f}/{r[6] / r[3]:5.0f}' for r in rows if r[0] == c and r[1] == p))
