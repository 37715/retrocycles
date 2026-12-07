# Personal menu verification — RCL-491

Source: `a4590922ad1bcd86ec7cc04592b02b8846b0523f`.
[Passing Windows run](https://github.com/jamie-legg/retrocycles-rcl-client/actions/runs/47914231764).

These are actual native Windows backbuffer captures, converted from PPM to PNG
without changing pixels. Profile and leaderboard values are explicit test
fixtures, not real player data. Captures use an isolated smoke executable and
Mesa llvmpipe 26.3.1, installed only in its directory; release packages retain
the normal Windows OpenGL path. Both measured resolutions (800x600 and
1920x1080) passed keyboard navigation, separate menu/Back-stack assertions and
OpenGL error checks. Home placement matches the original native menu settings.

The release executable built and packaged successfully in the same run. Native
protocol, package, upstream-source, turn and replay checks passed. Physical mouse
input, a real user's browser approval and the existing online gameplay acceptance
gates remain manual checks; these captures do not establish those behaviours.

Production dashboard `cc4e2392` was deployed after migration 071. Live checks
passed for all three public boards, sign-in start/pending, browser login redirect,
unauthenticated account rejection and public health. Backend suite: 20 passing
tests including isolated PostgreSQL approval/revocation races.
