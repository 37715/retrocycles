# retrocycles competitive - original game, modern interface

> **WIP / NOT A RELEASE.** Handoff: see [AGENTS.md](../../AGENTS.md), [BUILD.md](../../BUILD.md) and [HANDOFF.md](../../HANDOFF.md). Preview 17 is the last published build. This branch includes unfinished preview 18 code; search is unresolved and the turn correction needs an online playtest.

This branch uses official Armagetron Advanced **0.2.9.3.1**, commit
`a59ab0cda54b8eb06fddbcd567824555812ca252`.

The original dark arena, bikes, trails, textures, camera, physics,
networking and settings defaults are restored. Retrocycles adds dark modern menus,
Manrope typography, the improved HUD and scoreboard, and the server browser.
The scoreboard lists teams vertically by descending score, with team-coloured
names and markers for both teams and their players. Rankings and colours update
as scores change or players switch teams.
Speed, brake, rubber and connection indicators follow the watched rider;
score and K/D remain local. Original HUD visibility settings are respected.

Play offers online servers and practice. Settings contains player & controls,
visuals, one sound choice: modern (default), legacy or off. The pause menu provides resume, settings,
one team menu, match actions (restart in practice), then leave match.
There are no host/LAN, multiple-player or duplicate legacy menu routes.

## Run

The menu background plays the actual public match replay from
https://hub.retrocyclesleague.com: eight riders, recorded turns and deaths,
400-unit trails, and the shrinking ring. Trails build behind each moving rider;
there are no pre-drawn routes or looping short tails. Playback is cached at
24 Hz and runs at the website speed, with a quiet treatment behind settings. Yellow-green marks
selected controls, active search and sorting. The same right-angle trail
language continues in connecting and the menu focus marker. Windows menu
animation preferences control motion. No logo badge or projected crest is
rendered in the menus. The HUD, player colours and arena are unchanged.

The executable uses the RCL crest. The running window shows the crest for 6.4 seconds,
then animates the trail for 6.4 seconds and repeats. Windows may keep the static
icon for pinned shortcuts or grouped taskbar buttons.

Extract `retrocycles-classic-ui-preview-18.zip` into a fresh folder and run
`Launch.cmd`. Settings are isolated in its `profile` folder. Start with this
fresh profile to get the original defaults and first-run keyboard setup.
The earlier preview is preserved on GitHub main and tag detached-preview-30.

## Turn diagnostics

A narrow queue-retry correction preserves input order if floating-point
precision causes an exact-deadline turn to be refused. The native regression
replays the two recorded attempts: the second sequence changes from the broken
RLLLLLRR back to RLLLRLLR. Turn delays, direct-input overflow and gameplay
defaults remain unchanged. This compatibility fix is explicitly hash-pinned
separately from UI integration in upstream.json.

For further diagnosis, run Diagnose-turns.cmd, choose the same launch method
you usually use, reproduce the issue, then quit normally. The command shows the trace
location afterward. It keeps only the last 2048 turn events in memory and saves
them on exit. Ordinary launches do not enable tracing.

## Import settings

Open settings > visuals > import settings. Choose import from steam to find
the installed game and its matching saved profile, or find my game to select
a folder. A single installation opens its preview directly; only distinct
installed games require a choice. File locations are available in source details.
The preview groups camera settings, keybinds, client preferences and textures.
Client preferences include compatible graphics, floor/grid colours, axes
indicator, prediction, display and player settings. Texture overrides include
wall and floor PNGs. Select what to copy and press import.
Imported FOV updates the current camera immediately; no round reset is needed.

The source files are never changed. Existing destination files and a snapshot
of your current settings are saved under profile/var/import-backups. File
replacement is atomic; a failed write rolls back completed replacements.
Camera values and imported bindings are merged into a marked block at the end
of profile/var/autoexec.cfg, so they survive old autoexec overrides on restart.
Later edits in player & controls update those managed overrides, including
removed keybinds, so old imported values do not return after a restart.
Unspecified keys stay as they were. Modern named/scancode
bindings that this original SDL 1.2 build cannot interpret are skipped/reported.
Only recognised client preferences and supported bindings are read; other
configuration commands are not executed. Texture files are copied into their
matching profile paths.
If settings and texture live in separate folders, import each folder in turn.

Separate rubber value and brake value toggles show the remaining amount / maximum
(e.g. 7.5 / 10 and 0.75 / 1) on modern bars or legacy gauges. Values are optional,
update live for the watched rider, and follow the corresponding meter visibility.

