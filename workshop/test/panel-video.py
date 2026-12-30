"""Check the guest-time panel trace, then encode the actual glass without audio."""
import subprocess
import sys
from pathlib import Path

import numpy as np

panel, seconds = sys.argv[1:]
w, h = {"ili9341": (320, 240), "st7735": (160, 128)}[panel]
count = 30 * int(seconds)
trace = Path("panel.bgra")
if trace.stat().st_size != count * h * w * 4:
    raise SystemExit("Incomplete TFT capture")
frames = np.memmap(trace, dtype=np.uint8, mode="r", shape=(count, h, w, 4))
scale = w // 160
x, y = (w - 128 * scale) // 2, h // 2 - 16 * scale
# Skip boot noise and the monochrome scroller. Check for moving chromatic art.
art = frames[90::15, y:y+48*scale, x:x+128*scale, :3]
if not np.any((np.ptp(art, axis=3) > 90).mean(axis=(1, 2)) > .01):
    raise SystemExit("No saturated artwork after startup")
if not np.any(art[1:] != art[:-1]):
    raise SystemExit("Frozen panel")
margin = (h - 64 * scale) // 2
if not frames[-1, :margin, :, :3].any():
    raise SystemExit("Missing FPS monitor")
subprocess.run([
    "ffmpeg", "-v", "error", "-y", "-f", "rawvideo", "-pix_fmt", "bgra",
    "-s", f"{w}x{h}", "-framerate", "30", "-i", str(trace),
    "-vf", f"scale=960:{h*960//w}:flags=neighbor", "-c:v", "libx264",
    "-crf", "15", "-pix_fmt", "yuv420p", "-movflags", "+faststart",
    f"media/{panel}.mp4",
], check=True)
