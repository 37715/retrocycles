// Menu-only fixed-function presentation. GPL-2.0-or-later.
#if defined(AA_LIGHT_EDITION) && !defined(DEDICATED)
#define NOMINMAX
#include <windows.h>
#include "rLightUI.h"
#include "rLightTheme.h"
#include "rSDL.h"
#include "rTexture.h"
#include <cmath>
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

// Keep the original frames in a single power-of-two texture. rITexture
// unloads its GL name before a mode change, while the decoded image survives.
class MenuCrest : public rITexture {
    rSurface atlas{"rcl-menu.png"};
    GLuint texture=0;
    void OnSelect(bool enforce) override {
        if(!texture) {
            SDL_Surface *s=atlas.GetSurface();
            if(!s || s->w!=1024 || s->h!=1024) return;
            glGenTextures(1,&texture);
            glBindTexture(GL_TEXTURE_2D,texture);
            glPushClientAttrib(GL_CLIENT_PIXEL_STORE_BIT);
            glPixelStorei(GL_UNPACK_ALIGNMENT,1);
            glTexImage2D(GL_TEXTURE_2D,0,GL_RGB8,s->w,s->h,0,atlas.GetFormat(),GL_UNSIGNED_BYTE,s->pixels);
            glPopClientAttrib();
            glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
        } else glBindTexture(GL_TEXTURE_2D,texture);
        rITexture::OnSelect(enforce);
    }
    void OnUnload() override {
        if(texture) glDeleteTextures(1,&texture);
        texture=0;
        rITexture::OnUnload();
    }
public:
    ~MenuCrest() override {Unload();}
    bool ready() const {return texture!=0;}
};

double loadingStart=0;
// A short section of the crest's right-angled trail acts as the activity
// indicator. Measure it in screen pixels so turns stay square on wide screens.
void connectionTrail() {
    const float scale=std::max(1.f,sr_screenHeight/600.f);
    const float dx=scale*2/sr_screenWidth, dy=scale*2/sr_screenHeight;
    const float left=-.55f, baseline=-.021f;
    const tColor accent=sr_ClassicAccent();
    const float phase=sr_LightMenuMotion()?std::fmod(float(tRealSysTimeFloat()-loadingStart)*65.f,150.f):95.f;
    const int route[][2]={{0,0},{36,0},{36,7},{63,7},{63,0},{105,0}};
    float walked=0;
    for(int i=1;i<6;++i) {
        float x=route[i-1][0], y=route[i-1][1];
        float vx=route[i][0]-x, vy=route[i][1]-y;
        float len=std::abs(vx)+std::abs(vy);
        auto segment=[&](float a,float b,float alpha) {
            if(b<=a) return;
            float x1=left+dx*(x+a*vx), y1=baseline+dy*(y+a*vy);
            float x2=left+dx*(x+b*vx), y2=baseline+dy*(y+b*vy);
            aaLightRect(std::min(x1,x2)-dx*.6f,std::min(y1,y2)-dy*.6f,
                        std::max(x1,x2)+dx*.6f,std::max(y1,y2)+dy*.6f,
                        accent.r_,accent.g_,accent.b_,alpha);
        };
        segment(0,1,.38f);
        segment(std::max(0.f,(phase-walked-32)/len),std::min(1.f,(phase-walked)/len),.96f);
        walked+=len;
    }
}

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
void sr_ClassicHomeCrest(float titleX, float titleY, float titleHeight) {
    if(!sr_glOut || !sr_screenWidth || !sr_screenHeight) return;
    const float aspect=float(sr_screenHeight)/sr_screenWidth;
    const float height=std::min(titleHeight*.91f,(titleX+1.f)*.73f/aspect);
    if(height<=0) return;
    State state;
    static MenuCrest crest;
    crest.Select(true);
    if(!crest.ready()) return;
    static const double epoch=tRealSysTimeFloat();
    const double phase=sr_LightMenuMotion()?std::fmod(tRealSysTimeFloat()-epoch,12.8):0;
    const int frame=std::max(0,std::min(63,int(phase*10)-64));
    const float u=(128*(frame%8)+.5f)/1024, v=(128*(frame/8)+.5f)/1024;
    const float cell=127.f/1024;
    const float right=titleX-.036f*aspect, left=right-height*aspect;
    const float top=titleY+height*.39f, bottom=top-height;
    glEnable(GL_TEXTURE_2D);
    glTexEnvi(GL_TEXTURE_ENV,GL_TEXTURE_ENV_MODE,GL_MODULATE);
    glBlendFunc(GL_SRC_ALPHA,GL_ONE); // Black in the GIF lets the existing grid show through.
    glColor4f(1,1,1,.88f);
    BeginQuads();
    glTexCoord2f(u,v);glVertex2f(left,top);
    glTexCoord2f(u+cell,v);glVertex2f(right,top);
    glTexCoord2f(u+cell,v+cell);glVertex2f(right,bottom);
    glTexCoord2f(u,v+cell);glVertex2f(left,bottom);
    RenderEnd(true);
}
void aaLightMenuArt(bool artwork) {
    if(!sr_glOut) return;
    State state;
    aaLightRect(-1,-1,1,1,.012f,.016f,.028f);
    if(artwork) drawMenuGrid();
}
void sr_LightPauseBackdrop() {if(sr_glOut){State s;aaLightRect(-1,-1,1,1,.005f,.008f,.016f,.66f);}}
void sr_LightLoadingBegin(const char* text) {loadingStart=tRealSysTimeFloat();label=text;loading=true;canceled=false;lastTick=-1;sr_LightPresentationTick();}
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
    connectionTrail();
    aaLightText(-.55f,-.09f,.03f,tString("escape / cancel"));framePresented=true;
}
void sr_LightPresentationFrameEnd(){framePresented=false;}
void sr_LightBrowserActivity(bool checking) {
    if(checking) aaLightText(.67f,.82f,.025f,tString("refreshing"));
}
void sr_LightServerFocus(float left,float bottom,float right,float top,float alpha) {
    aaLightRect(left,bottom,right,top,.12f,.18f,.30f,.70f*alpha);
    const tColor accent=sr_ClassicAccent();
    aaLightRect(left,bottom,left+.003f,top,accent.r_,accent.g_,accent.b_,alpha);
}
// The original countdown, game loop and reset input remain in charge.
void sr_LightRoundPrepare(){} void sr_LightRoundTime(float,bool){} void sr_LightRoundClear(){}
void sr_LightRoundLobby(bool){} bool sr_LightRoundWaiting(){return false;}
bool sr_LightCountdownActive(){return false;} void sr_LightRoundBackdrop(){}
bool sr_LightRoundActive(){return false;}
srLightPresentationSuspender::srLightPresentationSuspender(){++suspended;}
srLightPresentationSuspender::~srLightPresentationSuspender(){--suspended;}
#endif
