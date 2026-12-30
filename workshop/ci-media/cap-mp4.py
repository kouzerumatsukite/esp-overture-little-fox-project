#!/usr/bin/env python3
"""Full-length H.264/AAC with a strict decimal 10 MB limit per MP4."""
import argparse, json, pathlib, subprocess, tempfile
from video_content import check_content
p=argparse.ArgumentParser()
p.add_argument("source"); p.add_argument("output")
p.add_argument("--ppm", action="store_true")
p.add_argument("--audio"); p.add_argument("--width", type=int, default=640)
p.add_argument("--height", type=int, default=360)
p.add_argument("--seconds",type=float)
a=p.parse_args()
def run(args): subprocess.run(args,check=True)
def probe(path):
    return json.loads(subprocess.check_output(["ffprobe","-v","error","-show_format","-show_streams","-of","json",str(path)]))
out=pathlib.Path(a.output);out.parent.mkdir(parents=True,exist_ok=True)
if a.ppm:
    if not a.audio or not a.seconds: p.error("PPM needs audio and duration")
    inputs=["-f","image2pipe","-framerate","25","-vcodec","ppm","-i",a.source,"-i",a.audio]
    duration=a.seconds
else:
    inputs=["-i",a.source]
    duration=float(probe(a.source)["format"]["duration"])
assert duration>0
limit=10_000_000
audio=48_000
for attempt,(scale,fps) in enumerate([(1,25),(.75,25),(.5,20),(.5,15)]):
    w=max(2,int(a.width*scale)//2*2);h=max(2,int(a.height*scale)//2*2)
    rate=max(20_000,int((limit*8*.90/duration-audio)*(0.85**attempt)))
    vf=f"fps={fps},scale={w}:{h}:force_original_aspect_ratio=decrease:force_divisible_by=2:flags={'neighbor' if a.ppm else 'lanczos'},pad={w}:{h}:(ow-iw)/2:(oh-ih)/2"
    with tempfile.TemporaryDirectory() as tmp:
        base=["ffmpeg","-nostdin","-v","error","-y",*inputs,"-t",str(duration),"-map","0:v:0","-vf",vf,"-c:v","libx264","-preset","medium","-pix_fmt","yuv420p","-b:v",str(rate),"-passlogfile",tmp+"/pass"]
        run([*base,"-pass","1","-an","-f","null","/dev/null"])
        run([*base,"-pass","2","-map","1:a:0" if a.ppm else "0:a:0","-c:a","aac","-ac","1","-b:a",str(audio),"-af","apad","-movflags","+faststart",str(out)])
    info=probe(out); size=out.stat().st_size
    streams={s["codec_type"]:s for s in info["streams"]}
    if "video" not in streams or "audio" not in streams: raise SystemExit("missing video or audio")
    actual=float(info["format"]["duration"])
    if abs(actual-duration)>0.20: raise SystemExit(f"duration mismatch {actual} vs {duration}")
    if abs(float(streams["video"]["duration"])-duration)>0.20: raise SystemExit("video duration mismatch")
    if size<limit:
        try:
            check_content(out)
        except Exception:
            out.unlink(missing_ok=True)
            raise
        print(f"{out}: {size:,} bytes, {actual:.3f}s, {w}x{h} @ {fps} fps")
        out.with_suffix(".json").write_text(json.dumps({"bytes":size,"duration":actual,"width":w,"height":h,"fps":fps,"limit":limit},indent=2)+"\n")
        break
else:
    out.unlink(missing_ok=True)
    raise SystemExit("Cannot meet strict 10 MB limit without truncation")
