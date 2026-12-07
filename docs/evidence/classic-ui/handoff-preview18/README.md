# Unfinished preview 18: portable handoff evidence

This folder supports the source handoff, **not a verified release**. Start with [HANDOFF.md](../../../../HANDOFF.md).

- [turn-input.txt](turn-input.txt): complete 36-event turn-only diagnostic. Numeric game state and turn-source labels; no player names, chat, credentials or saved profile.
- [turn-analysis.md](turn-analysis.md) and [rounding-example.txt](rounding-example.txt): how the live sequence led to the precision-sensitive queue diagnosis.
- [turn-regression.txt](turn-regression.txt): fresh source-derived x87 regression run for this handoff; world movement is a clock stub.
- [source-boundary.txt](source-boundary.txt): pinned upstream source/assets and exact allowed compatibility-fix hash.
- [queue-reference.txt](queue-reference.txt): movement outside the pending drain and ordinary enqueue overflow check.
- [replay-regression.txt](replay-regression.txt): native sampler comparison with independent website fixtures.
- [replay-render-checks.txt](replay-render-checks.txt) and [replay-20.png](replay-20.png): earlier native preview 18 render check and 20-second menu capture.
- [browser-last-failure.txt](browser-last-failure.txt): last executed native browser regression failed. Later fixture changes are in the source but have not passed a rerun.
- [generated-data-checks.txt](generated-data-checks.txt): generated replay and kill-pattern consistency checks.

Run commands are in [BUILD.md](../../../../BUILD.md). No new game window or online session was opened during this push. Original Windows icon/animation assets were preserved.
