# Asset provenance

World textures, models, sound, maps, language and configuration come from
Armagetron Advanced v0.2.9.3.1, a59ab0cda54b8eb06fddbcd567824555812ca252.
Their raw source bytes are verified by native/classic-ui/verify_upstream.py.
Staging substitutes the original program-name placeholders in language files
and installs resource maps under the paths specified by their XML metadata.

The interface font is Manrope, from Google Fonts:
https://github.com/google/fonts/tree/main/ofl/manrope
The variable source, static Medium face and SIL OFL licence are included.
Native DirectWrite rasterizes the new font. If the font cannot be loaded, the
original bitmap font is used. Original Latin-1 character and colour handling
is retained; this is not a new Unicode shaping implementation.

Menus use flat, fixed-function maze paths inspired by hub.retrocyclesleague.com,
with dark neutral backgrounds and yellow-green accents. No video,
custom world shaders, replacement bike meshes, floating kill
rewards or floor ripple effects are included in this version.

Optional camera configurations and Ellis/Koala wall textures come from
Retrocycles League's game setup resources, credited to their named authors.
Preview images are uniform captures made with this original game renderer. Their source URLs and hashes are in presets/sources.json. They are
stored separately from the stock world assets and are applied only on request.
The original renderer, original default textures and original sound files remain
unchanged. The code's GPL notice does not claim ownership of third-party images.

Modern sound assets are exact copies from preserved detached-preview-30.
They live separately in classic-audio; original sound/ files remain unchanged.
See native/classic-ui/audio/provenance.json and hitmarker.source.json for hashes
and the user-supplied hitmarker source. Legacy style selects original audio.

The Windows icons use the supplied RCL icon.gif (SHA-256
87e1b8be06f34d204855c93c7590da9fc9cab427c1180aef214db7939be29e38).
The opening frame supplies the static PNG and ICO. The animated half is sampled
at 10 fps, with the original loop duration preserved. The native resources in
native/classic-ui/branding are ready to build. To regenerate them on Windows
run make-icons.ps1 -Gif <path-to-original-gif> from that folder.

Personal-menu rank badges are exact copies of the RCL dashboard's existing
Bronze–Legend PNGs. Source paths and SHA256 values are recorded in
native/classic-ui/personal/ranks/provenance.json; the runtime stages them under
personal-ranks/. These are presentation assets, not gameplay textures. Existing
ownership and licensing apply; the code's GPL notice does not relicense them.

The menu maze artwork is drawn as native vector paths. It requires no texture
atlas, runtime image decoding, shader or world simulation. The historical menu
atlas conversion remains in the source tree but is not shipped or loaded.
