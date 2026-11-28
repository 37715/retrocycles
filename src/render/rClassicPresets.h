#ifndef AA_CLASSIC_PRESETS_H
#define AA_CLASSIC_PRESETS_H

#if defined(AA_LIGHT_EDITION) && !defined(DEDICATED)
void sr_ClassicCameraPresets();
void sr_ClassicWallPresets();

#ifdef AA_TEST_DRIVER
#include <map>
#include <string>
void aaTestClassicPresets();
void aaTestClassicPreviewCache();
std::map<std::string,std::string> aaTestPresetCamera(unsigned index);
const char* aaTestPresetName(bool camera,unsigned index);
const char* aaTestPresetWall(unsigned index);
void aaTestCapturePresetGallery();
#endif
#endif

#endif
