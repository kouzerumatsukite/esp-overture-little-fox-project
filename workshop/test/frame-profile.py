import sys,re,csv,pathlib
import numpy as np
import matplotlib
matplotlib.use('Agg')
import matplotlib.pyplot as plt
out=pathlib.Path(sys.argv[2]);out.mkdir(parents=True,exist_ok=True)
r=np.array([tuple(map(int,m.groups())) for m in re.finditer(r'^FP,(\d+),(\d+),(\d+),(\d+),(\d+),(\d+),(\d+)\s*$',pathlib.Path(sys.argv[1]).read_text(errors='replace'),re.M)],dtype=np.int64)
if len(r)<5000 or np.any(np.diff(r[:,0])!=1) or np.any(np.diff(r[:,1])<0):raise SystemExit('Incomplete or invalid frame telemetry')
t=r[:,1]/1000;p=r[:,2:5]*100/r[:,6,None];s=p.sum(1)
np.savetxt(out/'frame-cpu.csv',np.column_stack((r,p,s)),delimiter=',',header='frame,time_ms,render_cycles,audio_cycles,display_cycles,render_elapsed_cycles,budget_cycles,render_pct,audio_pct,display_pct,total_pct',comments='',fmt='%.6f')
fig,ax=plt.subplots(figsize=(16,6));ax.stackplot(t,*p.T,labels=['Render + quantize','Audio','OLED polling'],alpha=.8);ax.plot(t,s,color='black',lw=.5,label='Total measured');ax.axhline(100,color='red',ls='--',label='Frame budget');ax.set(xlabel='Show time (s)',ylabel='Frame budget used (%)',title='Overture — ESP8266 CPU per frame',xlim=(0,t[-1]),ylim=(0,max(110,s.max()*1.05)));ax.legend();ax.grid(alpha=.2);fig.tight_layout();fig.savefig(out/'frame-cpu.png',dpi=160);fig.savefig(out/'frame-cpu.svg')
summary=f'{len(r)} frames; {t[0]:.3f}–{t[-1]:.3f}s; mean {s.mean():.2f}%; p95 {np.percentile(s,95):.2f}%; peak {s.max():.2f}% at {t[s.argmax()]:.3f}s; over budget {sum(s>100)}'
print(summary);(out/'summary.txt').write_text(summary+'\n')
