# Shared CI tools and show content

The Build, color prototype, device-loader, baseline and frame-profile workflows
now call the same `prepare-tools.yml` producer. The producer downloads the
compiler and Python packages once per workflow, builds the pinned ESPemu
binary once, and uploads checksum-verified archives for the runners in that
workflow. The compiler/Python archive is also cached across runs with an exact
key including Linux/architecture/Python version, compiler profile, and the
preparation scripts. A simultaneous cold cache miss in separate workflows can
still prepare independently; a warm cache skips apt/pip entirely. The
baseline/profile continue to use their pinned GCC 10.3 quick-toolchain; the
normal builds continue to use distro LX106 GCC. The panel emulator retains
the existing patch, and is never mixed with the unpatched emulator. The
compiled emulator is cached separately by exact upstream SHA, patch and mode.
The color workflow additionally caches a standalone FFmpeg encoder (the
complete imageio-ffmpeg wheel payload), with a setup smoke test for PDM
resampling and H.264/AAC encoding. Runners do not depend on preinstalled
FFmpeg; the encoder is a CI tool only, not part of the firmware.

- The Build workflow has **six two-variant chip jobs** instead of twelve
  single-variant jobs. Both variants run concurrently in distinct output
  directories, are independently checked, and keep the original artifact names.
- Build generates the default monochrome show data once; each independent
  chip build copies the exact hashed source-matched content. Color artwork
  has different data and deliberately retains independent exports. The common
  color math/transport test suite runs once, not eleven times.
- The device-loader workflow reuses its PC export for the integrated players.
  It prepares the shared packed ready LittleFS and TLFC cache fixture once.
  The probe and three integrated players compose their own emulator flash
  files from that same fixture and the respective firmware. Folder, wrong-file,
  corrupt and other independently meaningful tests remain independent.
- The producer/consumer use a checksum and source fingerprint, not file
  timestamps. Prepared content fails closed if it differs from the tracked
  project inputs; normal local builds remain unchanged without
  `TLFS_PREPARED_CONTENT`. Color/custom/alternate packed-row builds cannot
  accidentally reuse the default monochrome seed.
- Branch CI runs through pull-request workflows (draft PRs included). Push
  CI runs on main, avoiding a duplicate push/PR matrix and repeated installs.
  **Run workflow** remains available for branches without an open PR.
- Studio still installs its browser test dependency once, and only installs
  clang/lld if missing. Specialized single-job preview checks are unchanged.

No hardware flashing is performed. Shared images are emulator fixtures; they
do not confer permission to erase or write a board's LittleFS partition.

## Build configurations and full-show tests

The 12 monochrome firmware artifacts are three screens (SSD1306, ILI9341,
ST7735) times four configurations. Unlisted options use the usual build defaults.

| Configuration | Movie | Cache | Bilinear | AA | TFT filter |
|---|---:|---:|---:|---:|---:|
| nearest | 0 | 0 | 0 | 0 | 0 |
| filtered | 0 | 0 | 1 | 2 | 1 |
| movie | 1 | 0 | 0 | 0 | 0 |
| movie-cache | 1 | 1 | 0 | 0 | 0 |

The screen selection changes the native display driver; movie-cache keeps the
read-only external movie reservation instead of linking in the movie.
These are distinct binaries, not interchangeable runtime settings.

The PC job runs the art-layout check and the nearest and filtered movie
comparisons concurrently using `workshop/test/parallel-show-checks.sh`.
Each suite preserves its original independent temporary directory and complete
checks, including the nearest-only validator tests. The launcher limits itself
to three suites (or fewer on a small runner), collects every suite's log and
fails the job if any suite fails or exits without recording a result.
Set `SHOW_TEST_JOBS=1` to reproduce serial execution for debugging/benchmarks.
