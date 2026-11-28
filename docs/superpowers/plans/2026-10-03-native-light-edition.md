# Native Light Edition Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:executing-plans to implement this plan task-by-task if the user chooses direct execution, or superpowers:subagent-driven-development if the user chooses delegation. Steps use checkbox syntax for tracking.

**Goal:** Deliver a portable Windows game with the approved light art direction, original sound set, and simplified native menus while retaining Armagetron's mechanics.

**Architecture:** Keep the existing native C++ simulation, SDL input/audio, and OpenGL renderer. Add an opt-in AA_LIGHT_EDITION presentation variant, reuse native menu actions, and package the executable with its data and DLLs. The original native variant remains a comparison baseline.

**Tech Stack:** C++, existing SDL 1.2/OpenGL libraries, pinned upstream MinGW/Code::Blocks project definitions, Python asset tooling, PowerShell build/package orchestration.

**Spec:** ../specs/2026-10-03-light-redesign.md

## Global constraints

- Windows is the initial target. Delivery is a portable folder and ZIP.
- Preserve gCycleMovement, collision topology, AI, network prediction, and gameplay configuration.
- Gate presentation changes with AA_LIGHT_EDITION and exclude them from dedicated builds.
- Keep camera behaviour and the baseline gameplay settings for comparison.
- Native engine menus and audio replace the proposed browser interface; no Emscripten setup is required.
- Retain attribution and licence notices and provide corresponding modified source/build instructions.
- Steam upload, store setup, achievements, and Steamworks integration are separate distribution work.

## Review focus

1. A menu click or released Escape key must not become a driving input after resuming; verify in Task 4.
2. Old saved preferences must not silently restore the old theme or overwrite gameplay settings; verify isolated edition storage and settings persistence in Tasks 1 and 4.
3. A visually fading wall can still be collidable; compare live wall gaps and end times in Task 3.
4. No audio device, mute, or focus loss must not prevent play or leave a stuck engine sound; verify in Task 5.
5. The extracted ZIP must work from a path containing spaces with no compiler or checkout available; verify in Task 6.

## Task 1: Reproducible native baseline

**Files:** Create native/light/build.ps1, native/light/package.ps1, native/light/toolchain-lock.json, native/light/README.md. Generate build files and intermediates under the chat's work directory. Read src/win32/config.h, config_common.h, src/config_ide.h, and the pinned upstream Code::Blocks projects.

**Interfaces:** `build.ps1 -Variant Classic|Light -Configuration Release|Debug` produces an executable and a machine-readable build manifest containing source revision, compiler version, architecture, dependency revisions, and output path. `package.ps1 -Variant Classic|Light -Destination <absolute path>` assembles the exact runtime dependency set.

- [ ] Retrieve winlibs at d03e20bf8973a6cbd1e0ecb47dd8333c5614b139. The existing build_codeblocks checkout is c633fa6599c888d92156648a882d76f3ca15b610. Inspect its library architectures and compiler requirements before selecting a compatible project-local MinGW toolchain; record exact download and hash in the lock file.
- [ ] Copy the upstream build definitions into a generated workspace, changing only source/output paths and necessary compiler compatibility flags. Preserve the original definitions for diagnosis. Use their explicit translation-unit list, not a recursive source glob that can pull in other main functions or browser code.
- [ ] Stage data with PowerShell file operations. Translate the necessary parts of makedist.bat rather than executing its hard-coded paths and pause command. Preserve the distinction between resource/proto and resource/included and verify languages.txt and aiplayers.cfg are generated correctly.
- [ ] Run the same batch build entry point used by upstream, against the generated workspace:

```powershell
& $codeblocksExe /ns /nd $workspaceFile --build '--target=Win32 Release'
if ($LASTEXITCODE -ne 0) { throw 'Native build failed; inspect the retained build log.' }
```

