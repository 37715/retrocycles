# Preview 30 menus and setup follow-up

The latest user request supersedes the earlier requirement to expose every
original option. Keep original gameplay/world code and the retrocycles competitive
title, dark palette, full-width grid, modern HUD and optional legacy meters.
Use detached-preview-30 menu navigation as the reference. Do not route users
into LegacyMainMenu or multiple-player setup. Work is explicitly authorized.

- [x] Restore preview 30 home/play/settings/player-controls structure.
- [x] Remove host/LAN options from the client menus.
- [x] Pause title is menu, with leave match last.
- [x] One team menu, no second disconnect, no circular advanced/original route.
- [x] Lowercase interface labels and consistent back actions; preserve editable values and server messages.
- [x] Replace all sound-menu routes with one saved, immediate mute control.
- [x] Remove multiple-player setup from the visible UI.
- [x] Simplify Steam import: real installs with associated saved settings, no roaming jargon or false extra versions.
- [x] Apply imported/configured FOV live (user confirmed import values were correct; round-delay was the issue).
- [x] Verify menu graph and controls in a native match before implementing presets.
- [x] Inspect league camera/wall source data and implement a matching preset browser after the menu fixes.
- [x] Test presets, imports, persistence, source/asset boundary and final native build; inspect screenshots.
- [ ] Publish a new current ZIP/source/branch commit and report every item.

Ownership: root owns generic menu casing, display/mute, native tests and integration;
menu agent owns gGame/gMenus; import agent owns import helper/UI and gCamera.h;
preset research is read-only until the menu correction passes its native checks.

Latest steering:
- [x] Brake is blue and rubber is green; remaining charge fades toward red.
- [x] Rename to import your settings and import compatible client graphics, floor/wall settings, axes indicator, prediction, camera and bindings.
- [x] Professional preset names: walls legacy/glossy/smooth/neon; cameras legacy/balanced/elevated/steady/close; author credits retained only in documentation.
