# Retrocycles competitive: repository instructions

Read [BUILD.md](BUILD.md) for commands and [HANDOFF.md](HANDOFF.md) for current work and known failures. These instructions apply to this repository; later user decisions take precedence.

## Product and baseline

This is the native Windows competitive client, branded **retrocycles** with a smaller **competitive** wordmark. The goal is original gameplay with a modern, consistent menu and the improved HUD. The earlier pastel/shader redesign was rejected for this branch.

- Active branch: `og-0.2.9-ui`; repository: https://github.com/37715/retrocycles.
- Gameplay source baseline: official **0.2.9.3.1**, commit `a59ab0cda54b8eb06fddbcd567824555812ca252`.
- The user's behavioural reference is **Retrocycles launched through Steam**. The pinned upstream release and the Steam binary are distinct references; do not assume they are identical builds.
- `main` / `detached-preview-30` preserve the older redesigned client. Preview 30 informed the menu structure and modern sound bank; it is not the gameplay baseline.
- `Light` and `AA_LIGHT_EDITION` are historical build names for the modern interface. They do not mean the pastel renderer should return.

## Architecture map

| Area | Main files / responsibility |
| --- | --- |
| Original game | `src/tron/gCycleMovement.*`, `gCycle.cpp`, `gGame.cpp`; `src/engine`, `src/network`: movement, simulation, game lifecycle and networking |
| Input and menus | `src/ui/uInput.cpp`, `uInputQueue.*`, `uMenu.*`; `src/tron/gMenus.cpp`: SDL events, binding dispatch, generic menu layout and navigation |
| Server browser | `src/tron/gServerBrowser.cpp`: discovery, ordering, favourites, filtering, mouse/text focus |
| Interface rendering | `src/render/rLightUI.cpp`, `rLightFont.cpp`, `rLightSettings.*`: menu artwork, DirectWrite/Manrope text, saved preferences; legacy OpenGL render helpers |
| Settings screens | `src/render/rClassic{Camera,HUD,Graphics,Presets,Import,Help,Audio}.cpp`; `src/ui/uLegacyImport.*`: settings, previews, imports and audio selection |
| HUD and score observation | `src/tron/gLightHUD.*`, `gLightStats.h`, `gClassicKillPatterns.h`: presentation-only stats, team scoreboard and server-notice matching |
| Menu replay | `src/render/rClassicMenuReplay.h` and `native/classic-ui/replay/`: recorded website data and cached sampling; never live gameplay simulation |
| Personal hub | `native/classic-ui/personal/`: home/profile/history/leaderboards, bounded read-only API protocol, browser approval and Windows Credential Manager; no queue or game-server authentication |
| Build and evidence | `native/light/`: compiler/dependency lock, build/package scripts; `native/classic-ui/`: assets, provenance, tests and upstream boundary; `docs/evidence/classic-ui/`: validation history |

Native stack: C++, 32-bit MinGW GCC, SDL 1.2, compatibility OpenGL, SDL_image and SDL_mixer. Historical browser/WASM directories remain in Git; they are not this branch's supported delivery target.

## Gameplay behaviour to preserve

- Preserve turn order, delays, double/triple binds, rubber, braking, wall/collision behaviour, prediction, camera/glance behaviour and server rules. Do not compensate for a bug by enlarging the turn buffer, changing prediction defaults, accelerating turns or globally changing floating-point compiler flags.
- **Source equality is not behavioural proof.** The pending-turn precision bug reproduced with the original source and this compiler. Compare actual timed inputs and effective settings with Steam; see HANDOFF.md.
- Movement changes require a demonstrated defect and focused regression. `upstream.json` separately pins the pending-turn compatibility fix by hash. Never silently broaden the presentation allowlist to conceal gameplay changes.
- **Glance and look are different. Preserve glance.** The user removed look controls only.
- Keep the original dark world, assets and defaults. Cosmetic menu work must not change world shading, game timing or gameplay input handling.
- Client score/K/D is observational: do not alter authoritative scores or packets, or invent kills from score increases alone. Account for server notices, duplicate events, suicides and teamkills; reset match stats with the match.
- Prior requests for reward text meant the actual awarded amount at the other rider's death location, never the local bike on self-death or a screen-edge fallback. Do not revive detached-era world effects merely because they appear in history.
- The client must support fair competitive play; no hidden-information displays or automated driving.

