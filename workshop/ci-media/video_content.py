"""Reject blank or frozen showcase videos, regardless of file size/duration."""
import subprocess
def check_content(path):
    # Fixed-size grayscale frames at 1 Hz, decoded from the final MP4.
    raw=subprocess.check_output(["ffmpeg","-v","error","-i",str(path),"-an",
        "-vf","fps=1,scale=64:48:flags=area,format=gray","-f","rawvideo","-"])
    n=64*48
    if not raw or len(raw)%n: raise ValueError("Invalid video content samples")
    frames=[raw[i:i+n] for i in range(0,len(raw),n)]
    # Spatial contrast avoids passing a solid nonblack color. Distinct frames
    # are required across the film, not just one startup splash.
    nonblank=[f for f in frames if max(f)-min(f)>12]
    if len(nonblank)<max(2,len(frames)//4) or len(set(nonblank))<max(2,len(frames)//10):
        raise ValueError(f"Blank/frozen video: {len(nonblank)}/{len(frames)} contrast samples, {len(set(nonblank))} distinct")
    print(f"Video content: {len(nonblank)}/{len(frames)} nonblank, {len(set(nonblank))} distinct")
