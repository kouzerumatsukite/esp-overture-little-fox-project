#!/usr/bin/env python3
"""Build and reuse the shared read-only TLFS fixture. Emulator files only."""
import argparse
import ast
import hashlib
import json
from pathlib import Path
import re
import shutil
import subprocess
import tempfile

DEFAULT_LAYOUT = Path(__file__).resolve().parents[2] / "engine/tlfs-layout.h"
NAMES = ("FLASH_BYTES", "SECTOR", "FW_END", "CACHE_START", "DATA_START",
         "CACHE_END", "FS_START", "FS_END", "PACK_MAX")


def check(ok, message):
    if not ok:
        raise ValueError(message)


def read_layout(path):
    definitions = dict(re.findall(
        r"^#define\s+(TLFS_LAYOUT_\w+)\s+(.+)$",
        path.read_text(), re.MULTILINE))
    def value(name, visiting=()):
        check(name in definitions and name not in visiting, f"unresolved layout: {name}")
        # Interpret only the small integer-expression grammar in our C header.
        expr = re.sub(r"\b(0[xX][0-9a-fA-F]+|[0-9]+)[uUlL]+\b", r"\1", definitions[name])
        def calculate(node):
            if isinstance(node, ast.Constant) and type(node.value) is int:
                return node.value
            if isinstance(node, ast.Name):
                return value(node.id, (*visiting, name))
            if isinstance(node, ast.BinOp):
                if isinstance(node.op, ast.Add):
                    return calculate(node.left) + calculate(node.right)
                if isinstance(node.op, ast.Sub):
                    return calculate(node.left) - calculate(node.right)
            raise ValueError(f"unsupported layout expression: {expr}")
        return calculate(ast.parse(expr.strip(), mode="eval").body)
    layout = {k: value("TLFS_LAYOUT_" + k) for k in NAMES}
    f, sector, fw, cache, data, end, fs, fs_end, cap = (layout[k] for k in NAMES)
    check(0 < sector <= fw == cache < data < end <= fs < fs_end <= f <= 64 * 1024 * 1024,
          "invalid or overlapping TLFS layout")
    check(sector & (sector - 1) == 0 and all(x % sector == 0 for x in (f, fw, cache, data, end, fs, fs_end)),
          "unaligned TLFS layout")
    check(data == cache + sector and cap == end - data, "inconsistent cache layout")
    return layout


def bounded_read(path, limit):
    with path.open("rb") as f:
        data = f.read(limit + 1)
    check(len(data) <= limit, f"input exceeds bounds: {path}")
    return data


def digest(data):
    return hashlib.sha256(data).hexdigest()


def movie_bytes(movie, layout):
    data = bounded_read(movie, layout["PACK_MAX"])
    check(len(data) >= 64 and len(data) % 4 == 0, "invalid movie length")
    return data


def make_flash(layout, firmware, cache, fs, movie):
    check(len(firmware) <= layout["FW_END"], "firmware reaches into cache")
    check(len(cache) == layout["CACHE_END"] - layout["CACHE_START"], "incorrect cache size")
    check(len(fs) == layout["FS_END"] - layout["FS_START"], "incorrect LittleFS size")
    offset = layout["DATA_START"] - layout["CACHE_START"]
    check(cache[offset:offset + len(movie)] == movie, "cache movie mismatch")
    image = bytearray(b"\xff" * layout["FLASH_BYTES"])
    image[:len(firmware)] = firmware
    image[layout["CACHE_START"]:layout["CACHE_END"]] = cache
    image[layout["FS_START"]:layout["FS_END"]] = fs
    return image


