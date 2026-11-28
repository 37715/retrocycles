#ifndef AA_LIGHT_RENDERER_H
#define AA_LIGHT_RENDERER_H
#if defined(AA_LIGHT_EDITION) && !defined(DEDICATED)
#include <functional>
void sr_LightWorldBegin();
void sr_LightWorldEnd();
void sr_LightSceneBegin();
void sr_LightSceneEnd();
bool sr_LightQueueFloor(const std::function<void()>& draw);
bool sr_LightEnvironment(float cameraHeight,float cameraX=0,float cameraY=0);
// Vehicle kinds: 0 ceramic shell, .5 coloured inset, 1 dark keel; 2 is a wall.
void sr_LightMaterial(float r,float g,float b,float kind=0);
void sr_LightMaterialEnd();
void sr_LightCycleGlow(float r,float g,float b,const std::function<void()>& drawBody);
bool sr_LightReflectionBegin();
void sr_LightReflectionEnd();
void sr_LightWallsBegin();
void sr_LightWallsEnd();
void sr_LightElimination(float x,float y,float age,float r,float g,float b);
struct srLightRibbonPoint {float x,y,height,leanX,leanY;};
void sr_LightRibbon(const srLightRibbonPoint& a,const srLightRibbonPoint& b,
                    float r,float g,float blue,float alphaA=1,float alphaB=1);
#endif
#endif
