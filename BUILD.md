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

In a Git checkout, bootstrap also fetches the official upstream `v0.2.9.3.1`
tag into `refs/rcl/upstream/v0.2.9.3.1` and verifies its identity against
`source_base`. That pin is an annotated tag object. It is absent from this
repository's imported history; a full clone alone does not provide the baseline
used by the turn regressions. Bootstrap rechecks this tag with GitLab when run.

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

Packaging requires a clean Git checkout at the same revision as the build manifest.
It rejects smoke/debug builds, changed executables, mismatched dependency pins,
and source changes since the build. A source ZIP can be built, but packaging a
new deliverable requires a Git checkout with its source committed.

The package script checks the executable hash, icon, dependency closure, original assets and empty profile, then creates runtime and source ZIPs. It currently names preview/source **18**, but that is a filename setting, not evidence of release readiness. The source archive includes AGENTS.md, BUILD.md and HANDOFF.md.

Before delivery, inspect `build-manifest.json`: intended revision, `modified_source: false`, `smoke_driver: false`. Extract the runtime to a fresh directory, launch it there, check the reported fixes and quit normally. Confirm its executable hash matches the manifest; ensure the source ZIP represents the same revision. Do not overwrite an older user's profile to update a build.

## Windows CI test builds

`.github/workflows/windows-client.yml` builds on Windows Server 2022 for pushes
to `og-0.2.9-ui` and `rcl/**`, pull requests targeting `og-0.2.9-ui`, and manual
runs. It checks out full history for the turn regression, bootstraps the pinned
i686 toolchain, runs the source/turn/replay/package checks, builds `LightRelease`,
and validates the packaged ZIPs. Build outputs and dependencies stay beside the
checkout; no local Windows workspace or Steam installation is required by CI.

After a successful run, open GitHub **Actions → Windows competitive client →
the run → Artifacts** and download `windows-client-<commit>`. It contains runtime
and source ZIPs, `SHA256SUMS.txt`, the build manifest and test-build instructions.
Packages are retained for 14 days; failure diagnostics are retained for 7 days.
These are test artifacts, not GitHub Releases or approved preview releases.
GitHub documents artifact downloads [here](https://docs.github.com/en/actions/how-tos/manage-workflow-runs/download-workflow-artifacts).

On Windows, extract the downloaded artifact, compare the ZIP hashes with
`Get-FileHash -Algorithm SHA256`, then extract the runtime ZIP to a fresh folder
and use `Launch.cmd`. Report the manifest's `source_revision` with test results.
Verify physical click-to-type in server search, the recorded queued-turn maze
sequence, and menu replay appearance/navigation at normal and small resolutions.
Passing CI does not establish native input behaviour or online Steam parity.

For a private repository, developers need repository access to fetch/push and
download artifacts. The job uses read-only repository permissions and the normal
GitHub Actions token; it needs no RCL production credentials. Signing, automatic
updates and release promotion are separate work.

Hosted release builds and packaging now pass. The personal-menu navigation and
800x600 / 1920x1080 captures and pointer-hover layout checks passed at
`6fcf2e10`; see [verification evidence](docs/evidence/classic-ui/personal-hub-polish/README.md). The smoke
job installs SHA256-pinned Mesa llvmpipe in its own directory for reliable hosted
OpenGL captures. These test DLLs are never added to the release ZIP.

## Personal hub checks

The native profile protocol has a standalone test, also run by Windows CI:

```powershell
python native/classic-ui/tests/test_personal_protocol.py --cxx ..\toolchain\w64devkit\bin\g++.exe
```

The Light build links the Windows WinHTTP system library and stages the actual
RCL rank artwork under `personal-ranks/`. The backend is provided by the separate
dashboard repository; see its `docs/CLIENT_PERSONAL_HUB.md` for migration, protocol
and deployment. No backend secrets are needed to build or package the client.

After extracting a test build, test the account icon from every screen. Approve
only when the website code matches the game. Verify profile/ranks/history against
the website, guest leaderboard access, mode/page navigation, missing-data states,
restart persistence and sign-out. Check physical mouse input, keyboard focus and
small-window layout. Never use a smoke build to validate real account linking:
`AA_TEST_DRIVER` deliberately disables network, browser and credential operations.

The menu's account connection is distinct from legacy player/game-server login.
It reads profile information only; joining the ranked queue from the client is
not part of this integration. This feature does not alter gameplay acceptance
requirements in HANDOFF.md.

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
