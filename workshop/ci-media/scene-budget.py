#!/usr/bin/env python3
"""Scene labels and deadline pressure, plus separate submitted-picture counts."""
import csv,json,pathlib,re,sys
import numpy as np
import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt
out=pathlib.Path(sys.argv[1]); movie=pathlib.Path(sys.argv[2]); uart=pathlib.Path(sys.argv[3]).read_text(errors="replace")
rows=np.genfromtxt(out/"frame-cpu.csv",delimiter=",",names=True)
summary=json.loads((out/"summary.json").read_text())
show=json.loads((movie/"show.json").read_text()); art=json.loads((movie/"art.json").read_text())
beats=np.asarray(art["beats"]["ms"],dtype=float)*art["beats"]["step"]/1000
def sec(v): return float(np.interp(v/256,np.arange(len(beats)),beats))
scenes=[]
for i,q in enumerate(show["story"]["shows"]):
    if i>=len(show["played"]): break
    idx=show["played"][i]["scene"]
    scenes.append((sec(q[0]),sec(q[1]),show["scenes"][idx].get("name",f"Scene {idx}")))
t=rows["timeline_ms"]/1000
total=rows["total_pct"]
fig,(ax,bx)=plt.subplots(2,1,figsize=(18,8),sharex=True,gridspec_kw={"height_ratios":[3,1]})
ax.stackplot(t,rows["render_pct"],rows["audio_pct"],rows["display_pct"],labels=["Render","Audio","Display service / wait"],alpha=.78)
ax.plot(t,total,color="black",lw=.5,label="Measured work/service")
ax.axhline(100,color="red",ls="--",label="100% = one 29.952 ms target frame")
ax.fill_between(t,100,total,where=total>100,color="red",alpha=.35)
ax.set_ylabel("Frame budget (%)");ax.legend(loc="upper right",ncol=2);ax.grid(alpha=.2)
edges=np.arange(0,np.ceil(summary["show_ms"]/1000)+1)
counts,_=np.histogram(t,bins=edges);over,_=np.histogram(t[total>100],bins=edges)
bx.step(edges[:-1],counts,where="post",label="Submitted pictures per second")
bx.step(edges[:-1],over,where="post",label="Over-budget submissions/s",color="red")
bx.axhline(1000/29.952,ls="--",color="gray",label="Reference cadence")
bx.set_ylabel("Count / s");bx.set_xlabel("Movie time (s)");bx.legend(loc="upper right",ncol=3);bx.grid(alpha=.2)
for i,(start,end,name) in enumerate(scenes):
    if end<=start: continue
    for axis in (ax,bx):
        axis.axvspan(start,end,color="gray",alpha=.055 if i%2 else .0)
        axis.axvline(start,color="gray",lw=.5,alpha=.5)
    ax.text((start+end)/2,.98,name,transform=ax.get_xaxis_transform(),rotation=90,va="top",ha="center",fontsize=7)
ax.set_xlim(0,summary["show_ms"]/1000)
fig.suptitle(f"{summary['screen'].upper()} — full show, {summary['over_budget_frames']} submissions over budget (not a direct frame-skip count)")
fig.tight_layout();fig.savefig(out/"scene-budget.png",dpi=140);fig.savefig(out/"scene-budget.svg")
with (out/"per-second.csv").open("w") as f:
    w=csv.writer(f);w.writerow(["start_s","submitted_pictures","over_budget_submissions"]);w.writerows(zip(edges[:-1],counts,over))
summary["reported_audio_gaps"]=sum(map(int,re.findall(r"gaps (\d+)",uart)))
summary["reported_oled_late_planes"]=sum(map(int,re.findall(r"\((\d+) late\)",uart))) if summary["screen"]=="ssd1306" else None
summary["scene_ranges"]=[{"start_s":s,"end_s":e,"name":n} for s,e,n in scenes]
(out/"scene-summary.json").write_text(json.dumps(summary,indent=2)+"\n")
