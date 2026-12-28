# Character acting pass

28 December 2026 — prototype for the polished Overture.

- Idle front-facing poses use the original art, including its closed-eye frames, at irregular intervals with independent character clocks.
- The speaking pose keeps its original expression, with a small syllable-driven head and halo accent on non-distressed poses.
- During the orchestra, non-playing listeners react after a short delay to the conductor, thanks, and encore request. Instrument-playing and jump cues remain unchanged.
- Sleeping poses breathe with a fixed bottom anchor and independent phases.
- No artwork deleted or duplicated; no song or story edits; no persistent animation state.

## Checks

From the repository root:

```sh
gcc -std=c11 -Wall -Wextra -Werror -fsanitize=undefined -Ioverture workshop/test/check-acting.c -o /tmp/check-acting
/tmp/check-acting
PC=1 SANITIZE=1 ./build.sh
bash studio/make-live.sh
./workshop/test/compare-art.sh
```

The standalone timing test passed locally. The integrated renderer, visual shots, regenerated Studio bundle, and real chip timing must be checked before merging. The existing published bundle is deliberately unchanged in this draft. Review beats 193–198, 234–249, and 278–289 in both OLED and full art modes; compare audio against the base revision. The artwork stays at its original resolution.
