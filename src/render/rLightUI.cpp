// Menu-only fixed-function presentation. GPL-2.0-or-later.
#if defined(AA_LIGHT_EDITION) && !defined(DEDICATED)
#define NOMINMAX
#include <windows.h>
#include "rLightUI.h"
#include "rLightTheme.h"
#include "rSDL.h"
#include "rSysdep.h"
#include "tSysTime.h"
#include "uMenu.h"
#include <algorithm>
#include <string>
namespace {
struct State {
    GLint mode;
    State() {
        RenderEnd(true);glGetIntegerv(GL_MATRIX_MODE,&mode);glPushAttrib(GL_ALL_ATTRIB_BITS);
        TexMatrix();glPushMatrix();glLoadIdentity();ProjMatrix();glPushMatrix();glLoadIdentity();ModelMatrix();glPushMatrix();glLoadIdentity();
        glDisable(GL_DEPTH_TEST);glDepthMask(GL_FALSE);glDisable(GL_LIGHTING);glDisable(GL_FOG);glDisable(GL_CULL_FACE);
        glDisable(GL_ALPHA_TEST);glDisable(GL_SCISSOR_TEST);glDisable(GL_TEXTURE_2D);
        glEnable(GL_BLEND);glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
    }
    ~State() {
        RenderEnd(true);TexMatrix();glPopMatrix();ProjMatrix();glPopMatrix();ModelMatrix();glPopMatrix();
        if(mode==GL_TEXTURE) TexMatrix();else if(mode==GL_PROJECTION) ProjMatrix();glPopAttrib();
    }
};
bool loading=false,canceled=false,presenting=false,framePresented=false;
int suspended=0;double lastTick=-1;std::string label;

// Project a menu-only floor into screen space. Fade each vertex toward the
// vanishing point and at both screen edges so the grid has no visible cutoff.
void gridVertex(float x, float depth) {
    const float edgeLight = .40f + .60f * std::max(0.f, 1.f - x * x);
    const float remaining = 1.f - depth;
    glColor4f(.24f, .35f, .61f, .29f * remaining * remaining * edgeLight);
    glVertex2f(x, -1.f + 1.64f * depth);
}

void drawMenuGrid() {
    constexpr int depthSegments = 16;
    constexpr int widthSegments = 24;
    constexpr float vanishingX = .26f;
    glShadeModel(GL_SMOOTH);
    glEnable(GL_LINE_SMOOTH);
    glLineWidth(1);
    BeginLines();
    for (int line = -64; line <= 64; ++line) {
        const float offset = .137f * line;
        for (int segment = 0; segment < depthSegments; ++segment) {
            const float nearDepth = float(segment) / depthSegments;
            const float farDepth = float(segment + 1) / depthSegments;
            gridVertex(vanishingX + offset * (1.f - nearDepth), nearDepth);
            gridVertex(vanishingX + offset * (1.f - farDepth), farDepth);
        }
    }
    for (int row = 1; row <= 18; ++row) {
        const float distance = .17f * row;
        const float depth = distance / (1.f + distance);
        for (int segment = 0; segment < widthSegments; ++segment) {
            gridVertex(-1.f + 2.f * segment / widthSegments, depth);
            gridVertex(-1.f + 2.f * (segment + 1) / widthSegments, depth);
        }
    }
    RenderEnd(true);
}
}
bool sr_LightMenuMotion() {
    static const bool enabled=[](){BOOL v=TRUE;SystemParametersInfo(SPI_GETMENUANIMATION,0,&v,0);return v!=FALSE;}();return enabled;
}
void aaLightMenuArt(bool artwork) {
    if(!sr_glOut) return;
    State state;
    aaLightRect(-1,-1,1,1,.012f,.016f,.028f);
    if(artwork) drawMenuGrid();
}
void sr_LightPauseBackdrop() {if(sr_glOut){State s;aaLightRect(-1,-1,1,1,.005f,.008f,.016f,.66f);}}
void sr_LightLoadingBegin(const char* text) {label=text;loading=true;canceled=false;lastTick=-1;sr_LightPresentationTick();}
void sr_LightLoadingEnd() {loading=false;}
bool sr_LightLoadingActive() {return loading && !suspended;}
void sr_LightLoadingCancel() {if(loading)canceled=true;}
bool sr_LightLoadingCanceled() {return canceled;}
void sr_LightPresentationTick() {
    if(presenting || !sr_glOut || !sr_LightLoadingActive()) return;
    double now=tRealSysTimeFloat();if(now-lastTick<1./30.)return;
    presenting=true;lastTick=now;rSysDep::ClearGL();rSysDep::SwapGL();presenting=false;
}
void sr_LightPresentation() {
    if(!sr_glOut || !sr_LightLoadingActive() || framePresented)return;
    State state;aaLightMenuArt(false);aaLightText(-.55f,.05f,.07f,tString(label.c_str()));
    aaLightText(-.55f,-.06f,.03f,tString("escape / cancel"));framePresented=true;
}
void sr_LightPresentationFrameEnd(){framePresented=false;}
void sr_LightBrowserActivity(bool checking) {
    if(checking) aaLightText(.67f,.82f,.025f,tString("refreshing"));
}
void sr_LightServerFocus(float left,float bottom,float right,float top,float alpha) {
    aaLightRect(left,bottom,right,top,.12f,.18f,.30f,.70f*alpha);
    aaLightRect(left,bottom,left+.003f,top,.88f,.30f,.30f,alpha);
}
// The original countdown, game loop and reset input remain in charge.
void sr_LightRoundPrepare(){} void sr_LightRoundTime(float,bool){} void sr_LightRoundClear(){}
void sr_LightRoundLobby(bool){} bool sr_LightRoundWaiting(){return false;}
bool sr_LightCountdownActive(){return false;} void sr_LightRoundBackdrop(){}
bool sr_LightRoundActive(){return false;}
srLightPresentationSuspender::srLightPresentationSuspender(){++suspended;}
srLightPresentationSuspender::~srLightPresentationSuspender(){--suspended;}
#endif
