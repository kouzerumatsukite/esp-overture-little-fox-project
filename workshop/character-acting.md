# Character acting pass

28 December 2026 — prototype for the polished Overture.

- Idle front-facing poses use the original art, including its closed-eye frames, at irregular intervals with independent character clocks.
- The speaking pose keeps its original expression, with a small syllable-driven head and halo accent on non-distressed poses.
- During the orchestra, non-playing listeners react after a short delay to the conductor, thanks, and encore request. Instrument-playing and jump cues remain unchanged.
- Sleeping poses breathe with a fixed bottom anchor and independent phases.
- No song or dialogue edits; no persistent animation state. The portal arrival uses an authored white fade and camera descent rather than the old iris transition.

## Checks

From the repository root:

```sh
gcc -std=c11 -Wall -Wextra -Werror -fsanitize=undefined -Ioverture workshop/test/check-acting.c -o /tmp/check-acting
/tmp/check-acting
PC=1 SANITIZE=1 ./build.sh
bash studio/make-live.sh
./workshop/test/compare-art.sh
```

Integrated checks: GitHub Actions Build run 52312160459 passed the three firmware builds, PC layout equivalence and Studio round-trip tests. Character acting preview run 52312160430 passed the full host render, clocks and byte-identical soundtrack comparison. The committed Studio WASM is the exact bundle from the successful Build run. Sampled the OLED preview at the portal arrival, dark forest, concert and sleeping scenes. The full-colour playback still needs visual review, and the merged build has not been tested on physical hardware. Artwork stays at its original resolution.
