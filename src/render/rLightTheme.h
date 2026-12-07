#ifndef AA_LIGHT_THEME_H
#define AA_LIGHT_THEME_H
#if defined(AA_LIGHT_EDITION) && !defined(DEDICATED)
#include "rRender.h"
#include "rFont.h"
#include "rScreen.h"
#include "uLightMath.h"
#include "rLightFont.h"

// Sampled from the RCL crest. Keep team, gameplay and warning colours separate.
inline tColor sr_ClassicAccent(float alpha=1) { return tColor(.88f,.914f,.51f,alpha); }

// Player colours are used exactly as supplied by the stock game.
inline void aaLightPastel(float&,float&,float&) {}

inline void aaLightRect(float x1,float y1,float x2,float y2,float r,float g,float b,float a=1) {
    RenderEnd(true);
    glDisable(GL_TEXTURE_2D);
    glColor4f(r,g,b,a);
    BeginQuads();
    glVertex2f(x1,y1);glVertex2f(x2,y1);glVertex2f(x2,y2);glVertex2f(x1,y2);
    RenderEnd(true);
}
inline void aaLightText(float x,float y,float size,const tString& text,int align=0) {
    rTextField::SetDefaultColor(tColor(.90f,.93f,.98f,1));
    rTextField::SetBlendColor(tColor(1,1,1,1));
    const std::string label=sr_LightLower(text);
    ::DisplayText(x,y,size*.50f*rTextField::AspectWidthMultiplier(),size,label.c_str(),-1);
    RenderEnd(true);
}
void aaLightMenuArt(bool artwork=true);
#endif
#endif
