#ifndef AA_LIGHT_SETTINGS_H
#define AA_LIGHT_SETTINGS_H
#if defined(AA_LIGHT_EDITION) && !defined(DEDICATED)
extern float sr_lightHudScale;
extern int sr_lightRenderScale, sr_lightSamples, sr_lightShading;
extern bool sr_lightReflections, sr_lightShadows;
void sr_LightDisplayMenu();
#endif
#endif
