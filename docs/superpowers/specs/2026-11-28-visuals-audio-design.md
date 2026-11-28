# Visuals, audio and comparable presets

The user specifies the menu structure and authorizes implementation. Preserve
original 0.2.9.3.1 gameplay and preview 30 dark UI, HUD, imports and current fixes.

Settings: player & controls, visuals, sound style (modern/legacy), mute, back.
Visuals has exactly four destinations: display, camera setup, graphics,
import my settings, plus back. Display owns resolution/window/vsync/frame limit
and HUD options. Camera owns presets, numeric controls and axes indicator.
Graphics owns wall presets, floor appearance and bike appearance. Wall glossy
is renamed glass. Floor/bike offer properly labelled textured and clean modes
using stock registered settings. No duplicate camera route under player.

Default sounds are the actual detached-preview-30 sound assets/behaviour, with
a saved legacy choice and existing independent mute control. Preserve current
world renderer. Switch samples safely outside the audio callback.

Camera values can be typed as well as dragged or stepped; enter commits a valid
value, escape cancels, malformed/out-of-range input cannot corrupt config.
Mouse users can cycle all selection rows without keyboard-only dead ends.

Replace mixed league screenshots with offline renders from the actual stock
engine. Use one frozen, reproducible scene and consistent output dimensions.
Wall comparisons use identical view/geometry; cameras show the same scene with
their actual view settings. Keep useful detail and clean composition. Generated
images are packaged and loaded before interaction, so selecting an option does
not decode a large image or render a second live game. Cache survives re-entry
and recovers after display context reset. No AI-generated illustrative images.

Implementation choices: reuse native SDL/OpenGL menus and audio loader; compile
a test-only capture path for asset generation. Rendering previews live on hover
would add avoidable lag, while old screenshots cannot give fair comparisons.
