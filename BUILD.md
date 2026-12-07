# Build the Windows client

Run commands in PowerShell from this repository's root. Install Git and Python 3 (`python` on PATH). Use a dedicated parent directory: dependencies and build outputs live beside the checkout.

## Fresh checkout

```powershell
git clone --branch og-0.2.9-ui https://github.com/37715/retrocycles.git armagetronad
Set-Location armagetronad
.\native\light\bootstrap.ps1
.\native\light\build.ps1 -Variant Light
```

Bootstrap downloads the SHA256-pinned **w64devkit i686 / GCC 14.1.0** compiler and checks out the dependency revisions in `native/light/toolchain-lock.json`. It requires network access on first setup. Do not substitute a 64-bit compiler or reuse mismatched dependency checkouts.

Output: `../native-build/LightRelease/retrocycles.exe` with assets and DLLs alongside it. Build release and smoke **one at a time**; they share `../native-deps`.

A fresh clone of this branch retrieves the unfinished preview 18 source snapshot and handoff docs. Preview 17 is still the last published build; read HANDOFF.md before testing or releasing anything.

## Run safely

Launch `../native-build/LightRelease/Launch.cmd` from Explorer. It changes to the runtime directory and stores settings in that runtime's `profile` folder.

Launching the executable directly can use `%APPDATA%/Armagetron` instead. Match the user's actual launch method when diagnosing settings; use a separate profile for tests. Do not test by replacing Steam files.

## Focused verification

```powershell
python native/classic-ui/verify_upstream.py
python native/classic-ui/generate_kill_patterns.py --check
python native/classic-ui/replay/generate.py --check
python native/classic-ui/tests/turn_queue_reference.py

$compiler = (Resolve-Path ../toolchain/w64devkit/bin/g++.exe).Path
python native/classic-ui/tests/turn_precision.py --compiler $compiler
python native/classic-ui/tests/test_menu_replay.py --cxx $compiler
git diff --check
```

The replay and precision tests are part of the **unfinished source snapshot** at handoff. The turn tests require Git history containing the pinned baseline. The precision test intentionally reproduces the stock failure with x87 and compares the corrected drain; it stubs world movement to a clock and does not prove online parity.

For native interaction/render checks:

```powershell
.\native\light\build.ps1 -Variant Light -Smoke
```

This creates `../native-build/LightSmoke`. Select a test with the process environment variable `RETROCYCLES_SMOKE` (e.g. `replay`, `browser`, `turn-input`, `menus`) and run with an isolated user/config directory. The driver can move focus, exit automatically and write `*-checks.txt` / PPM captures in its working directory. Inspect exit status and assertions. Unset the variable afterward. Never distribute this executable. The current native browser regression is **not passing/verified**; see HANDOFF.md.

## Package only after validation

Commit the intended source, rebuild release, then:

```powershell
.\native\light\package.ps1 -Variant Light -Destination ..\release
```

The package script checks the executable hash, icon, dependency closure, original assets and empty profile, then creates runtime and source ZIPs. It currently names preview/source **18**, but that is a filename setting, not evidence of release readiness. The source archive includes AGENTS.md, BUILD.md and HANDOFF.md.

Before delivery, inspect `build-manifest.json`: intended revision, `modified_source: false`, `smoke_driver: false`. Extract the runtime to a fresh directory, launch it there, check the reported fixes and quit normally. Confirm its executable hash matches the manifest; ensure the source ZIP represents the same revision. Do not overwrite an older user's profile to update a build.

## Existing-machine shortcut

This workspace reuses a compiler outside the checkout. From the active repository:

```powershell
python ../../build_isolated.py . --variant Light
python ../../build_isolated.py . --variant Light --smoke
python ../../package_isolated.py . --variant Light --destination ../../../outputs/retrocycles
```

Run those separately, as needed. They are **local wrappers, not committed build requirements**. For standalone tests here, the existing compiler is:

```text
C:/Users/ellis/Documents/Codex/2026-10-03/https-github-com-escapedcat-armagetronad-web/work/toolchain/w64devkit/bin/g++.exe
```

The local `../../run_classic_probe.ps1 -Name <evidence-folder> -Mode <mode>` runs smoke tests with isolated profiles and captures evidence. It opens a test process; do not invoke it during the user's match.
