// Native presentation only. GPL-2.0-or-later.
#ifndef AA_LIGHT_UI_H
#define AA_LIGHT_UI_H
#if defined(AA_LIGHT_EDITION) && !defined(DEDICATED)
bool sr_LightMenuMotion();
void sr_ClassicHomeCrest(float titleX, float titleY, float titleHeight);
void sr_LightPauseBackdrop();
void sr_LightLoadingBegin(const char* label);
void sr_LightLoadingEnd();
bool sr_LightLoadingActive();
void sr_LightLoadingCancel();
bool sr_LightLoadingCanceled();
void sr_LightPresentationTick();
void sr_LightRoundPrepare();
void sr_LightRoundTime(float time, bool worldReady);
void sr_LightRoundClear();
void sr_LightRoundLobby(bool needsTeam);
bool sr_LightRoundWaiting();
bool sr_LightCountdownActive();
void sr_LightRoundBackdrop();
bool sr_LightRoundActive();
void sr_LightPresentation();
void sr_LightPresentationFrameEnd();
void sr_LightBrowserActivity(bool checking);
void sr_LightServerFocus(float left,float bottom,float right,float top,float alpha);
// Error dialogs must always appear above an in-progress discovery/reset screen.
class srLightPresentationSuspender {
public: srLightPresentationSuspender(); ~srLightPresentationSuspender();
};
#endif
#endif
