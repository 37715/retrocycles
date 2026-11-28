# retrocycles competitive - original game, modern interface

This branch uses official Armagetron Advanced **0.2.9.3.1**, commit
`a59ab0cda54b8eb06fddbcd567824555812ca252`.

The original dark arena, bikes, trails, textures, sounds, camera, physics,
networking and settings defaults are restored. Retrocycles adds dark modern menus,
Manrope typography, the improved HUD and scoreboard, and the server browser.
Speed, brake, rubber and connection indicators follow the watched rider;
score and K/D remain local. Original HUD visibility settings are respected.

Play offers online servers, practice and original hosting/LAN options. Settings
exposes the original graphics, sound, camera, controls and player slots. Match
options, voting and administration remain available from the pause menu.
The stock console and split-screen options remain available.

## Run

Extract `retrocycles-classic-ui-preview-01.zip` into a fresh folder and run
`Launch.cmd`. Settings are isolated in its `profile` folder. Start with this
fresh profile to get the original defaults and first-run keyboard setup.
The earlier preview is preserved on GitHub main and tag detached-preview-30.

## Bring your old setup

Open settings > display > import old settings. Choose steam to list matching
installations and known saved profiles, or find my game to select a folder.
The preview lists supported camera values, numeric SDL 1.2 bindings and the
wall texture found there. Select what to copy and press import settings.

The source files are never changed. Existing destination files and a snapshot
of your current settings are saved under profile/var/import-backups. File
replacement is atomic; a failed write rolls back completed replacements.
Camera values and imported bindings are merged into a marked block at the end
of profile/var/autoexec.cfg, so they survive old autoexec overrides on restart.
As with stock autoexec commands, these explicit overrides take precedence over
user.cfg; edit/remove that marked block if you later want menus alone to own
those settings. Unspecified keys stay as they were. Modern named/scancode
bindings that this original SDL 1.2 build cannot interpret are skipped/reported.
Only supported camera and keybind commands are read; other old configuration
commands are not executed. dir_wall.png is copied into profile/textures.
If settings and texture live in separate folders, import each folder in turn.

In settings > display, legacy ui switches just brake and rubber to the original
gauges. The modern scoreboard and remaining HUD stay in place. The preference
is saved. The default remains the modern meters.

## Build

The matching `retrocycles-classic-ui-source-01.zip` includes native sources,
assets and pinned dependency sources. Install Python 3 and Git. From
`retrocycles-source/armagetronad`, run in PowerShell:

    ./native/light/bootstrap.ps1
    ./native/light/build.ps1 -Variant Light

The historical internal variant name Light now selects the modern interface
on the original game. It does not enable a custom world renderer. Output is
`../native-build/LightRelease/retrocycles.exe`. `-Smoke` creates a separate test
build which must not be distributed. Compiler and dependency revisions are
pinned in `native/light/toolchain-lock.json`.

    python native/classic-ui/verify_upstream.py
    python native/classic-ui/generate_kill_patterns.py --check
    ./native/light/package.ps1 -Variant Light -Destination C:/path/to/output

The upstream verifier checks every pinned source and asset outside the explicit
UI integration list, and rejects unexpected additions to those trees. The full
executable differs because menus, font and HUD code have changed. See
`docs/evidence/classic-ui/acceptance.txt` for validation and limitations.

## Credits

Armagetron Advanced by Manuel Moos and the Armagetron Advanced contributors.
Game and modified code: GPL version 2 or later; see COPYING.txt. Manrope by the
Manrope Project Authors: SIL Open Font License 1.1. Dependency notices and
sources are included. Native build inputs: ArmagetronAd/build_codeblocks and
ArmagetronAd/winlibs on GitLab. Previous web-fork history is retained in Git;
the supported build for this branch is the native Windows build above.
