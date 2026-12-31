#!/usr/bin/env python3
"""Reuse generated monochrome show data for independent firmware builds.
Only same-source, default packed-row builds may consume this CI artifact.
"""
import argparse
import hashlib
import json
import shutil
import subprocess
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
REQUIRED = {"art.c", "songs.c", "story.c", "studio.c", "cues.c", "tables.c",
            "song.h", "layers.h", "pack-mode", "player/songs.c",
            "movie_pack.c", "overture.tlfsmovie"}
# No native executables, firmware, object files or toolchains are in this artifact.
SUFFIXES = {".c", ".h", ".json", ".list", ".tlfsmovie"}

def sha(p):
    with p.open("rb") as f:
        return hashlib.file_digest(f, "sha256").hexdigest()

def source_id():
    # Track working-tree contents of all repository inputs, not mtimes or a
    # Git ref name. Ignore known generated Studio JS, not a generator input.
    names = subprocess.check_output(["git", "-C", str(ROOT), "ls-files", "-z"],
                                    text=True).split("\0")
    h = hashlib.sha256()
    for path in sorted(p for p in names if p):
        if path.startswith(("music/", "overture/", "studio/", "engine/", "player/",
                            "loader/")) or path in ("build.sh", "workshop/ci/content-bundle.py"):
            if path == "studio/overture-project.js":
                continue
            f = ROOT / path
            if not f.is_file() or f.is_symlink():
                raise ValueError(f"Missing or unexpected source input: {path}")
            h.update(path.encode() + b"\0" + bytes.fromhex(sha(f)))
    return h.hexdigest()

def allowed(path):
    return path == "pack-mode" or Path(path).suffix in SUFFIXES

def collect(root):
    files = {}
    for p in sorted(root.rglob("*")):
        if p.is_symlink():
            raise ValueError(f"Symlink in generated bundle: {p}")
        if p.is_file():
            rel = p.relative_to(root).as_posix()
            if allowed(rel):
                files[rel] = sha(p)
    if not REQUIRED <= files.keys():
        raise ValueError(f"Generated inputs missing: {sorted(REQUIRED - files.keys())}")
    if (root / "pack-mode").read_text().strip() != "1":
        raise ValueError("Only default packed-row artifacts can be shared")
    return files

def pack(src, dest):
    if dest.exists():
        raise ValueError("Bundle destination already exists")
    files = collect(src)
    dest.mkdir(parents=True)
    for rel in files:
        target = dest / rel
        target.parent.mkdir(parents=True, exist_ok=True)
        shutil.copyfile(src / rel, target)
    (dest / "manifest.json").write_text(json.dumps({"schema": 1, "source": source_id(),
        "files": files}, sort_keys=True, indent=2) + "\n")
    print(f"Prepared {len(files)} generated show files ({sum((dest/p).stat().st_size for p in files)} bytes)")

def restore(src, dest):
    if (src / "manifest.json").is_symlink():
        raise ValueError("Symlink in generated manifest")
    manifest = json.loads((src / "manifest.json").read_text())
    if manifest.get("schema") != 1 or manifest.get("source") != source_id():
        raise ValueError("Generated content doesn't match current source")
    # Verify actual file inventory (manifest itself isn't content).
    files = collect(src)
    files.pop("manifest.json", None)
    if files != manifest.get("files"):
        raise ValueError("Generated content digest/inventory mismatch")
    for rel in files:
        target = dest / rel
        target.parent.mkdir(parents=True, exist_ok=True)
        if target.is_symlink():
            raise ValueError(f"Refusing generated output symlink: {target}")
        shutil.copyfile(src / rel, target)
    print(f"Reused {len(files)} verified generated show files")

if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("command", choices=["pack", "restore"])
    p.add_argument("source", type=Path)
    p.add_argument("destination", type=Path)
    args = p.parse_args()
    try:
        (pack if args.command == "pack" else restore)(args.source, args.destination)
    except (ValueError, OSError, KeyError, subprocess.CalledProcessError) as e:
        p.exit(2, f"content-bundle: {e}\n")
