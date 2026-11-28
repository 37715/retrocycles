# Preset sources and comparable previews

All nine previews are direct 768 x 432 RGB PNG captures from the original
Armagetron Advanced 0.2.9.3.1 world renderer. They contain native bikes, walls,
arena boundaries and floor textures. There is no image generation, material
approximation, screenshot retouching or live preview renderer in the menu.

`../preset_capture.cpp` is linked only into the test executable. It constructs
one reproducible native scene with two bikes and eight trail segments, freezes
time at 20 seconds and cycle speed at 20, then renders each preset with
`gCamera::Render`. The four wall views use exactly the same camera and geometry.
The five camera views use their actual settings, starting from the legacy
baseline each time; steady and close preserve a player's FOV when applied, so
their comparison images consistently use 90. Camera settling advances only the
camera, never the scene. `capture-report.txt` records the resulting camera poses;
`sources.json` records the complete fixture, dimensions, credits and hashes.

Build the test executable, then run `../generate_presets.ps1`. Inspect the output
before running with `-Install`. The wrapper uses a disposable smoke profile.
The capture hook snapshots and restores every setting and the profile wall
texture, and never calls the preset persistence transaction. Source world assets
and registered defaults are unchanged.

The menu decodes and uploads all nine modest images before interaction. Decoded
surfaces and GPU textures persist across reopening; after a display reset, all
GPU textures are restored from retained pixels before interaction resumes. The
test-only `aaTestClassicPreviewCache` checks nine initial decodes, 9,000 selections
and ten reopenings without further decoding/uploading, then context restoration
without reopening image files. Applying a wall also warms the gallery after the
engine invalidates textures.

Camera settings originate from the [Retrocycles League camera presets](https://retrocyclesleague.com/resources?section=game-setup#custom-cameras):
balanced by Koala, elevated by Ellis, steady by Olive and close by Kronkleberry.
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
