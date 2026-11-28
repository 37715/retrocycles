# detached: original game, modern menus

## Request and baseline

Keep the improved native menus and new Manrope font, while restoring the exact
stock gameplay and appearance. The user selected the official **0.2.9.3.1**
release, tag `v0.2.9.3.1`, commit
`a59ab0cda54b8eb06fddbcd567824555812ca252`.

Preserve the current preview 30 in the private GitHub repository
`37715/detached`, main branch and `detached-preview-30` tag. Develop separately
on `og-0.2.9-ui`. Never replace the archived preview or the old local checkout.

## Approach

Start with the pinned upstream release and port only the menu/font changes.
This is the builder's choice: turning off the light shaders in the modified
client would leave changed assets, defaults and event effects behind. Recreating
an approximation of the original renderer would not meet the request either.

## What stays original

- Physics, steering, collision, prediction, rubber, timing, AI and networking.
- Stock fixed-function world renderer, floor/grid/sky, original player colours,
  bikes, walls, zones, shadows, sparks, explosions and sound assets.
- Stock gameplay camera behaviour and camera defaults, gameplay input bindings,
  score rules. Keep the improved HUD and scoreboard, including brake, rubber,
  speed, ping, FPS and kill/death displays, with colours suited to the dark game.
  These read original game state; they must not change simulation or scoring.
- Stock configuration values. Remove the light edition's camera, colour, zone,
  quality, sound and effect overrides. Do not import a light-edition profile into
  the new build automatically.
- No custom kill reward typography, puddle effects or hitmarker audio.

## Menus to retain and restyle

- Lowercase detached identity, Manrope typography, clear Play/Settings grouping.
- Improved server discovery list, sorting, scrolling, pointer/keyboard controls
  and return-to-top after sorting.
- Player settings, binds, original prediction toggle, display settings and
  access to the stock game's graphics/camera options. Controls must expose real
  stock settings, not dead light-renderer options.
- Improved in-game menu with resume/settings/disconnect navigation.
- Preserve access to all stock functionality, including split-screen, every
  player slot, per-player controls, hosting and advanced configuration. Do not
  carry preview 30's forced single-player slot restriction into this version.
  Nest less-used stock options under advanced menus where helpful.
- Dark black/charcoal surfaces, pale text and restrained colours derived from
  the stock game's grid and menu accents. No ivory, pastel palette, glossy world
  effects or cinematic blur. Menu transitions remain brief and unobtrusive.
- Remove the light-gameplay video. Use the stock game backdrop where available
  and a quiet dark menu background otherwise. Do not run an extra hidden match.
- Font/input/display adapters remain bounded to presentation. Where an existing
  upstream translation unit needs a menu call or font hook, document the exact
  difference rather than claiming that file is unchanged.

## Verification and delivery

Pin upstream by commit and produce an explicit allowlist of menu/font integration
files. A verifier must compare every other upstream source file and gameplay
asset byte-for-byte, and fail on unexpected additions, modifications or missing
files. Keep upstream line endings for these comparisons. Also compare compiled
simulation/network objects from stock and menu builds using the same toolchain
and flags wherever the UI does not enter their translation units.

Build an untouched stock reference and the new client. Verify menus, server
sorting, keyboard/pointer input, display changes, local gameplay and the pause
menu in the native client; inspect actual screenshots. Package a fresh-profile
Windows build, complete source and verification record. Publish the new source
branch to GitHub. Do not claim live online compatibility was tested unless a
real server connection was performed.

The executable itself cannot be byte-identical to the original because it has
different menus and font code. The guarantee is pinned original game source and
assets outside the documented presentation-only integration files, backed by
source comparisons, object checks and native smoke tests.

## Approval

Approved by the user on 2026-11-28, with the explicit correction to retain the
improved HUD and scoreboard. Implementation proceeds in the isolated branch.


## User amendment: retrocycles competitive

The user renamed the product to retrocycles and requested a small competitive
label beside its title, a full-page grid with a soft fade, import of an original
installation's camera/binds/wall texture, and optional legacy brake/rubber meters.
These are explicit implementation instructions within the approved original-game
and modern-interface scope. The earlier detached preview remains archived.

Implementation choices: keep the existing native UI, add Steam installation
lookup and a native folder picker, inspect recognized local configuration files,
and copy supported camera settings, bindings and dir_wall.png into this client's
isolated profile. Show discovered item counts and source before the import
button, preserve the source installation, and back up replaced destination files.
Skip unsupported settings instead of executing arbitrary old config commands.
Original server and locale messages keep their case; authored interface labels
are lowercase. Legacy UI affects brake/rubber styling only and is saved locally.
The gameplay/source boundary remains unchanged.
