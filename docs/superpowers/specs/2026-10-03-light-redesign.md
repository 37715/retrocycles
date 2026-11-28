# Light redesign: first playable edition

Status: visual/audio direction approved on 2026-10-03. User changed the target to a downloadable native desktop game, with Steam as a future distribution target. No implementation or native build has been verified.

## Intent

Reimagine the native game as a minimal, light, contemporary lightcycle game. Replace the visible art, sound identity, and primary interface while retaining the original C++ simulation and game rules. The player's success criterion is a recognisably new, cohesive game that still drives and collides like Armagetron. Windows is the initial target, matching the user's host. The executable uses native SDL/OpenGL and native networking. Browser work is no longer in scope.

The first edition covers a complete local match against the existing AI, from launch through play, pause, and results. Existing online play remains accessible through an advanced entry; a redesigned online server browser follows after the local experience is verified. This is a sequencing decision, not removal of multiplayer. Delivery is a portable Windows folder and ZIP with executable, assets, required DLLs, notices, and launch instructions. Steam upload, store setup, achievements, and Steamworks integration are separate distribution work.

## Art direction

- Canvas and arena: warm ivory #F4F2EB, with a slightly darker floor #E7E6DF and ink #22252A for information.
- Player accents: cobalt #365DDB, coral #DD654F, jade #287E70, violet #805BB4. These are initial art tokens, subject to in-game contrast checks. Preserve player/team identity in online games rather than forcing every player into four colours.
- Floor: matte, low-contrast grid marks giving motion and distance cues. No metallic panels, busy texture noise, mirror floor, or star field in the new theme.
- Cycles: compact geometric bodies with a distinct front and rear, a dark grounding shadow, and one strong identifying colour. Visual size must not imply a different collision footprint.
- Trails: solid, clearly readable coloured planes with a darker edge and restrained shading. Retain exact world-space trail geometry and visible holes. Avoid bloom, translucent stacks, or fades that conceal a live collision surface.
- Arena boundary: quiet architectural edges with enough contrast to recognise at speed. Visual changes do not change arena geometry.
- Crashes: a brief geometric scatter and restrained colour pulse. Remove visual clutter while preserving the timing and clarity of death feedback.
- Typography: packaged sans serif with tabular numerals. Regular and medium weights, generous spacing, sentence-case labels. Font choice and redistribution licence are recorded with the asset. Generate an atlas compatible with the native font renderer for the first edition.
- Camera: retain the existing chase behaviour, field of view, and look controls for the initial comparison. Camera redesign is a separate decision because it changes perceived handling.

## Interface

The launch view has a small title, a short controls hint, and three primary actions: Play, Settings, and How to play. A quiet secondary Online / Advanced entry retains access to the existing server browser and deeper configuration.

Play starts the existing single-player flow and uses the same baseline match settings. It does not silently select easier physics or modify AI difficulty. The initial tutorial's temporary settings must be accounted for explicitly when comparing behaviour.

Settings initially exposes player name, sound level, fullscreen/windowed mode, and the existing control bindings through native menu actions. Advanced settings remain reachable. The title menu also includes Quit; Escape backs out or resumes as appropriate. Mouse and keyboard can operate primary menus, with visible focus.

During a match, the HUD shows speed, rubber, brake reservoir, score, and round state. It reads actual engine values. Use compact text and thin bars at the edges, keeping the centre clear. Colour is supplemented by names or labels.

Escape opens a simple menu with Resume, Settings, and Leave match. Existing local pause semantics and online simulation behaviour are retained. Round and match results use the engine's outcomes, with a clear next action. The redesign must never draw a working-looking button whose action is unconnected.

Desktop keyboard controls retain the existing turn, brake, and look semantics. Test common desktop resolutions, windowed/fullscreen transitions, and high-DPI text. Phone and touch UI are outside this native edition.

## Sound

Create an original small sound set: a smooth loop for cycle motion, a short precise turn transient where the engine supports it, a soft textured scrape, and a compact crash impact. Menu focus and activation sounds are subtle and optional. Do not add a continuous music bed in the initial edition.

Use the engine's existing speed-dependent pitch, spatialisation, and event triggers. The current source reuses expl.wav for multiple events; distinct sound roles therefore require edition-specific path changes rather than blindly replacing that one file. Audio format must be checked against the native audio loader before generation. Loops must join cleanly, samples must not clip, and volume settings must persist. Verify muted audio and missing audio devices without making gameplay depend on sound initialisation.

