import sys,re,pathlib
import numpy as np
import matplotlib
matplotlib.use('Agg')
import matplotlib.pyplot as plt
out=pathlib.Path(sys.argv[2]);out.mkdir(parents=True,exist_ok=True)
r=np.array([tuple(map(int,m.groups())) for m in re.finditer(r'^FP,(\d+),(\d+),(\d+),(\d+),(\d+),(\d+),(\d+)\s*$',pathlib.Path(sys.argv[1]).read_text(errors='replace'),re.M)],dtype=np.int64)
# The demo repeats after its last beat; keep exactly the first full show.
# Check continuity before cropping so a dropped UART record cannot be hidden.
duration=int(sys.argv[3])
screen=sys.argv[4] if len(sys.argv)>4 else "ssd1306"
tft=screen!="ssd1306"
label=screen.upper()
if r.ndim!=2 or len(r)==0 or r[0,0]!=0 or np.any(np.diff(r[:,0])!=1) or np.any(r[:,6]<=0) or np.any(r[:,2]>r[:,5]):
    raise SystemExit('Missing or invalid frame telemetry')
if tft and np.any(r[:,2:5].sum(1)>r[:,5]):
    raise SystemExit('TFT stage counters overlap or exceed the measured loop')
# A TFT may read an older Sync-ring entry when there are fewer than two queued
# audio blocks ahead. Only a jump from the end of the full show to its beginning
# is a replay boundary; keep and report smaller reversals instead of losing frames.
wraps=np.flatnonzero((r[:-1,1]>=duration-1000)&(r[1:,1]<1000))
end=int(wraps[0]+1) if len(wraps) else len(r)
ignored=len(r)-end
r=r[:end]
if r[0,1]>100 or r[:,1].max()<duration-100 or r[:,1].max()>duration:
    raise SystemExit(f'Incomplete first show: {r[0,1]}–{r[-1,1]} ms (expected 0–{duration})')
if ignored: print(f'Ignoring {ignored} frames from the next show')
back=np.diff(r[:,1]); backwards=int(np.count_nonzero(back<0))
max_back=int(max(0,-back.min())) if len(back) else 0
# Keep the true sampled scene time in the CSV. The plot uses its monotone envelope
# so the curve is in submitted-frame order, not shuffled/sorted by stale timestamps.
timeline=np.maximum.accumulate(r[:,1])
t=timeline/1000;p=r[:,2:5]*100/r[:,6,None];s=p.sum(1)
np.savetxt(out/'frame-cpu.csv',np.column_stack((r,p,s,timeline)),delimiter=',',header='frame,time_ms,render_cycles,audio_cycles,display_cycles,elapsed_cycles,budget_cycles,render_pct,audio_pct,display_pct,total_pct,timeline_ms',comments='',fmt='%.6f')
fig,ax=plt.subplots(figsize=(16,6));ax.stackplot(t,*p.T,labels=['Render' if tft else 'Render + quantize','Audio','SPI service + blocked submit' if tft else 'OLED polling'],alpha=.8);ax.plot(t,s,color='black',lw=.5,label='Total measured');ax.axhline(100,color='red',ls='--',label='29.952 ms frame budget');ax.set(xlabel='Approximate show time (s; monotone envelope)' if backwards else 'Show time (s)',ylabel='Frame budget used (%)',title=f'Overture — ESP8266 {label} CPU per frame (33.39 fps budget)',xlim=(0,t[-1]),ylim=(0,max(110,s.max()*1.05)));ax.legend();ax.grid(alpha=.2);fig.tight_layout();fig.savefig(out/'frame-cpu.png',dpi=160);fig.savefig(out/'frame-cpu.svg')
summary=f'{len(r)} frames; {t[0]:.3f}–{t[-1]:.3f}s; mean {s.mean():.2f}%; p95 {np.percentile(s,95):.2f}%; peak {s.max():.2f}% at {t[s.argmax()]:.3f}s; over budget {sum(s>100)}'
if backwards:
    summary += f"; {backwards} scene timestamp reversals (max {max_back} ms); chronological plot uses monotone envelope"
if tft:
    summary += f"; submitted pictures/s {len(r)/(t[-1]-t[0]):.2f}; mean render {p[:,0].mean():.2f}%; audio {p[:,1].mean():.2f}%; SPI/blocked {p[:,2].mean():.2f}%; slowest loop {r[:,5].max()/160000:.2f} ms"
print(summary);(out/'summary.txt').write_text(summary+'\n')
# The same numbers for scripts (workshop/baseline), plus the deepest stack when the build printed STACK lines.
import json
stack=[tuple(map(int,m.groups())) for m in re.finditer(r'^STACK,(\d+),(\d+)\s*$',pathlib.Path(sys.argv[1]).read_text(errors='replace'),re.M)]
pct=lambda q: round(float(np.percentile(s,q)),3)
info={'screen':screen,'frames':int(len(r)),'ignored_next_show_frames':int(ignored),'show_ms':duration,
      'first_s':round(float(t[0]),3),'last_s':round(float(t[-1]),3),'budget_cycles':int(r[0,6]),
      'mean_pct':round(float(s.mean()),3),'p50_pct':pct(50),'p95_pct':pct(95),'p99_pct':pct(99),'peak_pct':round(float(s.max()),3),
      'peak_at_s':round(float(t[s.argmax()]),3),'over_budget_frames':int(np.sum(s>100)),
      'timestamp_reversals':backwards,'max_reversal_ms':max_back,
      'mean_stage_pct':{'render':round(float(p[:,0].mean()),3),'audio':round(float(p[:,1].mean()),3),'display':round(float(p[:,2].mean()),3)},
      'slowest_loop_ms':round(float(r[:,5].max())/160000,3),
      'pictures_per_s':round(len(r)/(t[-1]-t[0]),3) if t[-1]>t[0] else None,
      'stack_peak_bytes':max(x[0] for x in stack) if stack else None,
      'stack_untouched_bytes':min(x[1] for x in stack) if stack else None,'stack_reports':len(stack)}
(out/'summary.json').write_text(json.dumps(info,indent=1)+'\n')
