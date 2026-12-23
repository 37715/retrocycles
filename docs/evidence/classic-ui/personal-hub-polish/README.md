# Native personal hub visual refinement — RCL-491

Tested code: `6fcf2e10e7ad2f05e9864b0583c05d7973596e89`.
[Passing Windows run](https://github.com/jamie-legg/retrocycles-rcl-client/actions/runs/48118349051).
[Windows test package](https://github.com/jamie-legg/retrocycles-rcl-client/actions/runs/48118349051/artifacts/16193497593).

The follow-up reduces oversized type, controls and rank artwork. Content width
is bounded to 1200 pixels, with a compact type hierarchy, neutral standings,
shorter profile cards and quiet secondary actions. Rank labels and units are
lowercase; player, team, server and tournament names retain their casing.

Release compilation, clean packaging, source/asset boundary, turn/replay,
personal protocol and packaging regressions all passed. The actual native smoke
executable passed menu navigation, control bounds, overlap and pointer-hover
alignment at both resolutions, with GL=0. All captures below were visually
inspected. They are unchanged-pixel PNG conversions of native backbuffer PPMs.

| Screen | 800×600 | 1920×1080 |
| --- | --- | --- |
| home | [capture](800/personal-home.png) | [capture](1920/personal-home.png) |
| sign in | [capture](800/personal-sign-in.png) | [capture](1920/personal-sign-in.png) |
| leaderboard | [capture](800/personal-leaderboard.png) | [capture](1920/personal-leaderboard.png) |
| profile | [capture](800/personal-profile.png) | [capture](1920/personal-profile.png) |
| public profile | [capture](800/personal-public-profile.png) | [capture](1920/personal-public-profile.png) |
| performance | [capture](800/personal-performance.png) | [capture](1920/personal-performance.png) |
| history | [capture](800/personal-history.png) | [capture](1920/personal-history.png) |
| honours | [capture](800/personal-honours.png) | [capture](1920/personal-honours.png) |

The release artifact was downloaded separately: its SHA256 digest, both nested
ZIPs, source revision, clean/non-smoke flags and packaged executable hash match.
Artifact SHA256: `c744a32c7684df9745134c4574d6e9b0c1edffbb109969ce7952b122a61c5493`.
The release/source ZIPs retain the established preview-18 filenames; use their
manifest revision to identify this build.

Screenshots use explicit fixture players/results and test-only pinned Mesa
llvmpipe. Mesa and the smoke driver are excluded from the release package.
Synthetic pointer tests do not prove physical Windows click handling; real
browser approval and existing online gameplay/Steam acceptance remain manual.
These captures supersede the preceding visual pass in `../personal-hub/`.
