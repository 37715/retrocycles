# Original game with modern menus and HUD implementation plan

> **For agentic workers:** Use superpowers:executing-plans. The root owns integration; independent presentation-only edits may be delegated with exclusive file ownership.

**Goal:** Official 0.2.9.3.1 gameplay and world with detached menus, Manrope and the retained HUD, in the original dark aesthetic.

**Architecture:** Restore upstream source/configuration/assets by pinned Git object, then port only presentation integration. Native Windows SDL1/OpenGL build; retain fixed-function world rendering. Keep a source hash manifest and bounded integration allowlist.

**Spec:** ../specs/2026-11-28-original-game-modern-menus-design.md

## Global constraints

- Upstream a59ab0cda54b8eb06fddbcd567824555812ca252 (v0.2.9.3.1).
- Work only on og-0.2.9-ui; main and detached-preview-30 remain preserved.
- Retain modern HUD/scoreboard/brake/rubber. No custom world shaders, colours, meshes, audio or death effects.
- Original physics, network, camera, settings defaults and stock functionality.
- Separate fresh profile and untouched stock reference build. Never overwrite user profiles.

## Review focus

- Menu GL state must not affect the stock world; capture gameplay before/after menus.
- Split-screen and all player slots remain available; check original viewport/player code parity.
- Server awards and death deduplication still drive HUD-only K/D; run ledger and native console fixtures.
- Graphics settings expose stock functions, not removed renderer flags; apply/reopen menus.
- Failed/missing custom font falls back safely; exercise native font initialization and inspect glyph output.

### Task 1: Restore and pin the original game

Files: native/classic-ui/upstream.json, native/classic-ui/verify_upstream.py; src/, config/, models/, sound/, textures/, language/, resource/ restored from upstream.

- [x] Generate a complete upstream source/asset SHA256 manifest and explicit UI integration allowlist.
- [x] Run verifier against preview30 and observe mismatched original source/assets.
- [x] Restore original files exactly; remove obsolete web/light world code from this branch.
- [x] Preserve isolated menu/font/HUD modules for integration only. Compile untouched stock reference using pinned native tools.
- [x] Verify unmodified core source/assets and record evidence.

### Task 2: Integrate dark menus and retained HUD

Files: src/render/rLightFont.*, rLightTheme.h, rLightUI.*, rLightSettings.*; src/ui/uMenu.*, uInput.cpp; src/tron/gGame.cpp, gMenus.cpp, gServerBrowser.cpp, gHud.cpp, gLightHUD.*, gLightStats.h; minimal observer/font hooks in ePlayer.cpp, gCycle.cpp, tConsole.cpp, rFont.*, rViewport.cpp, gArmagetron.cpp.

Interfaces: keep sg_LightSession/Recording/LifeCreated/LifeEnded/Death/MatchReset/Stats/ConsoleOutput/Feed/Scoreboard as read-only HUD observers; remove sg_LightKillEffects and renderer dependencies. aaLightMenuArt draws a dark background; sr_LightPauseBackdrop overlays dark transparency without shaders. Use stock graphics/camera menus. No simulation calls originate from the HUD.

- [x] Retain existing ledger tests as behaviour guard; confirm source boundary test rejects world edits.
- [x] Port menu navigation/pointer/font changes onto original translation units, stripping old reset/input/world changes.
- [x] Keep all stock options reachable, including hosting and split-screen; retain modern server browser.
- [x] Remove custom audio/effects from HUD; recolour retained meters, text and scoreboard for dark gameplay.
- [x] Build modern and stock variants with identical toolchain; resolve compile failures at integration boundaries only.
- [x] Native checks: main/settings/play/server menu navigation, K/D reset/deduplication, gameplay HUD, pause/resume, source parity and core-object equality.

### Task 3: Review, package and publish branch

Files: native/classic-ui/README.md, package tooling, docs/evidence/classic-ui/.

- [x] Inspect native screenshots of main menu, stock world+HUD, scoreboard and in-game menu.
- [x] Fresh independent whole-branch review; address material findings and rerun affected checks.
- [x] Build release without smoke driver; stage original assets plus font only, fresh profile.
- [x] Verify ZIP, binary hash, pinned source/asset manifest, dependency closure, source archive and UI allowlist.
- [x] Commit and push og-0.2.9-ui; deliver Windows ZIP, source and verification limits.

## Execution record

User approved implementation, with modern HUD explicitly retained. Root executes the dependent restoration/integration directly; final independent review remains required. Skill handoff questions are omitted because execution is already authorized.


### User amendment tasks

- [x] Rename all current product surfaces/build artifacts to retrocycles; add competitive wordmark label and a continuous fading menu grid.
- [x] Add legacy meter preference using stock drawing routines; verify rendered differences and visibility flags.
- [x] Add read-only Steam/folder discovery and bounded camera/keybind/wall parser; test precedence, malformed input and directory boundaries.
- [x] Add import preview/apply with profile backups, persistence and native integration tests.
- [x] Repeat affected native checks, inspect current screenshots, package and publish the final retrocycles branch.

Verification record: docs/evidence/classic-ui/acceptance.txt. Final native UI/import/reload runs passed; runtime/source archives passed CRC, parity and dependency validation. Implementation published as e8e9135f on og-0.2.9-ui; main and detached-preview-30 remain preserved. Runtime/source archives have been validated; the final rebuild stamps the clean source revision in the distributable manifest.
