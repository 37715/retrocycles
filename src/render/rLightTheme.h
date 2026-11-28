#ifndef AA_LIGHT_THEME_H
#define AA_LIGHT_THEME_H
#if defined(AA_LIGHT_EDITION) && !defined(DEDICATED)
#include "rRender.h"
#include "rFont.h"
#include "rScreen.h"
#include "uLightMath.h"
#include "rLightFont.h"

// Lift only low-luminance colours, retaining the existing bright palette.
// A smooth neutral fill keeps dark blue/red and near-black materials readable.
inline void aaLightPastel(float& r,float& g,float& b) {
    r=std::max(0.f,std::min(1.f,r));
    g=std::max(0.f,std::min(1.f,g));
    b=std::max(0.f,std::min(1.f,b));
    const float darkness=std::max(0.f,1.f-(.2126f*r+.7152f*g+.0722f*b)/.40f);
    const float fill=.045f+.20f*darkness*darkness;
    r=std::min(1.f,fill+.88f*r);
    g=std::min(1.f,fill+.88f*g);
    b=std::min(1.f,fill+.88f*b);
}

inline void aaLightRect(float x1,float y1,float x2,float y2,float r,float g,float b,float a=1) {
    RenderEnd(true);
    glDisable(GL_TEXTURE_2D);
    glColor4f(r,g,b,a);
    BeginQuads();
    glVertex2f(x1,y1);glVertex2f(x2,y1);glVertex2f(x2,y2);glVertex2f(x1,y2);
    RenderEnd(true);
}
inline void aaLightText(float x,float y,float size,const tString& text,int align=0) {
    rTextField::SetDefaultColor(tColor(.135f,.145f,.165f,1));
    rTextField::SetBlendColor(tColor(1,1,1,1));
    const std::string label=sr_LightLower(text);
    ::DisplayText(x,y,size*.50f*rTextField::AspectWidthMultiplier(),size,label.c_str(),-1);
    RenderEnd(true);
}
void aaLightMenuArt(bool artwork=true);
#endif
#endif
