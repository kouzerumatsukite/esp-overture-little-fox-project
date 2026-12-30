#!/usr/bin/env python3
"""Compare all sampling modes on a fixed 29.952ms reference budget.
Do not invent missing runs or treat deadline pressure as actual frame skips.
"""
import csv
import json
import pathlib
import re
import sys
import numpy as np
import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt

root, out = map(pathlib.Path, sys.argv[1:])
out.mkdir(parents=True, exist_ok=True)
screens = ("ssd1306", "st7735", "ili9341")
modes = ("nearest", "bilinear", "aa", "both")
colors = ("#777777", "#2878b5", "#24a47c", "#d98025")
data, missing = {}, []
for screen in screens:
    for mode in modes:
        folder = root / f"esp8266-frame-profile-{screen}-{mode}"
        p = folder / "profile" / "summary.json"
        if not p.is_file():
            missing.append(f"{screen}/{mode}")
            continue
        d = json.loads(p.read_text())
        if d["screen"] != screen or d["frames"] <= 0:
            raise ValueError(f"Unexpected profile identity: {p}")
        d["sampling"] = mode
        uart = (folder / "uart.txt").read_text(errors="replace")
        # These UART counters cover the entire emulator run including tail margin.
        gaps = re.findall(r"\bgaps (\d+)", uart)
        late = re.findall(r"\((\d+) late\)", uart)
        d["reported_audio_gaps_run"] = sum(map(int, gaps)) if gaps else None
        d["reported_oled_late_planes_run"] = sum(map(int, late)) if screen == "ssd1306" and late else None
        d["over_budget_pct"] = 100*d["over_budget_frames"]/d["frames"]
        data[screen,mode] = d

rows = []
for (screen,mode), d in data.items():
    b = data.get((screen,"nearest"))
    if b and (b["show_ms"], b["budget_cycles"]) != (d["show_ms"], d["budget_cycles"]):
        raise ValueError(f"Inconsistent duration or budget: {screen}/{mode}")
    stage = d["mean_stage_pct"]
    rows.append(dict(screen=screen,sampling=mode,frames=d["frames"],
        pictures_per_s=d["pictures_per_s"],mean_pct=d["mean_pct"],
        p95_pct=d["p95_pct"],peak_pct=d["peak_pct"],over_budget_frames=d["over_budget_frames"],
        over_budget_pct=round(d["over_budget_pct"],3),
        render_pct=stage["render"],audio_pct=stage["audio"],display_pct=stage["display"],
        render_multiplier=round(stage["render"]/b["mean_stage_pct"]["render"],3) if b and b["mean_stage_pct"]["render"] else None,
        mean_delta_pp=round(d["mean_pct"]-b["mean_pct"],3) if b else None,
        timestamp_reversals=d["timestamp_reversals"],
        reported_audio_gaps_run=d["reported_audio_gaps_run"],
        reported_oled_late_planes_run=d["reported_oled_late_planes_run"]))
(out/"comparison.json").write_text(json.dumps({"runs":rows,"missing":missing},indent=2)+"\n")
if rows:
    with (out/"comparison.csv").open("w") as f:
        w=csv.DictWriter(f,fieldnames=list(rows[0]));w.writeheader();w.writerows(rows)

for screen in screens:
    available=[(mode,color,data[screen,mode]) for mode,color in zip(modes,colors) if (screen,mode) in data]
    if not available: continue
    # Each trace has its own actual frame times. Bin into one-second intervals
    # so uncapped TFTs with different frame counts can be compared fairly.
    fig, (ax,bx,cx) = plt.subplots(3,1,figsize=(16,10),sharex=True)
    for mode,color,d in available:
        p=root/f"esp8266-frame-profile-{screen}-{mode}"/"profile"/"frame-cpu.csv"
        r=np.genfromtxt(p,delimiter=",",names=True)
        t=r["timeline_ms"]/1000
        total=r["total_pct"]
        render=r["render_pct"]
        n=int(np.ceil(d["show_ms"]/1000))
        index=np.minimum(t.astype(int),n-1)
        counts=np.bincount(index,minlength=n)
        peak=np.full(n,-np.inf);np.maximum.at(peak,index,total)
        peak[counts==0]=np.nan
        avg_render=np.divide(np.bincount(index,weights=render,minlength=n),counts,out=np.full(n,np.nan),where=counts>0)
        ax.plot(np.arange(n),peak,label=mode,color=color,lw=1)
        bx.plot(np.arange(n),avg_render,label=mode,color=color,lw=1)
        # Ignore incomplete last bin in the throughput plot.
        cx.step(np.arange(n-1),counts[:-1],where="post",label=mode,color=color,lw=1)
    ax.axhline(100,color="red",ls="--",label="100% reference budget")
    cx.axhline(1000/29.952,color="gray",ls="--",label="33.39 FPS reference")
    ax.set_ylabel("Peak budget / second (%)")
    bx.set_ylabel("Mean render budget (%)")
    cx.set_ylabel("Submitted pictures / s");cx.set_xlabel("Show time (s)")
    for a in (ax,bx,cx): a.grid(alpha=.2);a.legend(ncol=5,loc="upper right")
    fig.suptitle(f"{screen.upper()} — nearest vs bilinear vs 2×2 AA vs both\n29.952 ms reference; display wait included, not exclusive CPU or physical frame skips")
    fig.tight_layout()
    fig.savefig(out/f"{screen}-filter-timeline.png",dpi=150)
    fig.savefig(out/f"{screen}-filter-timeline.svg")
    plt.close(fig)

# Compact side-by-side stage cost and over-budget fraction, without hiding missing data.
fig,axes=plt.subplots(2,1,figsize=(14,8))
x=np.arange(len(screens)*len(modes))
for i,(screen,mode) in enumerate((s,m) for s in screens for m in modes):
    d=data.get((screen,mode))
    if d is None:
        axes[0].text(i,5,"missing",rotation=90,ha="center",fontsize=8)
        continue
    bottom=0
    for stage,color in zip(("render","audio","display"),("#2878b5","#24a47c","#d9a441")):
        v=d["mean_stage_pct"][stage]
        axes[0].bar(i,v,bottom=bottom,color=color,label=stage if i==0 else None)
        bottom+=v
    axes[0].plot(i,d["p95_pct"],"k_",markersize=12)
    axes[0].plot(i,d["peak_pct"],"k^",markersize=4)
    axes[1].bar(i,d["over_budget_pct"],color=colors[modes.index(mode)])
axes[0].axhline(100,color="red",ls="--",label="100%")
axes[0].set_ylabel("Mean budget (%); — p95, ▲ peak")
axes[0].legend()
axes[1].set_ylabel("Over-budget submissions (%)")
for a in axes:
    a.set_xticks(x,[f"{s}\n{m}" for s in screens for m in modes],fontsize=8)
    a.grid(axis="y",alpha=.2)
fig.tight_layout();fig.savefig(out/"filter-comparison.png",dpi=150);fig.savefig(out/"filter-comparison.svg")
plt.close(fig)
print(json.dumps({"completed":len(rows),"missing":missing},indent=2))
if missing:
    raise SystemExit("Incomplete comparison: "+", ".join(missing))
