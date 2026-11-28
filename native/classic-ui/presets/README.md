# Preset sources and comparable previews

All nine previews are 512 x 288 RGB PNG captures from the original
Armagetron Advanced 0.2.9.3.1 world renderer. They contain native bikes, walls,
arena boundaries and floor textures. There is no image generation, material
approximation, illustrative image editing or live preview renderer in the menu.

`../preset_capture.cpp` is linked only into the test executable. It constructs
one reproducible native scene with two bikes and eight trail segments, freezes
time at 20 seconds and cycle speed at 20, then renders each preset with
`gCamera::Render`. Native frames are rendered at 2048 x 1152 in a test-only
offscreen framebuffer and area-downsampled 4 x 4 for antialiased packaged images
(a 1024 x 576 / 2 x 2 fallback is recorded if FBOs are unavailable). The native
wall renderer receives each cycle's actual trail distance, so its original rear
attachment/taper ends behind the bike instead of intersecting it.
The four wall views use exactly the same camera and geometry.
The five camera views use their actual complete settings. Each preset writes all
15 custom/glance/FOV/start-mode fields, including stock zoom and reversal speed,
and activates the custom camera. Fixed uses zero speed-dependent rise/back;
adaptive uses the stock speed factors. Both explicitly use FOV 90, regardless
of the previous preset. Camera settling advances only the camera, never the scene. `capture-report.txt` records the resulting camera poses;
`sources.json` records the complete fixture, dimensions, credits and hashes.

Build the test executable, then run `../generate_presets.ps1`. Inspect the output
before running with `-Install`. The wrapper uses a disposable smoke profile.
The capture hook snapshots and restores every setting and the profile wall
texture, and never calls the preset persistence transaction. Source world assets
and registered defaults are unchanged.

The menu decodes and uploads all nine modest images before interaction. Decoded
surfaces and GPU textures persist across reopening; after a display reset, all
GPU textures are restored from retained pixels before interaction resumes.
Preview textures use exact pixels in padded storage and linear sampling, independent
of the game's texture/font filtering; no GLU mipmap resize is used. Caption glyphs
are also warmed before interaction. Current settings are reconstructed once on
entry from numeric camera values or wall texture bytes/mode. Selecting a row marks
it pending without moving focus; apply promotes it to current.
The
test-only `aaTestClassicPreviewCache` checks nine initial decodes, 9,000 selections
and ten reopenings without further decoding/uploading, plus 189 complete gallery
frames (selection, all rows, image, captions, title/help and GPU completion), then context restoration
without reopening image files. Applying a wall also warms the gallery after the
engine invalidates textures.

Camera settings originate from the [Retrocycles League camera presets](https://retrocyclesleague.com/resources?section=game-setup#custom-cameras):
balanced by Koala, elevated by Ellis, fixed by Olive and adaptive by Kronkleberry.
Omitted original source fields are explicitly filled from the stock baseline;
these presets no longer depend on whichever profile was applied previously.
The legacy preset restores the stock `config/settings_visual.cfg` custom/glance
values and player 1 FOV from `src/engine/ePlayer.cpp`.

Glass uses Ellis's wall texture and smooth uses Koala's wall texture, from the
[league wall resources](https://retrocyclesleague.com/resources?section=game-setup#custom-walls).
Both packaged texture files remain byte-identical to their sources. Legacy uses
an unmodified recovery copy of stock `textures/dir_wall.png`. Neon follows Syn's
texture-disabled configuration, rendered by the engine's ordinary untextured
wall path; this also disables arena-rim textures, as the real setting does.
The previous mixed league screenshots have been removed; source authorship and
texture hashes remain in `sources.json`.
