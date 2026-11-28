#ifndef AA_CLASSIC_PRESETS_H
#define AA_CLASSIC_PRESETS_H

#if defined(AA_LIGHT_EDITION) && !defined(DEDICATED)
void sr_ClassicCameraPresets();
void sr_ClassicWallPresets();

#ifdef AA_TEST_DRIVER
void aaTestClassicPresets();
#endif
#endif

#endif
