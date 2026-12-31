#!/usr/bin/env python3
"""Exercise content reuse and fail-closed handling of stale or damaged inputs."""
import json
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

helper = Path(__file__).with_name("content-bundle.py")
bundle = Path(sys.argv[1]).resolve()
def run(src, dst, ok):
    proc = subprocess.run([sys.executable, str(helper), "restore", str(src), str(dst)],
                          capture_output=True, text=True)
    if (proc.returncode == 0) != ok:
        raise AssertionError(proc.stdout + proc.stderr)
with tempfile.TemporaryDirectory() as tmp:
    tmp = Path(tmp)
    copied = tmp / "bundle"
    shutil.copytree(bundle, copied)
    out = tmp / "out"
    run(copied, out, True)
    manifest = json.loads((copied / "manifest.json").read_text())
    for name in manifest["files"]:
        assert (copied / name).read_bytes() == (out / name).read_bytes(), name
    (copied / "tables.c").write_bytes((copied / "tables.c").read_bytes() + b"\n")
    run(copied, tmp / "damaged", False)
    shutil.copyfile(bundle / "tables.c", copied / "tables.c")
    manifest["source"] = "0" * 64
    (copied / "manifest.json").write_text(json.dumps(manifest))
    run(copied, tmp / "stale", False)
    shutil.copyfile(bundle / "manifest.json", copied / "manifest.json")
    (copied / "layers.h").unlink()
    run(copied, tmp / "missing", False)
print("Shared content: exact restore, damaged/stale/missing inputs rejected")