## Implementation boundary

Recommended approach: retain the native engine and existing renderer initially, replace assets and narrowly scoped rendering routines, and simplify the native C++ menus and HUD. Reuse the existing menu actions for starting matches, changing settings, leaving matches, and quitting.

Alternatives considered: an asset-only reskin is simpler but cannot deliver the requested menu and HUD; replacing the entire renderer offers more flexibility but greatly enlarges the first milestone. A full game rewrite conflicts with preserving the existing mechanics.

The user's native-game request supersedes the repository's browser-only contribution restrictions for this fork. Isolate the redesign with an `AA_LIGHT_EDITION` build definition and client-only guards so the original native presentation remains buildable for comparisons. Dedicated server and shared simulation code must remain unchanged. New native build and asset tooling belongs in native/light; presentation helpers belong beside the native renderer/UI they serve. Do not spend effort deleting the old web port during the first edition.

The native interface reads existing game state and invokes existing menu callbacks. It does not introduce JavaScript, a browser wrapper, or a new physics interface. Preserve the menu event lifecycle and standalone/online pause distinctions. Mouse clicks on menu entries must never leak through as driving inputs.

Relevant files include src/tron/gFloor.cpp, gCycle.cpp, gWall.cpp, gExplosion.cpp, gHud.cpp, gGame.cpp (MainMenu), gLogo.cpp, src/ui/uMenu.cpp, src/render/rFont.cpp, and native/light. Preserve gCycleMovement, collision topology, AI, network prediction, and gameplay configuration. Rendering code can contain stateful work; review such work before bypassing any old draw path.

## Build and verification

The checkout is based on 38bbf2d329190d81fa02bff74da695c1804188e5. The Windows host has GNU Make, CMake, Node, Python, Git Bash, and a Visual Studio 2022 BuildTools installation. No MinGW compiler was found on PATH. Upstream documents the supported Windows route as MinGW/Code::Blocks. Its Windows project definitions are in the separate build_codeblocks repository. The retrieved revision c633fa6599c888d92156648a882d76f3ca15b610 matches the pin in this game's docker/scripts/fix_gits.sh; the associated winlibs pin is d03e20bf8973a6cbd1e0ecb47dd8333c5614b139.

First establish an unchanged native build using the pinned upstream project definitions and dependency bundle. Prefer a project-local compiler/toolchain and a repeatable command-line build. Verify architecture compatibility before linking the old prebuilt libraries: the upstream project is Win32, so do not mix those libraries with a 64-bit compiler target. Do not replace SDL or change renderer APIs in the baseline step. If a modern 64-bit toolchain requires rebuilding dependencies, treat that as a separate build task after the initial baseline rather than an implicit physics change.

Once the baseline works:

1. Record the original camera, controls, game settings, frame time, and a complete local match.
2. Build the dedicated baseline and changed build with the same toolchain and compare deterministic code/data or normalised artefacts. Account for native executable timestamp metadata before using byte identity as a check. This protects shared server code but does not alone prove client physics equality.
3. Exercise representative fixed-input simulation cases and compare cycle positions, directions, speed, rubber, brake reservoir, wall state, and outcomes against the baseline at common simulation times. Use the recorder only after confirming it actually covers a playing round; idle startup recordings do not validate physics.
4. Verify launch, play, pause/resume, settings persistence, death, results, restart, and the retained online entry.
5. Inspect screenshots of real gameplay at 1280x720 and 1920x1080, including a high-DPI configuration. Check near-wall visibility, trail gaps, player distinction, and bright-background HUD contrast.
6. Listen to engine, turn, scrape, and crash sounds in play; verify seamless loops, no clipping, working volume, and successful launch without audio hardware.
7. Compare long-round frame times on the same machine. Native execution removes browser overhead, but smooth performance must be measured rather than assumed.

## Completion criteria

The first edition is complete when a locally built Windows game provides the new arena, cycles, trails, effects, sound set, launch menu, HUD, pause menu, and results; the controls work through a whole match; the relevant behaviour comparisons pass; the output is visually and audibly inspected; and the portable ZIP launches from an extracted folder without a development toolchain. Remaining device coverage and inherited defects are reported explicitly. Retain upstream attribution and licence notices and include the corresponding modified source/build instructions with the deliverable.

No remote publication is part of this design approval. The first reviewable result is a native executable; Steam distribution follows after the game itself is ready.
