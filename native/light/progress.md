# SDD ledger — plan: docs/superpowers/plans/2026-10-03-native-light-edition.md

Native source baseline is 38bbf2d3. Branch light-native. A playable Windows preview is built and packaged; full acceptance work remains as recorded below.

Pre-flight: Tasks 3–5 consume the native build/package from Task 1 and behaviour comparison from Task 2. Task 6 packages the same variant. No interface conflicts found.

Ruling: use the existing fresh task-local clone with a feature branch rather than an additional worktree — no unrelated work is present.

Ruling: consume pinned Code::Blocks XML source/flag definitions with a small Python compiler driver — avoids an unnecessary GUI IDE install while retaining the upstream build composition. Validate against a running native baseline.

Ruling: Git Bash cannot create its signal pipe under this sandbox. Keep the execution ledger here using native file tools rather than the skill's Bash bookkeeping helpers.

Task 1: Classic/Light clients and servers build with pinned GCC. First-run maps are canonicalized from XML metadata, and default controls explicitly include keys_cursor.cfg after removing the forced wizard. Runtime profiles are isolated. Source/dependency/bootstrap scripts supplied.

Task 2: Seven core client objects and all 101 dedicated objects compare byte-identically. Deterministic replay/long-match fixtures remain unfinished; no parity claim beyond that binary evidence and observed smoke runs.

Task 3: Generated textures, meshes, light backgrounds and geometric crash rendering. Native wall geometry, trail lifetimes and camera behaviour retained. Visually inspected at 720p/1080p; tight-gap and long-scene benchmarks remain open.

Task 4: Native title, pause and HUD implemented. Original settings/actions reused. Geometry tests and native event dispatch pass. Independent review found nested menu context/ownership and mouse-binding interception bugs; fixed and native callback navigation exercised. Existing result/deeper-setting structure retained.

Task 5: Six original synthesized PCM sounds generated; gameplay and menu sounds wired. Master volume stored separately and applied after mixing. PCM/seam tests pass, disabled-audio run remains playable and persists mute values. Subjective mixed listening and physical device/focus tests remain open.

Task 6: Runtime DLL closure validated; game and corresponding source ZIPs prepared. Extracted release launches from a path with spaces on a system-only PATH. Full-match, online, fullscreen/high-DPI tests remain open. See docs/evidence/native-light/acceptance.txt for exact scope.

Ruling: deliver a clearly labelled playable preview with recorded acceptance gaps rather than implying the entire approved production acceptance checklist is complete. Further art/UX refinement and platform validation can build on the native branch.