Open settings > visuals > camera setup > hud settings to show or hide speed,
brake, rubber, score/K/D, highest speed, friends/enemies, frame rate, ping, clock
and menu hint independently. Show hud hides all of them while retaining the
individual choices. Clock and menu hint use matching type and right alignment.
Clock format offers 12 or 24 hour time.

Meter style selects modern or legacy brake/rubber gauges. Modern meter size
includes small, normal, large and extra large; every size stays side by side.
Brake is blue and rubber green; both fade toward red as charge drops.
All choices save and take precedence over earlier imported values.

Menu rows share compact spacing, with small gaps between groups and actions.
Normal text size is restored by default. Visuals > display > font size selects
normal or small (preview05 size) immediately and saves the choice.
Back stays separate from scrolling lists and is always visible. Use mouse,
arrow keys, wheel, Page Up/Down or Home/End to navigate lists.

## Camera and wall presets

Camera setup is in visuals. Its sliders support mouse dragging, arrow keys and
typed values: click the number or press Enter, type, then Enter to apply or
Escape to cancel. Axes indicator is available alongside the camera controls. FOV updates the
active camera immediately. Height, distance, angle and turn smoothing affect
the original custom camera. Applying a preset selects its custom camera immediately; no round reset is required.
Glance, camera switch and zoom bindings are included in the combined binds page.

Open camera setup > camera presets for legacy, balanced, elevated, fixed and adaptive,
or visuals > graphics > wall presets for legacy, glass, smooth and neon. Browsing shows
uniform supersampled renders captured with the original game, without changing
your settings. Current marks the applied setup; pending marks your new choice
until you press apply. Active settings show applied; a pending choice restores the apply action.
Display settings give the same applied feedback. Manually edited setups show as custom settings. Apply selects the setup;
legacy restores the stock preset values/texture. Fixed and adaptive use 90 FOV. Every preset supplies a complete camera setup,
so previous presets and imported camera values cannot leak into the next choice. Presets
exclude unrelated zone and network settings. Wall presets write only to this
client's profile and keep backups. Neon disables wall textures without deleting
the previously selected texture.

Sources and author credits: https://retrocyclesleague.com/resources?section=game-setup
and native/classic-ui/presets. These optional renders and textures are
separate from the original game's verified asset tree.

## Visuals and sound

Visuals groups display, camera setup, graphics and import settings. Graphics
contains wall presets, floor style (clear or textured grid) and bike finish. Click a choice to cycle it;
arrow keys also work. Gallery images are preloaded and kept resident, so switching
presets does not decode images or upload textures on each selection.

The sound choice cycles modern, legacy and off. Modern (default) uses the exact
preview 30 engine, turn, scrape, death hitmarker and menu feedback. Legacy uses
the original sound bank; off mutes everything. The selection saves and existing
style/mute preferences remain compatible.

## How to play

The how to play menu has lowercase guides for speed/control, turn timing and
rubber/wall contact, with diagrams and a visible back button. League tutorials
and game modes carry external-link icons and open the default web browser.
Player controls remains in settings. Topics follow https://retrocyclesleague.com/resources?section=tutorials;
wording and diagrams are adapted for the native interface. Web content is not
embedded or required to read the in-game guides.

## Server browser

The table shows a favourite star, server name, users and ping. Click a star to
pin/unpin that address and port without joining. Favourites are saved and always
sort above other matching results, including offline or master-omitted addresses.
The selected name/users/ping order applies within each group; score is removed.

Discovery starts at the top, ordered by users. New replies keep the viewport at
the top until you navigate deliberately; then your selected server is preserved.
Click the search field or press / to type a server or player name. Scroll without losing focus.
Sort and search changes return to the top. Back and refresh stay visible.

## Build

The matching `retrocycles-classic-ui-source-18.zip` includes native sources,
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
UI integration list and the exact queue-retry fix hash. It rejects other
movement edits and unexpected additions to those trees. The full
executable differs because menus, font and HUD code have changed. See
`docs/evidence/classic-ui/acceptance.txt` for validation and limitations.

## Credits

Armagetron Advanced by Manuel Moos and the Armagetron Advanced contributors.
Game and modified code: GPL version 2 or later; see COPYING.txt. Manrope by the
Manrope Project Authors: SIL Open Font License 1.1. Dependency notices and
sources are included. Native build inputs: ArmagetronAd/build_codeblocks and
ArmagetronAd/winlibs on GitLab. Previous web-fork history is retained in Git;
the supported build for this branch is the native Windows build above.
