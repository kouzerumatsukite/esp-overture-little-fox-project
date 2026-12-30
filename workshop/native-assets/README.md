# N3 standalone Studio artwork experiment

Run in this directory with Python 3, NumPy 2.3.5, Pillow 13.0.0 (WebP enabled)
and a C11 host compiler. Use these versions for reproducible quantization.

```sh
python3 test.py
python3 assets.py
python3 assets.py --all
python3 assets.py --export /tmp/trot --tier 5 --reserved 730120
```

The export directory must be new. Tier is measured in half units. Reserve
all other active bytes including metadata, alignment, sound and scene data.
Reports allow negative headroom for research. Export rejects overflow before
creating files. Each export contains one tier only.

## Measurements on the #29 tree

The sample includes Kouzy's head, halo, tail and trot body sheets. The
inventory counts every Studio WebP except the 14 her- variants as a separate
sheet. Those variants share indices and coverage with the primary and add
32 bytes each for an RGB565 palette. These totals include all fixture headers,
palettes and padding. Dense storage replaces the directory and spans with
a single padded array of A4:index4 texels.

| Sheets | Scale | Dense B | Sparse B | Native RMSE | Host ns/window |
|---|---:|---:|---:|---:|---:|
| 4 | 1× | 31220 | 9572 | 14.216 | 57.6 |
| 4 | 2× | 123992 | 34252 | 10.042 | 102.6 |
| 4 | 2.5× | 194404 | 52216 | 5.536 | 106.9 |
| 112 | 1× | 1016156 | 786728 | 22.351 | — |
| 112 | 2× | 4046932 | 3021456 | 15.887 | — |
| 112 | 2.5× | 6332852 | 4688420 | 6.566 | — |

The native sample leaves 730120 B of 782336 B before other movie data.
Even the lowest inventory tier exceeds the cap by 4392 B. This is an
inventory stress test, not an actual show's working set. Next measure
reachable frame crops, multi-span rows, shared tiles and mixed tiers before
proposing any mapped package. No automatic downgrade.

The experiment treats Studio sheets as 8× originals and rounds half up
per sheet at 1×, 2× and 320/128×. BOX filtering operates on premultiplied
8-bit sRGB and alpha. Median cut uses 16 colors after clearing invisible
RGB. Alternate colors are alpha-weighted means per primary index.
RMSE covers premultiplied RGB and alpha (0–255), including transparent
space and alternate images, against the unquantized native resize after
nearest resampling of each decoded tier. It can hide local defects.
Sheet resizing may mix adjacent cells. Production needs isolated frames,
pivot mapping, alternate silhouette checks and visual approval.

Timings are one host process CPU run with GCC 14.2 -O2, 500 passes of
nonoverlapping windows up to 320 texels, including short tails and empty
rows, excluding validation and compositing. GCC -fstack-usage reported
24 B each for validation and row decode on this host. No target cycle,
stack, bus or frame rate claims.

## Private N3B1 fixture contract

Little-endian words only. Header words are magic 0x3142334e, width 1–4096,
height 1–240, palette count 1–2. Each palette has eight words with even
RGB565 entries low. Next come height+1 absolute word offsets from the
start of the blob. Equal neighbors mean empty. Otherwise the row contains
one span word (low 16 bits x, high 16 length), followed by four texels
per word, leftmost low, coverage high nibble and index low. Pad high bytes
with zeros. Interior holes cost one byte each.

Call n3_validate once on the exact aligned word range. Keep that memory
immutable and resident for every subsequent n3_row call. The caller supplies
a separate aligned output of ceil(width/4) words, at most 320 B. Decode
any source row and in-bounds horizontal window in arbitrary order. Success
returns a borrowed palette pointer, failure NULL. No allocation or I/O.
For #29 a window can serve as a single-row texture with local coordinates.
For scaling or mirroring retain the global sampling phase across windows.

This is outside TLFM. For N8 coordinate #24/#23 and loader mailbox #16
before allocating registry IDs. Require versioned color/row/tier feature
bits and explicit legacy representations. Validate every directory,
palette extent, frame reference and aggregate size identically in exporter,
streamed and mapped readers. Reject unsupported required features before
activation. Keep the approved cache and flash layout. Gate integration on
two shows playing with unchanged firmware.
