# Palette word-walking benchmark

Same original art and scene data, ESPemu LX106 at 160 MHz. Rates are
from the total guest update cycles in matched virtual scene windows, not
physical hardware. ST updates 128×48 logical pixels; ILI fields update
half of the 256×96 stage.

| Target and mode | Opening (3–18 s) | Everyone (135–144 s) | Timeline (3–144 s) |
|---|---:|---:|---:|
| ST prior | 36.43 | 48.28 | 38.06 |
| ST sprite words | 36.16 | 49.77 | 38.52 |
| ST words + wrap (default) | 38.82 | 50.13 | 40.70 |
| ST compact + wrap | 38.00 | 48.68 | 39.68 |
| ILI prior pairs (default) | 20.64 | 16.25 | 17.47 |
| ILI aligned four-pair groups | 20.05 | 16.03 | 16.90 |
| ILI compact mapped groups | 20.29 | 15.58 | 16.88 |

ST rates are FPS; ILI rates are fields/s. Seven 146-second ESPemu runs
had zero audio gaps and fallback. The ST timeline improves 6.9%, with
no added persistent RAM. ILI retains the faster prior default.

ST: ST_WORD_SPANS=0 selects the old loop; 1 selects clipped sprite and
part groups; 2 also splits exact-scale wrapping tile spans; 3 compact
group loop with wrapping. One aligned 32-bit source read per group of
four consecutive indices, clipped prefix/tail, mirrored direction.
Zero words can skip only if the palette's zero entry is transparent.

ILI: ILI_PAIR_SPANS=3 groups congruent alignment only for non-wrapping
sprites; 4 handles misaligned mapped phase groups with a bounded
two-word window. Both remain experimental, default 1. External read
failures retain the original retry behavior. Scaled, deformed and
filtered paths preserve their existing sampling semantics.

Host tests: 20,000 ST randomized cases per mode 1/2/3, 18,000 ILI
cases per mode 0–4 plus flash failure retries, exact pixel comparisons
under ASan/UBSan. Full native replays (8,890 frames and 54 filtered
checks each) matched, including ST compact/full and ILI stage/extended/
fullscreen. Pre-encoder audio hash 341c6e3bd8969100 unchanged.

The selected ST default build matched the benchmarked binary, and
the ILI default matched the previous unsigned-modulo build byte for
byte. No physical-board testing. The ILI stage image uses 3,098,112 B
and overlaps the planned LittleFS partition; verify flash layout
before any real flashing. These ST and ILI optimization PRs are
separate overlapping stacks: integrate intentionally, do not blindly
apply both to the same base.