def prepare(args):
    layout = read_layout(args.layout)
    movie = movie_bytes(args.movie, layout)
    args.out.parent.mkdir(parents=True, exist_ok=True)
    check(not args.out.exists(), "fixture output directory already exists")
    with tempfile.TemporaryDirectory(prefix=".shared-fixture-", dir=args.out.parent) as work:
        work = Path(work)
        prefix = work / "ready"
        subprocess.run([str(args.provision.resolve()), "--out", str(prefix),
                        "--file", str(args.movie.resolve())], check=True)
        cache = bounded_read(work / "ready-cache.bin", layout["CACHE_END"] - layout["CACHE_START"])
        fs = bounded_read(work / "ready-littlefs.bin", layout["FS_END"] - layout["FS_START"])
        # Confirm this producer uses the declared layout, including erased gaps.
        original = bounded_read(work / "ready-flash.bin", layout["FLASH_BYTES"])
        check(original == make_flash(layout, b"", cache, fs, movie), "provisioner flash layout mismatch")
        fixture = work / "fixture"
        fixture.mkdir()
        files = {"cache.bin": cache, "littlefs.bin": fs}
        for name, data in files.items():
            (fixture / name).write_bytes(data)
        (fixture / "manifest.json").write_text(json.dumps({
            "schema": 1, "layout": layout, "movie": {"size": len(movie), "sha256": digest(movie)},
            "partitions": {name: {"size": len(data), "sha256": digest(data)}
                           for name, data in files.items()},
        }, indent=2, sort_keys=True) + "\n")
        shutil.move(str(fixture), args.out)
    print(f"Shared TLFS fixture prepared: {args.out} ({len(cache) + len(fs)} bytes plus manifest)")


def compose(args):
    layout = read_layout(args.layout)
    manifest = json.loads(bounded_read(args.fixture / "manifest.json", 65536))
    check(manifest.get("schema") == 1 and manifest.get("layout") == layout,
          "fixture layout/schema mismatch")
    movie = movie_bytes(args.movie, layout)
    check(manifest.get("movie") == {"size": len(movie), "sha256": digest(movie)},
          "fixture does not match the supplied movie")
    firmware = bounded_read(args.firmware, layout["FW_END"])
    check(len(firmware) > 0, "empty firmware")
    payloads = {}
    for name, limit in (("cache.bin", layout["CACHE_END"] - layout["CACHE_START"]),
                        ("littlefs.bin", layout["FS_END"] - layout["FS_START"])):
        data = bounded_read(args.fixture / name, limit)
        check(len(data) == limit and manifest["partitions"].get(name) ==
              {"size": len(data), "sha256": digest(data)}, f"fixture partition mismatch: {name}")
        payloads[name] = data
    image = make_flash(layout, firmware, payloads["cache.bin"], payloads["littlefs.bin"], movie)
    # Never overwrite source firmware, movie, or a fixture component.
    inputs = [args.firmware, args.movie, args.fixture / "manifest.json",
              args.fixture / "cache.bin", args.fixture / "littlefs.bin", args.layout]
    check(args.out.resolve() not in {p.resolve() for p in inputs}, "output overlaps an input")
    args.out.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(prefix=".compose-", dir=args.out.parent) as work:
        target = Path(work) / "flash.bin"
        target.write_bytes(image)
        target.replace(args.out)
    print(f"Emulator flash composed: {args.out} ({len(image)} bytes, shared TLFS partitions)")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--layout", type=Path, default=DEFAULT_LAYOUT, help=argparse.SUPPRESS)
    commands = parser.add_subparsers(dest="command", required=True)
    prep = commands.add_parser("prepare")
    prep.add_argument("--provision", type=Path, required=True)
    prep.add_argument("--movie", type=Path, required=True)
    prep.add_argument("--out", type=Path, required=True)
    comp = commands.add_parser("compose")
    comp.add_argument("--fixture", type=Path, required=True)
    comp.add_argument("--movie", type=Path, required=True)
    comp.add_argument("--firmware", type=Path, required=True)
    comp.add_argument("--out", type=Path, required=True)
    args = parser.parse_args()
    try:
        (prepare if args.command == "prepare" else compose)(args)
    except (OSError, ValueError, KeyError, TypeError, AttributeError, SyntaxError, subprocess.CalledProcessError) as e:
        parser.exit(1, f"shared-fixture: {e}\n")


if __name__ == "__main__":
    main()
