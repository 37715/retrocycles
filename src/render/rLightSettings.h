#ifndef AA_LIGHT_SETTINGS_H
#define AA_LIGHT_SETTINGS_H
#if defined(AA_LIGHT_EDITION) && !defined(DEDICATED)
#include <map>
#include <string>
extern float sr_lightHudScale;
extern bool sr_lightLegacyUI;
extern bool sr_classicShowMenuHint;
extern bool sr_classicShowRubberValue,sr_classicShowBrakeValue;
class uMenu;class uMenuItem;
uMenuItem* sr_RetroMuteItem(uMenu* menu);
void sr_RetroSetMuted(bool muted);
bool sr_RetroMuted();
void sr_RetroFilterAudio(unsigned char* stream,int length);
void sr_ClassicApplyLiveCamera(int playerSlot);
void sr_ClassicSaveCameraFov(int playerSlot);
void sr_ClassicApplyLiveCamera();
// 0 = small, 1 = the original normal menu typography.
float sr_ClassicMenuTextHeight(bool home=false,bool primary=false);
void sr_LightDisplayMenu();
void sr_ClassicVisualsMenu();
void sr_ClassicGraphicsMenu();
bool sr_ClassicApplyPreferences(const std::map<std::string,std::string>& preferences,std::string& error);
void sr_ClassicCameraMenu();
void sr_ClassicHUDMenu();
#ifdef AA_TEST_DRIVER
void aaTestClassicHUDSettings();
#endif
void sr_ClassicSaveImportedOverrides();
bool sr_ClassicApplyPreset(const std::map<std::string,std::string>& camera,const std::string& wallPath,int wallMode,std::string& error);
#endif
#endif
