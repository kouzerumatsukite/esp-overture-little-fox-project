#!/usr/bin/env python3
"""Host regression for shared emulator fixture composition (no board I/O)."""
import argparse
import hashlib
import importlib.util
import json
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[2]
HELPER = ROOT / "loader/tools/shared-fixture.py"
spec = importlib.util.spec_from_file_location("shared_fixture", HELPER)
helper = importlib.util.module_from_spec(spec)
spec.loader.exec_module(helper)


def run(*args, ok=True):
    p = subprocess.run([sys.executable, str(HELPER), *map(str, args)], capture_output=True, text=True)
    assert (p.returncode == 0) == ok, p.stdout + p.stderr
    return p


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--provision", type=Path, required=True)
    parser.add_argument("--movie", type=Path, required=True)
    args = parser.parse_args()
    provision, movie = args.provision.resolve(), args.movie.resolve()
    layout = helper.read_layout(helper.DEFAULT_LAYOUT)
    with tempfile.TemporaryDirectory(prefix="shared-fixture-check-") as temp:
        work = Path(temp)
        fixture = work / "fixture"
        run("prepare", "--provision", provision, "--movie", movie, "--out", fixture)
        baseline = {p.name: hashlib.sha256(p.read_bytes()).digest() for p in fixture.iterdir()}

        def compose(fw, name, chosen_movie=movie, chosen_fixture=fixture, chosen_layout=None, ok=True):
            out = work / (name + "-flash.bin")
            extra = ("--layout", chosen_layout) if chosen_layout else ()
            run(*extra, "compose", "--fixture", chosen_fixture, "--movie", chosen_movie,
                "--firmware", fw, "--out", out, ok=ok)
            assert out.exists() == ok, f"unexpected output: {out}"
            return out

        # Three distinct firmware payloads, including the precise cache boundary.
        for i, n in enumerate((4097, layout["FW_END"] // 2, layout["FW_END"])):
            fw = work / f"fw-{i}.bin"
            fw.write_bytes(bytes((j * 37 + i * 13 + (j >> 8)) & 255 for j in range(n)))
            prefix = work / f"original-{i}"
            subprocess.run([str(provision), "--out", str(prefix), "--file", str(movie),
                            "--firmware", str(fw)], check=True, stdout=subprocess.DEVNULL)
            merged = compose(fw, f"merged-{i}")
            assert merged.read_bytes() == Path(f"{prefix}-flash.bin").read_bytes()
            assert (fixture / "cache.bin").read_bytes() == Path(f"{prefix}-cache.bin").read_bytes()
            assert (fixture / "littlefs.bin").read_bytes() == Path(f"{prefix}-littlefs.bin").read_bytes()

        too_big = work / "oversize.bin"
        too_big.write_bytes(b"\xff" * (layout["FW_END"] + 1))
        compose(too_big, "too-big", ok=False)
        empty = work / "empty.bin"
        empty.write_bytes(b"")
        compose(empty, "empty", ok=False)
        wrong_movie = work / "wrong.tlfsmovie"
        bad = bytearray(movie.read_bytes())
        bad[-1] ^= 1
        wrong_movie.write_bytes(bad)
        compose(fw, "wrong-movie", chosen_movie=wrong_movie, ok=False)

        for part in ("cache.bin", "littlefs.bin"):
            damaged = work / f"damaged-{part}"
            shutil.copytree(fixture, damaged)
            p = damaged / part
            data = bytearray(p.read_bytes())
            data[100] ^= 1
            p.write_bytes(data)
            compose(fw, f"damaged-{part}", chosen_fixture=damaged, ok=False)

        bad_manifest = work / "bad-manifest"
        shutil.copytree(fixture, bad_manifest)
        p = bad_manifest / "manifest.json"
        m = json.loads(p.read_text())
        m["layout"]["FW_END"] += layout["SECTOR"]
        p.write_text(json.dumps(m))
        compose(fw, "bad-manifest", chosen_fixture=bad_manifest, ok=False)

        # A layout change (even if valid) and a physically overlapping one both reject.
        for name, offset in (("changed", layout["FS_START"] + layout["SECTOR"]),
                             ("overlap", layout["CACHE_END"] - layout["SECTOR"])):
            header = work / f"{name}.h"
            text = helper.DEFAULT_LAYOUT.read_text()
            import re
            text = re.sub(r"(?m)^#define TLFS_LAYOUT_FS_START[^\n]*",
                          f"#define TLFS_LAYOUT_FS_START 0x{offset:x}u", text)
            header.write_text(text)
            compose(fw, name, chosen_layout=header, ok=False)

        assert baseline == {p.name: hashlib.sha256(p.read_bytes()).digest() for p in fixture.iterdir()}
        print("Shared fixture: 3 exact 4 MiB flash comparisons, 8 rejects, fixture unchanged")


if __name__ == "__main__":
    main()
