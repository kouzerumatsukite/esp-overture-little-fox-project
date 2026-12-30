#!/usr/bin/env python3
"""Approximate audio from actual 64-bit PDM samples emitted by I2S."""
import numpy as np, pathlib, re, sys, wave
raw,log,out,seconds=sys.argv[1:]
log=pathlib.Path(log).read_text(errors="replace")
m=re.search(r"TLFS_I2S_START_US=(\d+)",log)
if not m: raise SystemExit("No I2S start timestamp")
b=np.fromfile(raw,dtype=np.uint8)
if len(b)<8: raise SystemExit("No I2S samples")
lut=np.array([i.bit_count() for i in range(256)],dtype=np.uint8)
density=lut[b[:len(b)//8*8]].reshape(-1,8).sum(axis=1)
pcm=((density.astype(np.int32)-32)*1023).astype("<i2")
rate=48077
lead=round(int(m[1])*rate/1e6); total=round(float(seconds)*rate)
if lead>=total or len(pcm)+lead<total-rate//4:
    raise SystemExit("I2S capture is incomplete")
with wave.open(out,"wb") as w:
    w.setnchannels(1);w.setsampwidth(2);w.setframerate(rate)
    w.writeframes(np.zeros(lead,dtype="<i2").tobytes())
    w.writeframes(pcm[:max(0,total-lead)].tobytes())
    w.writeframes(np.zeros(max(0,total-lead-len(pcm)),dtype="<i2").tobytes())
print(f"I2S: {len(pcm)} samples, initial offset {lead/rate:.6f}s")
