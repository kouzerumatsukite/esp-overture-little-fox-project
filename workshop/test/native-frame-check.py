"""Run from the repo root with Python, Pillow, NumPy and GCC."""
import json
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

import numpy as np
from PIL import Image


def artwork(path, name, w, h):
    # Fixture only. Filter with premultiplied alpha, then use Pillow's
    # 16-colour palette and the existing ScanImage packing.
    with Image.open(f"studio/full/{name}.webp") as src:
        im = src.convert("RGBA").resize((w, h), Image.Resampling.BOX)
    indexed = im.convert("RGB").quantize(16)
    rgb = np.array(indexed.getpalette(), dtype=np.uint32).reshape(-1, 3)
    palette = np.zeros(16, dtype=np.uint32)
    r, g, b = rgb[:16].T
    palette[:len(r)] = (r >> 3) << 11 | (g >> 2) << 5 | (b >> 3)
    alpha = np.asarray(im)[:, :, 3] >> 4
    indices = np.asarray(indexed)
    texels = ((alpha << 4) | indices).tobytes()
    texels += bytes(-len(texels) % 4)
    path.write_bytes(texels + palette.astype("<u2").tobytes())
    return palette[indices], alpha.astype(np.int32)


def fixture(directory):
    scene = json.loads(Path("overture/studio/overture.fox.json").read_text())["scenes"][0]
    assert scene["id"] == "opening"
    first, last = scene["cam"]["keys"][-2:]
    start, end = (round(k["t"] * 1000) for k in (first, last))
    assert first["ease"] == "even"
    layers = []
    declarations = []
    storage = 0
    for item in scene["items"]:
        name = item["ref"]
        if name not in ("sky-night", "wood-mid", "logo"):
            continue
        # Use only the title's steady hold, omitting entrance/exit animation.
        key = item["keys"][2 if name == "logo" else 0]
        on = round(key["t"] * 1000)
        off = round(item["keys"][3]["t"] * 1000) if name == "logo" else end
        with Image.open(f"overture/art/{name}.png") as art:
            w, h = [round(d * 2.5 * key["s"]) for d in art.size]
        path = directory / f"{name}.bin"
        pixels, coverage = artwork(path, name, w, h)
        words = (w * h + 3) // 4
        offset = storage
        storage += words + 8
        declarations.append(f'load("{path.name}", {offset}, {words+8});')
        # 128x48 stage centred on panel. Project parallax at each endpoint.
        def position(cam):
            return (round((key["x"] - cam["x"] * item["depth"]) * 2.5 - w / 2),
                    round((key["y"] - cam["y"] * item["depth"]) * 2.5 + 60 - h))
        x, y = position(first)
        u, v = position(last)
        light = round(256 * key["o"])
        for shift in ([0, w] if item.get("rep") else [0]):
            i = len(layers)
            declarations.append(
                f'layers[{i}] = (NativeLayer){{{{{{data+{offset},data+{offset+words},{w},{h}}},'
                f'{x+shift},{y},{w},{h},0,{light},256}},{u-x},{v-y},{on},{off}}};')
            layers.append((pixels, coverage, x+shift, y, u-x, v-y, on, off, light))
    times = [start, 21368, 21369, 25123, 27800, end-1]
    (directory / "opening.h").write_text(f"""
static uint32_t data[{storage}];
static NativeLayer layers[{len(layers)}];
static NativeSegment scene = {{layers, {len(layers)}, {start}, {end}, 0}};
static const uint32_t times[] = {{{','.join(map(str, times))}}};
static void load(const char *, unsigned, unsigned);
static void setup(void) {{
    {chr(10).join(declarations)}
}}
""")
    # Independent whole-picture reference using array slicing, one colour
    # channel at a time. Never consult the prepared command list.
    with (directory / "reference.bin").open("wb") as out:
        for ms in times:
            frame = np.zeros((240, 320), dtype=np.uint32)
            for pixels, coverage, x, y, dx, dy, on, off, light in layers:
                if not on <= ms < off:
                    continue
                x += int(dx * (ms-start) / (end-start))
                y += int(dy * (ms-start) / (end-start))
                h, w = pixels.shape
                a, b = max(0, x), min(320, x+w)
                c, d = max(0, y), min(240, y+h)
                if a >= b or c >= d:
                    continue
                src = np.s_[c-y:d-y, a-x:b-x]
                dst = frame[c:d, a:b]
                alpha = np.rint(coverage[src] * (256/15)).astype(np.uint32)
                result = np.zeros_like(dst)
                for shift, mask in ((0, 31), (5, 63), (11, 31)):
                    old = (dst >> shift) & mask
                    new = (((pixels[src] >> shift) & mask) * light + 128) // 256
                    result |= ((old*(256-alpha) + new*alpha + 128) // 256) << shift
                dst[:] = result
            assert frame.any()
            out.write(frame.astype("<u2").tobytes())


if __name__ == "__main__":
    with TemporaryDirectory() as tmp:
        fixture(Path(tmp))
        subprocess.run(["gcc", "-std=c11", "-O2", "-Wall", "-Wextra", "-Werror",
                        "-DTFT=1", "-DTFT_NATIVE=1", "-DTFT_COLOR=1",
                        "-Iengine", "-Iplayer", "-I"+tmp, "-fstack-usage",
                        "workshop/test/native-frame-check.c", "engine/native-frame.c",
                        "engine/tft.c", "-o", tmp+"/check"], check=True)
        subprocess.run(["./check"], cwd=tmp, check=True)
        print(next(Path(tmp).glob("*-native-frame.su")).read_text())
