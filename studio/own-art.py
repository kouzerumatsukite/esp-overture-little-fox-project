#!/usr/bin/env python3
"""The pictures that a project borrows from the Overture, as its own ones: own-art.py IN.tlfs.json OUT.tlfs.json
They come from the big sheets in studio/full, so they stay sharp when a movie is packed twice as fine (FINE=2, movie.sh)."""
import base64, json, os, sys
import cv2, numpy as np
K = 4                                                     # dots of the picture for a dot of the scene
here = os.path.dirname(os.path.abspath(__file__)); J = json.load(open(sys.argv[1])); made = {}
for s in J['scenes']:
    for i in s['items']:
        if i.get('k') != 'art': continue
        ref = i['ref']; small = cv2.imread(f'{here}/../overture/art/{ref}.png', cv2.IMREAD_UNCHANGED); big = cv2.imread(f'{here}/full/{ref}.webp', cv2.IMREAD_UNCHANGED)
        h, w = small.shape[:2]
        if big is None or big.shape[:2] != (h * 8, w * 8) or any(k.get('ref') for k in i['keys']): sys.exit(f'own-art: "{i["name"]}" has more than one picture, or no big sheet')
        if ref not in made:
            if big.shape[2] == 3: big = np.dstack([big, np.full(big.shape[:2], 255, np.uint8)])
            a = big[..., 3:].astype(np.float32) / 255; f = lambda q: cv2.resize(q, (w * K, h * K), interpolation=cv2.INTER_AREA); m = f(a[..., 0]); rgb = f(big[..., :3] * a) / np.maximum(m, 1e-6)[..., None]
            png = base64.b64encode(cv2.imencode('.png', np.dstack([rgb, m * 255]).round().clip(0, 255).astype(np.uint8))[1]).decode()
            made[ref] = 'own-art-' + ref; J['own'].append({'id': made[ref], 'name': i['name'], 'who': 'Overture', 'mine': True, 'pv': [w * K // 2, h * K], 'k': K, 'png': 'data:image/png;base64,' + png})
        i['k'] = 'pic'; i['ref'] = made[ref]
json.dump(J, open(sys.argv[2], 'w')); print(f'  own-art: {len(made)} pictures of the Overture')
