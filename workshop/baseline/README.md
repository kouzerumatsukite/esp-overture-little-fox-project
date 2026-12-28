# Measured baselines

`r0/` is the R0 baseline of [ROADMAP.md](../../ROADMAP.md): the overture as main builds it, measured by
`.github/workflows/baseline.yml`. Every later milestone is compared against these numbers.

- `r0/baseline.json`: revision, tools, and for each screen the shipped image (sizes, SHA-256, IRAM, DRAM,
  mapped flash left, code against asset/song/timeline bytes), the profile image, the full-show frame profile
  (mean, p50/p95/p99, peak, frames over budget, deepest stack) and espemu's own report. `show` holds the
  whole-show and per-second SHA-256 of the logical pictures (4, 8 and 16 shades) and of the sound, from the PC build.
- `r0/trace-<screen>.csv.gz`: every frame of the first show, in cycles at 160 MHz:
  `frame,time_ms,render_cycles,audio_cycles,display_cycles,elapsed_cycles,budget_cycles`.

All of it is simulated (espemu and the PC build). Nothing here was measured on a physical board.

To measure again: open a pull request that touches the workflow or the scripts, or run **R0 baseline**
from the Actions tab (Run workflow, with a sampling choice) once the workflow is on main. The log of its
`baseline.json` job prints the whole `r0/` folder between `R0-BASELINE-BEGIN` and `R0-BASELINE-END`
(gzip tar, base64) as well as the artifact. Locally, with the tools of the README:

```
OUT_DIR=build-shipped ./build.sh            # TFT=ili9341 or TFT=st7735 for the colour screens
python3 workshop/test/build-report.py build-shipped/overture build-shipped/overture-demo.bin build.json
PC=1 ./build.sh && python3 workshop/test/show-hashes.py build/overture show.json 2 3 4
```

The deepest stack comes from `FRAME_PROFILE` builds: `engine/main.c` paints the free stack between
0x3FFFE000 and the stack pointer at start, and prints `STACK,<deepest bytes below 0x40000000>,<untouched bytes>`
with each progress line. `workshop/test/frame-profile.py` keeps the deepest of them in `summary.json`.
