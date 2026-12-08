# Unfinished code handoff — 7 December 2026

## Start here

The user is transferring the project to an agent with more knowledge of the game/playerbase. This handoff documents existing work; it does not declare the next release ready.

- Repository: https://github.com/37715/retrocycles, branch `og-0.2.9-ui`.
- Last published build: **classic preview 17**, source HEAD `1b0bc3bee2914621f461b972ea62adccdedd58e2`.
- **This branch contains an unfinished preview 18 source snapshot, not a release.** The handoff commit includes the turn correction, replay, search diagnostics/tests, documentation and portable evidence. Preview 17 remains the last published build.
- Before this handoff commit, a dirty release build compiled successfully; it was **not packaged/published**. Its manifest names the preview 17 source revision with `modified_source: true`. Rebuild from the handoff commit before testing its exact source. Packaging filenames and some draft docs already say 18; that does not mean 18 shipped.
- Read AGENTS.md for product constraints and BUILD.md for reproducible commands. Existing acceptance/investigation files include historical preview 17 results; this document distinguishes the newer findings.

## Windows build workflow follow-up — RCL-490

The RCL workspace checkout is `/data/rcl/retrocycles`; build workflow work is on
`rcl/windows-build-workflow`. See [RCL-490](https://linear.app/retrocyclesleague/issue/RCL-490).

- Added a Windows CI job for the native branch, with pinned compiler/dependencies,
  existing turn/replay checks, release packaging, artifact hashes and failure logs.
- A fresh clone revealed that the turn regressions' upstream baseline is absent
  from this repository's history. Bootstrap now fetches the official annotated
  `v0.2.9.3.1` tag from GitLab and checks its exact object ID against the lock file.
- Packaging now rejects dirty or stale source, smoke/debug builds, wrong target
  metadata, mismatched dependency pins and an altered executable.
- Passed locally on Linux: seven packaging regression tests; upstream source/asset
  boundary; generated kill patterns and replay data; stock turn-queue reference;
  native replay sampler contracts and 109 independent reference samples; actionlint
  1.7.7 workflow validation; whitespace checks. Existing file line endings retained.
- **Not yet verified:** the first hosted Windows build, bootstrap/build/package
  execution on Windows, the x87 regression with the pinned Windows compiler,
  physical search clicks, online turns and replay appearance. This was the initial
  workflow-setup state; the subsequent hosted build and personal-menu checks
  below passed, and PR #5 publishes the branch through the connected fork.

The preview 18 gameplay/UI acceptance gates below still apply unchanged.

## Personal hub revision — RCL-491

PR: https://github.com/37715/retrocycles/pull/5 (fork branch `rcl/personal-hub`).
The first Windows CI build of commit `3dc2fab3` passed. User acceptance rejected
that version's sidebar, tabs and hand-drawn account icon, and found live API 404s.

The revision restores the original `uMenu` home renderer, Manrope wordmark,
replay artwork, row sizing and subtle focus. Profile, leaderboard mode selection,
each leaderboard, history mode selection and each history are distinct menus
with nested Back navigation. The account icon uses the exact website Nav SVG,
rasterized with CairoSVG at 96px, tinted and snapped to a square device-pixel
rectangle. Rank artwork remains the canonical dashboard assets.

The companion backend is live at dashboard revision `cc4e2392`; all three public
boards, sign-in start/pending and the browser login redirect passed live checks.
Deployment details are recorded in `docs/CLIENT_PERSONAL_HUB.md`. Browser approval grants
only read-only personal access, persisted in Windows Credential Manager. Neither
queue membership nor gameplay/server authentication is changed.

Passed: Windows release build/package, native protocol, seven packaging tests,
upstream boundary, turn/replay checks, and actual menu captures at 800x600 and
1920x1080 with nested Back navigation and GL state assertions. Tested code:
`a4590922`; [run and captures](docs/evidence/classic-ui/personal-hub/README.md).
The capture runner uses pinned Mesa llvmpipe only in the smoke directory to avoid
hosted GDI OpenGL limitations; release packages retain the normal renderer.
Twenty backend tests and live endpoint checks passed. Synthetic keyboard checks
do not establish physical mouse behaviour or real user browser approval.

Fortress history remains unsupported; recent histories contain up to twelve
matches per supported mode. Font coverage remains Latin-1. The earlier gameplay,
search and replay acceptance gates below still apply.

## Personal hub visual refinement — 8 December 2026 (RCL-491)

User feedback: the detailed client screens still feel oversized and less clean
than the website, particularly capitalization, buttons, type and rank emblems.

The local follow-up bounds detail-page content to 1200 pixels wide and an
840-pixel vertical layout. Manrope has an explicit 11–26 pixel hierarchy,
responsive small-window sizing and the existing small/normal preference. Profile
rank cards are shorter, leaderboard surfaces are neutral, and secondary actions
are text-sized 30-pixel controls. Rank artwork is 24 pixels in standings and
40–44 pixels in profiles/performance; medals and flags are also bounded. Rank
labels and units are lowercase while player, server, team and event names retain
their supplied casing. Original home rendering and the account icon are intact.

Pointer coordinates use the same content transform as rendering. The Windows
smoke driver now checks control bounds, overlap and pointer hover alignment
alongside its existing navigation/screenshots. This is synthetic pointer coverage,
not physical Windows mouse acceptance.

Passed: Windows release build/package, source/asset boundary, turn/replay,
native protocol and seven packaging regressions. Actual native captures and
navigation, control bounds, overlap and pointer-hover alignment passed at
800×600 and 1920×1080 with GL=0. The new captures were visually inspected.
The downloaded package's digest, clean/non-smoke manifest and executable hash
were independently checked. Tested source: `6fcf2e10`; the original local
`9778a49d` has the identical tree and is preserved on `rcl/polish-local-9778a49d`.
PR #5's fork branch now includes this follow-up with explicit user push approval.

[Run, current screenshots and test package](docs/evidence/classic-ui/personal-hub-polish/README.md).
Physical Windows mouse input, real browser approval and existing gameplay
acceptance remain manual. This is a verified test build, not an approved release.

## 1. Queued turns — reproduced, local correction, online confirmation pending

The user compares against **Retrocycles through Steam**. Reproduction on a mazing server: right, triple-left, right, double-left, right (`RLLLRLLR`). Their first spaced attempt completed the shape; starting the second square while previous turns were pending spiralled into self-death.

The diagnostic recording shows ordered forwarded presses, no bind rejection, prediction enabled, turn memory 3, and 0.1-second turn delays. The failure was not established by the earlier all-inputs-at-once overflow model; the live trace changed the diagnosis.

With the shipped GCC/x87 configuration and the production deadline/drain/enqueue code:

```text
stock first attempt:          RLLLRLLR
stock queued second attempt:  RLLLLLRR
patched first attempt:        RLLLRLLR
patched second attempt:       RLLLRLLR
```

Cause demonstrated in the isolated regression: storing the deadline as float can put the simulation time about 97 ns below a recomputed extended-precision deadline. `Turn(front)` then refuses the turn and its normal enqueue/overflow branch changes the queue. The old pending drain unconditionally removed the front afterward, reordering it.

Unreleased fix in `src/tron/gCycleMovement.cpp`: consume the front only on success; otherwise undo the single append/pop-back mutation and retain the original queue for retry. Direct input overflow, turn memory, delays and the rest of movement stay unchanged. The exact modified file hash is recorded separately under `compatibility_fixes` in `native/classic-ui/upstream.json`.

Tests passed: `turn_precision.py` and `turn_queue_reference.py`; read-only review found no actionable defect. The compiled fixture uses real source blocks but a clock-only world stub. **It is not an online playtest.** Steam's exact compiler/precision settings have not been established; do not claim that comparison is fully explained or parity proven.

Next: review the patch, build the same release the user will run, verify the timed maze sequence and preserve ordinary turn/overflow behaviour. Do not change defaults or global compiler precision as a speculative workaround.

## 2. Server search — unresolved

User report: clicking the field does not let them type.

- Synthetic SDL click/key tests passed previously, including zero-Unicode letter fallback. These were insufficient evidence of the user's native click path.
- In actual released preview 17, keyboard Tab focus plus physical `m`, `a`, `z` filtered the online list to eight matches.
- Actual click testing was obstructed by a Windows firewall overlay. A later manual test was stopped by the user's Escape key. No successful native click fix has been demonstrated.
- Candidate cause only: SDL 1.2 windib delivers button events using cached cursor coordinates, then updates cursor motion after pumping Windows messages. Fast move+click may therefore use the old position.
- Current changes to `gServerBrowser.cpp` add diagnostics and a stronger native test, **not a production focus fix**.
- Last executed new native browser test failed at discovery phase 4 (exit 3). Test setup was subsequently adjusted to establish mouse focus/position via WM_MOUSEMOVE, warp and pump, with better assertion diagnostics. That adjustment has **not been rerun successfully**.

Optional `RETROCYCLES_SEARCH_TRACE=1` writes `var/search-input-trace.txt` in the active profile: click/current coordinates, focus and event classes, without query text or character values. Default is off.

Next: reproduce click-to-type in the actual release/window/profile, collect the trace, fix the confirmed cause, and rerun the native regression. Do not report keyboard-only or synthetic success as a click fix.

## 3. Menu background — actual match replay implemented, unreleased

Preview 17's decorative routes were rejected: short tails, tips following pre-drawn paths and missing ring. The approved direction is the RCL hub's actual match playback, retaining the subtle flat appearance.

The implementation uses the unchanged public website JSON from `native/classic-ui/replay/`: eight riders, 3501 points, recorded turns/deaths, 400-unit trails, eight-second dead-wall retention and shrinking ring. No inferred paths or trajectory simplification. Provenance and SHA256 are included.

`rClassicMenuReplay.h` samples it; `rLightUI.cpp` caches playback at 24 Hz, website speed 0.55x, with loop hold/fade. It renders in the menu only.

Passed: 109 independent website samples (maximum numeric difference 5.68e-14), full timeline/edge cases and native render frames at 6/20/35.5/38.8/0.05 seconds, GL error 0. Sampler median about 18 microseconds on this machine; that is not an FPS guarantee. User has not yet approved the new rendered result. Keep the original approved Windows crest/animation unchanged.

## Local checkout and evidence

Active checkout (Windows path; Documents/Codex resolves to the same workspace on D:):

```text
C:/Users/ellis/Documents/Codex/2026-10-05/codex-threads-01a10203-af87-7421-a13d/work/classic-ui/armagetronad
```

Relative to that root:

| Location | Contents |
| --- | --- |
| `../../evidence/turn18-user/` | Copied diagnostic, precision analysis, generated fixtures and `regression/results.txt` |
| `../../evidence/replay18-source/` | Captured public website implementation/data and independent references |
| `../../evidence/replay18/` | Native screenshots and render check |
| `../../evidence/browser18/` | Failed phase-4 native test logs |
| `../../evidence/search18-manual/` | Isolated manual-test profile; interaction verification was interrupted |
| `../../../outputs/retrocycles/` | Previously delivered runtime/source ZIPs, including preview 17 |
| `docs/evidence/classic-ui/` | Committed verification history and draft next-preview acceptance |

The GitHub snapshot includes [portable handoff evidence](docs/evidence/classic-ui/handoff-preview18/README.md): the turn-only input trace, precision analysis, regression output, last browser failure, replay validation and a native screenshot. The trace contains numeric game state and turn labels, with no names, chat, credentials or profile contents. Replay data and reproducible tests are also in the repository. The external folders above are optional local working evidence; personal profiles and generated binaries are not committed.

## Finish order for the next agent

1. Check out this branch, review the handoff commit and any later dirty changes, and confirm the actual source/build revision.
2. Finish search diagnosis and verify the turn correction in the intended runtime.
3. Check replay appearance at normal/small resolutions and normal menu navigation.
4. Update draft acceptance honestly, commit the intended changes, rebuild release, package and verify the extracted files.
5. Deliver one current build containing all accepted work. The user explicitly does not want to test obsolete or partial builds.

## Hub detail follow-up — RCL-491

The next client revision expands the separate personal screens with coloured
rank artwork, country flags, season metrics, placement distributions, recent RP
form, searchable/clickable public standings, dedicated performance pages,
Fortress recent history and canonical tournament honours. The restored home is
unchanged. Buttons share aligned hit areas, restrained surfaces and explicit
hover/keyboard focus. Art comes from the actual hub; provenance is packaged.

Read-only v2 presentation endpoints keep v1 installations compatible. Account
approval, token storage, revocation and gameplay remain unchanged. Missing
statistics stay missing. Form charts show recorded RP changes, not fabricated
absolute progression. Recent histories remain bounded (12; Fortress feed 10);
honours expose the latest 60 with the full recorded count. Physical input still
requires Windows user acceptance. Windows release/package and native navigation/capture checks passed for
`20f9ccf2` at both resolutions. See the updated [evidence](docs/evidence/classic-ui/personal-hub/README.md).
The detailed backend is deployed at `85956055`; live verification is recorded
in the dashboard runbook.