- [ ] Require a real compiled executable before proceeding. Launch with the staged data directory and an isolated writable test profile; confirm a complete local match, movement, collision, sound, and clean quit. Preserve logs and screenshots as the baseline. If the old dependency bundle requires compatibility fixes, constrain them to build/platform code and rerun this baseline.
- [ ] Implement the Light variant's opt-in flag and separate profile path without changing its presentation yet. Both variants must still run. Do not claim that a downloaded upstream executable proves a local build.

## Task 2: Baseline behaviour comparisons

**Files:** Create native/light/tests/compare_traces.py and native/light/tests/fixtures/; add test-only instrumentation under native/light/tests/ with narrow call sites at an existing completed simulation-step boundary. Read src/tools/tRecorderInternal.cpp and src/tron/gCycleMovement.h before adding instrumentation.

**Interfaces:** A trace record contains simulation time, cycle ID, position, direction, speed, rubber, brake reservoir, alive state, and wall endpoints/lifetime. The comparator takes two JSONL traces and reports the first divergence. Exporting must not consume random values or alter timesteps.

- [ ] Confirm record/playback can capture an actual native graphical round. Make a known-input fixture for turns, braking, wall acceleration, rubber contact, a tight gap, and death. Preserve random seed, arena, game settings, and compiler settings.
- [ ] Test the comparator with identical traces and deliberately changed positions, times, wall endpoints, and rubber values; assert it rejects each meaningful divergence and rejects incomplete runs. Use the standard Python unittest runner.
- [ ] Compare Classic against itself first to identify any nondeterminism. Compare Classic against the unchanged Light variant at common simulation boundaries, with an explicit numerical tolerance only if supported by the control runs.
- [ ] Record a long-round frame-time baseline and the camera/control configuration. Verify the fixture did not accidentally use the reduced-speed first-run tutorial when the comparison intended a normal match.

## Task 3: Arena, cycle, trail, and effect art

**Files:** Create native/light/assets/ and native/light/tools/generate_assets.py; modify presentation sections of src/tron/gFloor.cpp, gCycle.cpp, gWall.cpp, gExplosion.cpp, gLogo.cpp and relevant clear/background drawing code located during implementation. Add a small shared palette header beside the native presentation code.

**Interfaces:** The Light package substitutes its own asset paths in the staged runtime data. The palette exposes floor, background, ink, and four accent RGB values. Rendering reads original cycle/wall positions; it does not write movement state.

- [ ] Define the approved colours explicitly:

```text
background = #F4F2EB
floor      = #E7E6DF
ink        = #22252A
cobalt     = #365DDB
coral      = #DD654F
jade       = #287E70
violet     = #805BB4
```

- [ ] Generate geometric floor/grid and simple cycle materials deterministically. Use code-generated geometric assets rather than introducing photographic textures. Package generation sources and parameters with the art.
- [ ] Implement a matte light arena, restrained boundaries, compact geometric cycles, and opaque coloured trails. Retain exact positions, trail holes, lifetime, and existing camera behaviour. Preserve online player/team colours where they carry identity.
- [ ] Route only presentation changes through this pattern:

```cpp
#if defined(AA_LIGHT_EDITION) && !defined(DEDICATED)
    // Light edition presentation using the existing simulation state.
#else
    // Existing native presentation remains here unchanged.
#endif
```

- [ ] Replace noisy crash visuals with a short geometric effect. Review stateful work inside original rendering methods before bypassing them; trail-list maintenance is not automatically expendable art code.
- [ ] Run behaviour comparisons, inspect near-wall/gap/death screenshots at both target resolutions, and measure the same long-round scene. Correct contrast and occlusion issues before UI work.

## Task 4: Native title menu, HUD, pause, and results

**Files:** Modify src/tron/gGame.cpp (MainMenu), gHud.cpp, gLogo.cpp, src/ui/uMenu.cpp, src/render/rFont.cpp, and language resources for edition copy. Create focused light-theme helpers beside their native UI/render modules. Generate font atlas assets under native/light/assets/ with the font licence.