## UI and design decisions to retain

- Lowercase interface labels, Manrope, compact **row gaps**, consistent font sizing with an explicit small/normal option. Preserve server/player text casing. No slogans, redundant routes or duplicate actions.
- Preserve the original native home renderer, wordmark, replay background, compact rows and subtle focus. Add a quiet top-right account control using the website Nav SVG with antialiasing and square pixel-aligned rendering. Profile, match history and leaderboards open distinct menu screens with native Back navigation; no dashboard sidebar or mode tabs on the home page. Play remains online and practice. Pause title: menu; one team menu; leave match last. No exposed host/LAN, multiple-player setup or duplicate disconnect.
- Personal detail screens use bounded content width and pixel-sized typography, controls and rank artwork. Keep secondary actions quiet, rank labels and units lowercase, and identity/event/server casing intact. Avoid viewport-sized buttons and saturated rank-card surfaces.
- Personal data must use the existing RCL account's verified identities and canonical public rankings. Never invent results or expose private Fort balancing tiers. Preserve missing values distinctly from zero; unsupported histories must say so. Account tokens belong only in Windows Credential Manager, never game config, logs, URLs or packages. Requests/rendering are driven from the main menu, not the driving loop.
- Visuals groups **display**, **camera setup**, **graphics**, **import settings**. Display contains resolution/VSync/frame limit. Camera includes axes indicator and HUD options.
- Preserve live FOV changes from sliders, typed values, imports and applied presets. Browse previews without modifying settings; distinguish current, pending and applied. Preload comparable renders to avoid menu stalls.
- Wall names: legacy, glass, smooth, neon. Camera names: legacy, balanced, elevated, fixed, adaptive. Floor: clear or textured grid. Preserve source credits even though display names are neutral.
- HUD: brake blue, rubber green, fading red when depleted; meters remain side by side at all sizes. Keep legacy meter choice, individual visibility and optional remaining/maximum values. Team standings are vertical, sorted by points, with team-coloured player markers/names.
- One sound choice: **modern / legacy / off**. Modern uses preview 30 audio, including the supplied hitmarker on every player death; retain the original legacy bank.
- Server favourites stay above other matching results. Sort/search changes return to the top; async discovery follows the top until deliberate navigation. Keep search, Back and refresh usable.
- Import settings never edits the source installation. Preserve backups, atomic replacement and managed autoexec overrides so later edits survive restart. Report unsupported binds/settings; do not promise a literal full clone.
- RCL identity comes from flat, accurate match trails and the ring, subtle yellow-green focus and the approved original crest. No projected 3D crest, fake pre-drawn maze routes or short decorative tails. Preserve the approved icon artwork/animation; Windows controls pinned/grouped icon display.

## Working and verification rules

- Inspect Git status before editing. Preserve unfinished work; do not reset, clean or copy an older preview over it. Coordinate file ownership if others are editing.
- Preserve existing line endings. `.gitattributes` keeps upstream trees byte-exact; do not normalize them wholesale.
- Use the engine's `BeginQuads` / `BeginTriangleFan` / `RenderEnd` helpers, not raw `glBegin/glEnd`. Keep menu animation allocations, decoding and expensive work out of gameplay.
- Build serially: release and smoke builds share dependency outputs. Stop only your own test processes before rebuilding. Use isolated profiles; never overwrite the user's Steam install or saved settings.
- Run focused checks from BUILD.md, inspect visual changes at normal and small resolutions, and test real mouse/keyboard behaviour when focus is involved. Synthetic SDL events do not prove native Windows click handling.
- Never ship `LightSmoke`. Verify the extracted release, source revision, binary hash, dependencies and clean initial profile. Update docs with exactly what passed, failed or remains unverified.
- Keep durable decisions here and changing status in HANDOFF.md. Do not describe an unbuilt/unpublished working tree as a released preview.

Reference for this documentation convention: [OpenAI workflow guidance](https://developers.openai.com/cookbook/examples/codex/iterating-development-workflows-with-codex).
