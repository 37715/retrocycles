// Menu-only fixed-function presentation. GPL-2.0-or-later.
#if defined(AA_LIGHT_EDITION) && !defined(DEDICATED)
#define NOMINMAX
#include <windows.h>
#include "rLightUI.h"
#include "rLightTheme.h"
#include "rSDL.h"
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

// Flat, top-down trail drawings echo the league hub. All points are in one
// square-cell coordinate system, independent of aspect ratio and resolution.
struct MazePoint {float x,y;};
const MazePoint routeA[]={{-3,21},{5,21},{5,18},{8,18},{8,14},{12,14},{12,11},{9,11},{9,5},{18,5},{18,7},{21,7},{21,2},{12,2},{12,-2}};
const MazePoint routeB[]={{25,22},{25,16},{21,16},{21,12},{17,12},{17,15},{13,15},{13,19},{9,19},{9,22},{1,22}};
const MazePoint routeC[]={{28,0},{24,0},{24,9},{20,9},{20,10},{15,10},{15,13},{11,13},{11,16},{6,16},{6,20},{0,20}};
const MazePoint routeD[]={{7,-3},{7,3},{10,3},{10,0},{19,0},{19,4},{17,4},{17,3},{11,3},{11,9},{14,9},{14,8},{22,8},{22,18},{18,18},{18,21}};
const MazePoint routeE[]={{-4,11},{1,11},{1,7},{4,7},{4,10},{6,10},{6,13},{3,13},{3,17},{1,17},{1,19},{4,19},{4,15},{7,15},{7,12},{8,12}};
float mazeFade(float x, float y) {
    const float side=std::max(0.f,std::min(1.f,(x+.08f)*6));
    const float edge=std::max(0.f,std::min(1.f,(1.02f-std::abs(x))*10));
    const float end=std::max(0.f,std::min(1.f,(1.03f-std::abs(y))*7));
    return side*edge*end;
}
template<size_t N> void mazeRoute(const MazePoint (&route)[N], bool yellow, float phase, float opacity) {
    const float cell=sr_screenHeight*.035f;
    const float originX=sr_screenWidth*.49f, originY=sr_screenHeight*.09f;
    const float dx=2.f/sr_screenWidth,dy=2.f/sr_screenHeight;
    const tColor color=yellow?sr_ClassicAccent():tColor(.53f,.57f,.56f,1);
    float length=0;
    for(size_t i=1;i<N;++i) length+=std::abs(route[i].x-route[i-1].x)+std::abs(route[i].y-route[i-1].y);
    const float head=std::fmod(phase,length+12);
    const auto point=[&](float x,float y) {return MazePoint{-1+(originX+x*cell)*dx,1-(originY+y*cell)*dy};};
    float walked=0;
    glShadeModel(GL_SMOOTH);
    for(size_t i=1;i<N;++i) {
        const auto p=route[i-1], q=route[i];
        const float len=std::abs(q.x-p.x)+std::abs(q.y-p.y);
        const auto segment=[&](float a,float b,float alpha,float width) {
            if(b<=a) return;
            const auto v=point(p.x+(q.x-p.x)*a,p.y+(q.y-p.y)*a);
            const auto w=point(p.x+(q.x-p.x)*b,p.y+(q.y-p.y)*b);
            const float hx=(p.x==q.x?width:.45f)*dx, hy=(p.y==q.y?width:.45f)*dy;
            const float left=std::min(v.x,w.x)-hx,right=std::max(v.x,w.x)+hx;
            const float bottom=std::min(v.y,w.y)-hy,top=std::max(v.y,w.y)+hy;
            BeginQuads();
            for(auto z:{MazePoint{left,bottom},MazePoint{right,bottom},MazePoint{right,top},MazePoint{left,top}}) {
                glColor4f(color.r_,color.g_,color.b_,alpha*opacity*mazeFade(z.x,z.y));
                glVertex2f(z.x,z.y);
            }
            RenderEnd(true);
        };
        segment(0,1,yellow?.13f:.11f,.6f);
        if(sr_LightMenuMotion()) {
            segment(std::max(0.f,(head-walked-3)/len),std::min(1.f,(head-walked)/len),yellow?.47f:.29f,.7f);
            if(head>=walked && head<=walked+len) {
                const float t=(head-walked)/len;
                const auto h=point(p.x+(q.x-p.x)*t,p.y+(q.y-p.y)*t);
                const float size=std::max(1.5f,sr_screenHeight/400.f);
                aaLightRect(h.x-size*dx,h.y-size*dy,h.x+size*dx,h.y+size*dy,
                    color.r_,color.g_,color.b_,.68f*opacity*mazeFade(h.x,h.y));
            }
        }
        walked+=len;
    }
}
void drawMenuMaze(bool prominent) {
    const float phase=sr_LightMenuMotion()?float(tRealSysTimeFloat())*2.2f:0;
    const float opacity=prominent?1.f:.32f;
    mazeRoute(routeA,true,phase,opacity);
    mazeRoute(routeB,false,phase+20,opacity);
    mazeRoute(routeC,false,phase+47,opacity);
    mazeRoute(routeD,true,phase+70,opacity);
    mazeRoute(routeE,false,phase+30,opacity);
}

}
bool sr_LightMenuMotion() {
    static const bool enabled=[](){BOOL v=TRUE;SystemParametersInfo(SPI_GETMENUANIMATION,0,&v,0);return v!=FALSE;}();return enabled;
}
void aaLightMenuArt(bool artwork) {
    if(!sr_glOut) return;
    State state;
    aaLightRect(-1,-1,1,1,.028f,.032f,.033f);
    drawMenuMaze(artwork);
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
    aaLightRect(left,bottom,right,top,.15f,.17f,.16f,.70f*alpha);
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
