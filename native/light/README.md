# detached - Windows preview 30

Extract the ZIP into a fresh folder and run Launch.cmd.
The window and executable are named detached. Settings save inside profile.
To retain your existing choices, copy your previous profile folder into this
folder before launching. Legacy display and mute preferences are imported;
subsequent saves use DETACHED_ names.

Preview 30 includes the latest combined camera and kill-count fixes from preview
29. The menu background now plays a silent recording of real local AI gameplay,
with a slow arena overview and a soft transition between loops. The warm menu
palette and lowercase wordmark stay readable over the footage. Settings and
server discovery use a stronger veil behind the text.

Playback uses a 1024x576 recording at 24 frames per second, retaining only two
decoded GPU frames and the compressed clip. No background match is simulated.
Playback runs only when menu art is drawn and respects the Windows menu
animation preference. Missing or invalid footage uses a static warm background.

The preview 29 name-matching fix is retained: server-stripped whitespace can no
longer prevent a kill notice matching your locally saved name. Ambiguous names,
chat, and unrelated score awards are rejected. Your saved name is preserved.

Play opens online servers or local practice. Settings includes mute, display,
player controls, Predict objects and camera setup. Glance remains available;
Look controls are removed. Zone alpha and height default to 0.3.

Death feedback remains a subtle floor wobble and the supplied hitmarker for
every death. A confirmed local kill displays a compact +N at the opponent's
recorded death position, using the actual positive kill award. No popup appears
on your own death or at the screen edge. Sparks and explosions stay disabled.
Kills and deaths reset with match score. Server sorting returns to the top.
Diagnose-kills.cmd optionally records attribution and projection details in
profile/var/kill-diagnostics.txt. Normal launching does not enable that log.

## Rebuild

The accompanying detached-native-source-30.zip contains modified native sources,
assets, generators and dependency inputs. Extract it into a fresh folder.
Install Python 3 and Git. From detached-source/armagetronad-web in PowerShell:

    ./native/light/bootstrap.ps1
    ./native/light/build.ps1 -Variant Light

Bootstrap obtains the SHA256-pinned portable compiler from toolchain-lock.json.
Output is ../native-build/LightRelease/detached.exe. Classic is built with
-Variant Classic; the server with -Dedicated. -Smoke builds the separate test
executable, which must never be distributed. -Configuration Debug adds symbols.
Package the release using:

    ./native/light/package.ps1 -Variant Light -Destination C:/path/to/output

Generated assets are supplied. Regeneration requires Pillow 12.2.0 and NumPy
2.3.3: python native/light/tools/generate_assets.py. The font source and licence
are included. Static font regeneration uses fonttools 4.60.1 and
native/light/tools/instantiate_font.py. DirectWrite is provided by Windows.
To regenerate the supplied menu recording, run the separate smoke executable
with AA_SMOKE_RECORD_MENU=1 in a fresh profile, then encode its captures with:

    python native/light/tools/encode_menu_loop.py C:/path/to/capture-folder

The test-only camera records local AI gameplay before HUD drawing. Encoding
requires Pillow; playback uses the existing SDL_image/libjpeg dependencies.
The source archive builds without Git metadata. build-manifest.json records the
upstream base revision and identifies the modified source and release binary.
See VERIFICATION.txt for checks and ASSETS.txt for provenance.

## Credits

Based on Armagetron Advanced by Manuel Moos and the Armagetron Advanced team,
and escapedcat/armagetronad-web at the recorded revision. Original game licence:
GPL version 2 or later; see COPYING.txt and retained source notices. Modified
code and generated edition art/audio are supplied under the same terms.
Manrope is by the Manrope Project Authors, SIL Open Font License 1.1 (included).
SDL, SDL_image, SDL_mixer, MikMod, ZThread, libxml2, libiconv, libpng, libjpeg and
zlib retain their upstream licences and notices. The source archive includes
upstream winlibs and build_codeblocks contents and their notices.
https://gitlab.com/armagetronad/winlibs
https://gitlab.com/armagetronad/build_codeblocks