**Interfaces:** Reuse `sg_SinglePlayerGame`, `ret_to_MainMenu`, `StartNewMatch`, `se_SoundMenu`, `sg_PlayerMenu`, and existing configuration/control menu callbacks. HUD values are read from current native player/cycle state. Primary menu entries share one geometry definition for drawing and pointer hit testing.

- [ ] Generate a sans-serif atlas compatible with the native font renderer's glyph layout. Verify lowercase, digits, punctuation, and supported player-name characters; preserve fallback glyph coverage.
- [ ] Give the title screen Play, Settings, How to play, and Quit, with a secondary Online / Advanced entry. Connect Play directly to the original single-player action without rewriting match setup.
- [ ] Expose player name, volume, fullscreen/windowed mode, and controls through existing native settings. Keep deeper configuration and networking accessible behind Advanced.
- [ ] Restyle the menu layout with dark text, ivory background, strong visible focus, concise labels, and mouse activation. Add meaningful event tests for keyboard navigation, click activation, Escape, and focus changes. Menu actions must consume the triggering event before returning to driving.
- [ ] Replace the visible HUD with compact native speed, rubber, brake, score, and round indicators. Show engine-derived death/results information and connect replay/resume/leave actions to the original lifecycle.
- [ ] Walk title → settings → play → pause → resume → death → results → restart → quit with keyboard and mouse. Repeat with a saved profile. Check windowed/fullscreen changes and high DPI. Do not mark the primary menu complete while its actions are placeholders.

## Task 5: Original native sound set

**Files:** Create native/light/tools/generate_audio.py and native/light/assets/sound/; modify edition-specific sound selection in src/tron/gCycle.cpp and gExplosion.cpp, and native menu feedback hooks where needed.

**Interfaces:** Separate WAV assets for engine loop, turn, scrape, crash, focus, and activation. Native engine playback retains its speed modulation, event timing, stereo/spatial behaviour, and volume setting.

- [ ] Inspect the native loader's supported PCM format, sample rate conversion, and looping semantics before generating samples. Generate deterministic synthesis with documented parameters and sufficient headroom.
- [ ] Split the existing expl.wav reuse into the relevant edition-specific assets. Keep event triggers and physical calculations intact. Do not enable repeated sounds on events that previously had no trigger without checking actual play behaviour.
- [ ] Check files for supported headers, clipping, silence mistakes, and engine-loop seam discontinuity. Listen to the mixed result at low and high cycle speed and during a crash involving several players.
- [ ] Verify persistent volume, mute, focus loss/regain, and absent audio output. A sound failure must leave the game playable.

## Task 6: Native package and acceptance

**Files:** Finish native/light/package.ps1, native/light/README.md, native/light/ASSETS.md, and an acceptance record under docs/evidence/native-light/. Deliver the ZIP and corresponding source/build instructions in the chat's outputs directory.

- [ ] Rebuild Classic, Light, and the dedicated target using the recorded toolchain. Run the relevant behaviour comparisons and inspect differences in shared/dedicated output, accounting for PE timestamps and other build metadata.
- [ ] Complete one real match in the final package and exercise the primary menu paths. Inspect final screenshots at 1280x720, 1920x1080, and a high-DPI configuration. Listen to the actual game audio.
- [ ] Resolve every dependent DLL recursively and include the required redistributable files and notices. Exclude compiler tools, logs, user profiles, and intermediate files from the game ZIP.
- [ ] Extract into a new directory containing spaces, temporarily exclude development-tool directories from the launched process environment, and verify launch, audio, settings persistence, play, and quit. Test that the package does not require the source checkout's current working directory.
- [ ] Deliver the portable game ZIP, modified source/build instructions, asset provenance, and concise verification results. Mark any unverified hardware/online behaviour explicitly. Steam publishing follows a separate request and requires the relevant account/project access.

## Execution recommendation

Implement directly in this chat. The rendering, native menu lifecycle, and baseline comparison depend on shared engine context, so a single implementation thread is appropriate. Use an independent review after the complete change, if authorised by the chosen execution workflow. This plan awaits the user's review and execution choice; no product code has been changed.
