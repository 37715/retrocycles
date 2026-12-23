# Detailed native personal hub verification

Tested code: `20f9ccf278a24cf019cf8fc430a725e346caf9a3` (RCL-491).
[Passing Windows run](https://github.com/jamie-legg/retrocycles-rcl-client/actions/runs/47931968021).

The workflow built and packaged the release, verified its clean source/binary
manifest, passed the pinned source, turn/replay and personal protocol checks,
then built a separate smoke executable. The latter exercised the original home,
account access, distinct profile/leaderboard menus, public-player navigation,
per-mode performance, honours, populated and empty histories, and nested Back.
All render assertions reported GL=0 at 800x600 and 1920x1080.

The PNGs are unchanged-pixel conversions of actual native backbuffer captures.
Players, statistics, results and honours in these images are explicit test
fixtures. No real account tokens or personal data are used by the smoke driver.
The runner uses SHA256-pinned Mesa llvmpipe only in its isolated smoke directory;
the packaged release retains normal Windows OpenGL and never includes Mesa DLLs.

| Screen | 800x600 | 1920x1080 |
| --- | --- | --- |
| Original home | [capture](800/personal-home.png) | [capture](1920/personal-home.png) |
| Sign in | [capture](800/personal-sign-in.png) | [capture](1920/personal-sign-in.png) |
| Leaderboard | [capture](800/personal-leaderboard.png) | [capture](1920/personal-leaderboard.png) |
| Own profile | [capture](800/personal-profile.png) | [capture](1920/personal-profile.png) |
| Public profile | [capture](800/personal-public-profile.png) | [capture](1920/personal-public-profile.png) |
| Performance | [capture](800/personal-performance.png) | [capture](1920/personal-performance.png) |
| Match history | [capture](800/personal-history.png) | [capture](1920/personal-history.png) |
| Honours | [capture](800/personal-honours.png) | [capture](1920/personal-honours.png) |

Both resolutions were visually inspected. The follow-up increased small-window
text and control sizes, preserved artwork aspect ratios and removed redundant
row outlines. The home renderer remains unchanged from the accepted revision.

Keyboard/synthetic navigation does not establish physical mouse behaviour or
real browser approval. Existing gameplay/Steam acceptance gates in HANDOFF.md
remain open. Font coverage remains Latin-1. History is bounded to twelve recent
reports (Fortress feed: ten); honours show the latest sixty with the full total.
