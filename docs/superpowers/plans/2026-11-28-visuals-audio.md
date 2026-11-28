# Visuals and audio implementation plan

> Use superpowers:executing-plans / dispatching-parallel-agents, with exclusive file ownership.

**Goal:** Categorised mouse-friendly menus, preview 30 audio with legacy choice,
and comparable lag-free preset renders.
**Architecture:** Native presentation extensions only; stock game world remains
unchanged. Offline native captures become cached preview textures.
**Spec:** docs/superpowers/specs/2026-11-28-visuals-audio-design.md

- [x] Restore exact preview 30 audio assets/events; saved modern/legacy style and mute remain independent.
- [x] Build visuals/display/camera/graphics/import my settings navigation and remove old camera route.
- [x] Add floor and bike texture appearance controls using original engine settings.
- [x] Rename glass; add typed camera inputs, axes toggle, clickable selection controls.
- [x] Generate uniform actual-engine wall and camera renders; cache/preload them without per-selection decode.
- [x] Verify keyboard/mouse/text input, menu routes, audio switching/mute, import persistence and preview performance.
- [x] Build native release, inspect screenshots, validate original-game boundary, package preview 03/source and publish.

Ownership: root owns navigation, graphics, global selection interaction, importer
integration, build/tests/docs. Audio agent owns eSound/new audio presentation and
assets; camera agent owns rClassicCamera/uLightSlider; preview agent owns
rClassicPresets and generation/caching. No agent builds shared global outputs.

Review focus: audio pointer lifetime while switching; input key events leaking to
the bike or closing a menu; preset capture determinism; texture cache invalidation
on display reset; imported managed preferences overriding later UI changes.
