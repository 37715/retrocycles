# Modern sound bank

These files are copied byte for byte from `detached-preview-30`
(`1c52eaf`; `native/light/assets/sound/`). Stage them under `classic-audio/`
in the game data directory. Original `sound/` assets remain unchanged.

The modern mode uses focus, activate, cyclrun, turn, scrape and hitmarker.
Preview 30 suppresses spatial crash playback and plays hitmarker for each
fresh HUD death event, using four rotating global voices. crash.wav is retained
as part of the original bank, although that build does not play it.
