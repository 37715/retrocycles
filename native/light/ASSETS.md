# Asset provenance

World textures, models, sound, maps, language and configuration come from
Armagetron Advanced v0.2.9.3.1, a59ab0cda54b8eb06fddbcd567824555812ca252.
Their raw source bytes are verified by native/classic-ui/verify_upstream.py.
Staging substitutes the original program-name placeholders in language files
and installs resource maps under the paths specified by their XML metadata.

The only extra runtime asset is Manrope, from Google Fonts:
https://github.com/google/fonts/tree/main/ofl/manrope
The variable source, static Medium face and SIL OFL licence are included.
Native DirectWrite rasterizes the new font. If the font cannot be loaded, the
original bitmap font is used. Original Latin-1 character and colour handling
is retained; this is not a new Unicode shaping implementation.

Menus use fixed-function geometry in black, muted blue and red. No video,
custom world shaders, replacement bike meshes, hitmarker audio, floating kill
rewards or floor ripple effects are included in this version.
