# Native transport probe

Run `bash workshop/native-profile/run.sh > trace.csv` from the root with
Linux, GCC, binutils and Python 3. Pass another source checkout as argument
to test its driver without changing branches. A checkout with engine/field.h
enables the field assertions. The standalone workflow runs against the PR
tree and never fetches a sibling branch. Under ptrace only, prefix the
command with `ASAN_OPTIONS=detect_leaks=0` if LeakSanitizer cannot start.

The host probe reads actual tft_wire callbacks. It checks command order,
inclusive windows, D/C, RGB565 byte order, every pixel, exact end of stream,
caller storage reuse and completion counts. One row at a time is intentional.
Exact one-row windows plus exact payload lengths exclude writes to the other
parity. The tick-dependent pattern checks coherent even-first pairs and
temporal odd-first pairs after progressive refreshes. Keep the existing
multi-row and cancellation regressions alongside this probe.

| Synthetic unit | Payload B | Control B | Transactions | Wire minimum at 40 MHz |
|---|---:|---:|---:|---:|
| Progressive | 153600 | 11 | 2405 | 30.7222 ms |
| Field | 76800 | 725 | 1562 | 15.505 ms |

One CASET per field costs 5 bytes. Each of 120 rows adds six bytes for
PASET and RAMWR. Revisit these expectations if window reuse changes.

## Reading the trace

- GCC size and .su output describe host objects and per-function stack,
  including the mock registers and host SPI shim. They cannot establish
  target flash, IRAM, or call-chain high water. The 640-byte line is on
  the stack. The production driver reuses its 6144-byte transfer store.
- Process CPU includes validation and instrumentation. Service is total
  host CPU minus pattern rendering. The model advances by CPU deltas and
  waits only for outstanding wire time at each packet and final drain.
  Idle is elapsed minus wire. Poll gaps include the boundaries of each
  unit and are a proxy for audio service opportunities. No PCM is played.
- Input ticks are synthetic microseconds, fields spaced 20 ms apart.
  Age is modeled flush time minus snapshot time. Parity gaps compare
  consecutive field flushes within a run. Percentiles on these short traces
  often equal the maximum. Budget comparisons use unit duration alone.
- Host SPI clears BUSY immediately. Measure real stalls, D/C changes,
  audio underruns, target cycles, ELF sections and stack on the full
  player before drawing cadence or hardware conclusions.
