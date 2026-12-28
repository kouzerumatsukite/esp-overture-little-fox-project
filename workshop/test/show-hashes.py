#!/usr/bin/env python3
"""Fingerprints of the whole show from the PC build: python3 show-hashes.py BUILD/overture OUT.json [BITS ...]

Runs build/overture/host for the complete show (PC=1 ./build.sh first) and hashes the logical frames
(128x64 bytes, 50 a second, before any panel transfer) and the PCM (16-bit mono, 480 samples per block,
about 100.16 blocks a second). Whole-show SHA-256 plus one short hash per second, so a later change can
say from which second the picture or sound differ. The PC build mixes at 100% volume (engine/host.c);
the chip's 250% default only scales the same samples. Also hashes the project and song inputs.
"""
import hashlib, json, pathlib, subprocess, sys, tempfile

out_dir, report = pathlib.Path(sys.argv[1]), pathlib.Path(sys.argv[2])
bits_list = [int(b) for b in sys.argv[3:]] or [2, 3, 4]
root = pathlib.Path(__file__).resolve().parents[2]
FRAME, BLOCK = 128 * 64, 480 * 2
sha = lambda b: hashlib.sha256(b).hexdigest()

def per_second(data, unit, per_s):
    step = int(unit * per_s)
    return [hashlib.sha256(data[i:i + step]).hexdigest()[:16] for i in range(0, len(data), step)]

info = {'note': 'PC build (engine/host.c): logical frames and PCM before the panel and the PDM encoder; volume 100',
        'inputs': {}, 'video': {}, 'audio': None}
for name in ['overture/studio/overture.fox.json', 'overture/beats.json']:
    info['inputs'][name] = sha((root / name).read_bytes())
for f in sorted(out_dir.glob('*.json')) + sorted(out_dir.glob('*.list')) + [out_dir / 'song.h']:
    if f.name in ('arts.json',) or not f.exists(): continue
    info['inputs']['build/overture/' + f.name] = sha(f.read_bytes())
for f in ['art.c', 'songs.c', 'cues.c', 'story.c', 'studio.c']:
    if (out_dir / f).exists(): info['inputs']['build/overture/' + f] = sha((out_dir / f).read_bytes())

with tempfile.TemporaryDirectory() as tmp:
    for bits in bits_list:
        v, a = pathlib.Path(tmp, f'v{bits}.raw'), pathlib.Path(tmp, f'a{bits}.raw')
        subprocess.run([str(out_dir / 'host'), str(v), str(a), str(bits)], check=True)
        video, audio = v.read_bytes(), a.read_bytes()
        assert len(video) % FRAME == 0 and len(audio) % BLOCK == 0
        info['video'][f'{1 << bits}_shades'] = {'bits': bits, 'frames': len(video) // FRAME, 'sha256': sha(video),
                                               'per_second': per_second(video, FRAME, 50)}
        sound = {'blocks': len(audio) // BLOCK, 'samples': len(audio) // 2, 'sha256': sha(audio),
                 'per_second': per_second(audio, BLOCK, 100)}
        if info['audio'] is None: info['audio'] = sound
        elif info['audio']['sha256'] != sound['sha256']: raise SystemExit('the sound depends on the number of shades')
report.write_text(json.dumps(info, indent=1) + '\n')
print('video ' + ', '.join(f"{k} {x['frames']} frames {x['sha256'][:16]}" for k, x in info['video'].items())
      + f"; audio {info['audio']['samples']} samples {info['audio']['sha256'][:16]}")
