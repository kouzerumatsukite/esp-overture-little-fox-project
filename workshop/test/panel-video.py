"""Check the guest-time panel trace, then encode the actual glass with firmware audio."""
import re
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
# espemu dumps little-endian I2S words from transmitter startup onward.
# Mono PDM is sent MSB first at 160 MHz / (4 * 13). Recover the boot
# delay from the final guest tick and the continuous transmitter clock.
log = Path("media/emu.log").read_text()
end = re.search(r"end: stage app, (\d+) us virtual", log)
if not end:
    raise SystemExit("Missing emulator stop time")
words = np.memmap("panel.i2s", dtype="<u4", mode="r")
start_us = int(end[1]) - words.size * 32 * 52 / 160
if not 0 <= start_us < 3_000_000:
    raise SystemExit(f"Unexpected I2S startup time {start_us} us")
# The first panel sample is taken at 1/30 s and encoded at timestamp zero.
delay = round((start_us / 1e6 - 1/30) * 48000)
if delay < 0:
    raise SystemExit("I2S started before the first panel sample")
# Stream in chunks to bound memory on a full show. Low-pass and decimate
# before AAC encoding. Map the two bit levels symmetrically around U8 zero.
with subprocess.Popen([
    "ffmpeg", "-v", "error", "-y", "-f", "u8", "-ar", "3076923", "-ac", "1",
    "-i", "pipe:0", "-af", f"aresample=48000,adelay={delay}S,apad",
    "-t", seconds, "-f", "s16le", "panel.pcm",
], stdin=subprocess.PIPE) as decoder:
    for offset in range(0, len(words), 65536):
        chunk = words[offset:offset+65536].astype(">u4").view(np.uint8)
        decoder.stdin.write(np.unpackbits(chunk) * 254 + 1)
    decoder.stdin.close()
    if decoder.wait():
        raise SystemExit("PDM decoding failed")
pcm = np.fromfile("panel.pcm", dtype="<i2")
if len(pcm) != int(seconds)*48000 or np.std(pcm) < 32:
    raise SystemExit("Missing or silent firmware audio")
print(f"I2S startup {start_us/1000:.1f} ms, audio RMS {np.std(pcm):.1f}")
subprocess.run([
    "ffmpeg", "-v", "error", "-y", "-f", "rawvideo", "-pix_fmt", "bgra",
    "-s", f"{w}x{h}", "-framerate", "30", "-i", str(trace),
    "-f", "s16le", "-ar", "48000", "-ac", "1", "-i", "panel.pcm",
    "-c:a", "aac", "-b:a", "160k",
    "-vf", f"scale=960:{h*960//w}:flags=neighbor", "-c:v", "libx264",
    "-crf", "15", "-pix_fmt", "yuv420p", "-movflags", "+faststart",
    f"media/{panel}.mp4",
], check=True)
