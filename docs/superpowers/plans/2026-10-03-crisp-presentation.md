# Crisp native presentation implementation plan

**Goal:** Sharp compact typography, no text backplates or underlines, and a visible seamless light atmosphere without changing driving, collisions, AI or networking.

**Architecture:** Replace the stretched fixed-cell font path in the Windows Light client with a DirectWrite font-face rasterizer at integer framebuffer pixel sizes. Keep native input, colour-code parsing and wrapping; replace the geometry measurement and actual glyph draws together. Replace the faint polygon terrain with a camera-ray atmosphere shader and use a restrained studio material shader for the bike. Classic and dedicated variants retain their existing paths.

**Design:** Pale blue floor #DAEAF8, near-white horizon #F8FAFE, cool sky #EAF1FC, ink #263343, indigo selection #3F57C9. Manrope with native proportional advances; no forced tracking. No panel behind console or text. Selection uses colour only. Preserve original collision edges with a nearby subtle cue.

**Constraints:** Native Windows deliverable. No changes to simulation settings, geometry, timing or protocol. Do not alter the user's running game. No blanket postprocess blur. No external font download: bundled OFL font. DPI awareness before SDL initialization. GL resources released before context recreation. Explicit fallback when a shader cannot compile.

- [x] Add failing native font regressions for proportional width, colour-code measurement, pixel alignment and server-row bounds.
- [x] Add rLightFont.cpp/h: load bundled face, cache per-size glyph coverage in OpenGL, measure and draw at 1:1 framebuffer pixels; clear textures on context changes.
- [x] Integrate proportional advances in rFont.cpp, menu text measurement, server columns and cursor positions. Remove underlines/backplates; reduce oversized labels.
- [x] Add rLightRenderer.cpp/h: viewport-aware procedural sky/floor shader, neutral bike material, checked compilation and fallback. Set DPI awareness before SDL creates a window.
- [x] Compile Light/Classic, inspect native menu/chat/console/game screenshots at 720p and 1080p, exercise fullscreen/context changes and pointer capture, verify unchanged core objects.
- [x] Independent review, package preview 03 with source, verification scope and real framebuffer images.

Review focus: GL/context lifetime; Latin-1 player names and colour codes; proportional cursor/wrapping; resized/fullscreen viewport pixels; unchanged simulation/network units.
