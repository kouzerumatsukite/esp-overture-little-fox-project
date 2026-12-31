import pathlib, subprocess, tempfile
from video_content import check_content
with tempfile.TemporaryDirectory() as tmp:
    for source,good in [("color=c=black:s=128x64:r=25",False),("testsrc2=s=128x64:r=25",True)]:
        out=pathlib.Path(tmp)/"test.mp4"
        subprocess.run(["ffmpeg","-v","error","-y","-f","lavfi","-i",source,"-t","5","-c:v","libx264",str(out)],check=True)
        try:
            check_content(out)
        except ValueError:
            assert not good
        else:
            assert good
print("Blank video refused; animated test pattern accepted.")
