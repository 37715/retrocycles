// Menu-only fixed-function presentation. GPL-2.0-or-later.
#if defined(AA_LIGHT_EDITION) && !defined(DEDICATED)
#define NOMINMAX
#include <windows.h>
#include "rLightUI.h"
#include "rLightTheme.h"
#include "rClassicMenuReplay.h"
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

// The same recorded eight-rider match used by the league website. Cache its
// geometry at the site's 24 Hz cadence; match frames never call this renderer.
#if defined(AA_TEST_DRIVER)
double replayTestTime=-1;
#endif
struct MenuReplay {
    rclReplay::Frame frame;
    double clock=6,last=-1;
    MenuReplay() {frame.Build(clock);}
    const rclReplay::Frame& Update() {
        const double now=tRealSysTimeFloat();
#if defined(AA_TEST_DRIVER)
        if(replayTestTime>=0) {frame.Build(replayTestTime);last=now;return frame;}
#endif
        if(last<0 || !sr_LightMenuMotion()) {last=now;return frame;}
        if(now-last<1./24)return frame;
        clock=std::fmod(clock+std::min(.1,std::max(0.,now-last))*.55,rclReplay::duration+3);
        last=now;frame.Build(clock);return frame;
    }
};
struct ReplayProjection {
    double scale,cx,cy,dx,dy;
    ReplayProjection() :scale(std::min(sr_screenHeight*.80,sr_screenWidth*.50)/100.),
        cx(sr_screenWidth*.70),cy(sr_screenHeight*.58),dx(2./sr_screenWidth),dy(2./sr_screenHeight) {}
    struct Pixel {double x,y;};
    Pixel At(double x,double y) const {return {cx+(x-rclReplay::zoneX)*scale,cy-(y-rclReplay::zoneY)*scale};}
    void Vertex(double x,double y) const {glVertex2d(-1+x*dx,1-y*dy);}
};

// Thin antialiased strokes in pixels, batched into one quad stream. The soft
// outer half-pixel keeps real, tightly spaced maze walls distinct.
void replayStroke(const ReplayProjection& view,ReplayProjection::Pixel a,ReplayProjection::Pixel b,
                  double width,const tColor& color,double alpha) {
    const double length=std::hypot(b.x-a.x,b.y-a.y);
    if(length<1e-8)return;
    const double nx=-(b.y-a.y)/length,ny=(b.x-a.x)/length;
    const double inner=std::max(.08,width*.5-.25),outer=width*.5+.5;
    auto strip=[&](double p,double q,double opacityP,double opacityQ) {
        glColor4f(color.r_,color.g_,color.b_,float(alpha*opacityP));
        view.Vertex(a.x+nx*p,a.y+ny*p);view.Vertex(b.x+nx*p,b.y+ny*p);
        glColor4f(color.r_,color.g_,color.b_,float(alpha*opacityQ));
        view.Vertex(b.x+nx*q,b.y+ny*q);view.Vertex(a.x+nx*q,a.y+ny*q);
    };
    strip(-outer,-inner,0,1);strip(-inner,inner,1,1);strip(inner,outer,1,0);
}
void drawMenuReplay(bool prominent) {
    if(!sr_screenWidth || !sr_screenHeight)return;
    static MenuReplay replay;
    const auto& frame=replay.Update();
    const ReplayProjection view;
    const double opacity=frame.alpha*(prominent?1.:.34);
    const tColor colors[]={
        tColor(124/255.f,131/255.f,139/255.f,1),
        tColor(176/255.f,180/255.f,140/255.f,1),
        tColor(152/255.f,159/255.f,161/255.f,1),
        tColor(238/255.f,1,65/255.f,1)
    };
    glShadeModel(GL_SMOOTH);
    BeginQuads();
    // The ring is the actual shrinking sumo zone, not a clipping mask.
    const double radius=frame.radius*view.scale, circumference=radius*2*3.141592653589793;
    const tColor ring(133/255.f,139/255.f,141/255.f,1);
    if(radius>0) for(double start=0;start<circumference;start+=12) {
        const double a=start/radius,b=std::min(start+3,circumference)/radius;
        replayStroke(view,{view.cx+std::cos(a)*radius,view.cy+std::sin(a)*radius},
            {view.cx+std::cos(b)*radius,view.cy+std::sin(b)*radius},1,ring,.27*opacity);
    }
    for(std::size_t i=0;i<frame.segmentCount;++i) {
        const auto& segment=frame.segments[i];
        replayStroke(view,view.At(segment.a.x,segment.a.y),view.At(segment.b.x,segment.b.y),
            segment.team==3?1.35:1.05,colors[segment.team%4],
            (segment.team==3?.23:.17)*opacity);
    }
    RenderEnd(true);
    // Heads sit at the recorded positions. There are no moving highlights on
    // already-laid walls, and dead riders have no head.
    for(std::size_t i=0;i<frame.headCount;++i) {
        const auto& head=frame.heads[i];
        const auto p=view.At(head.point.x,head.point.y);
        const tColor color=head.team==3?colors[3]:tColor(115/255.f,123/255.f,128/255.f,1);
        const double radius=std::max(1.7,sr_screenHeight/400.);
        BeginTriangleFan();
        glColor4f(color.r_,color.g_,color.b_,float(.68*opacity));
        view.Vertex(p.x,p.y);
        for(int n=0;n<=16;++n) {
            const double angle=n*(2*3.141592653589793/16);
            view.Vertex(p.x+std::cos(angle)*radius,p.y+std::sin(angle)*radius);
        }
        RenderEnd(true);
    }
}

}
bool sr_LightMenuMotion() {
    static const bool enabled=[](){BOOL v=TRUE;SystemParametersInfo(SPI_GETMENUANIMATION,0,&v,0);return v!=FALSE;}();return enabled;
}
#if defined(AA_TEST_DRIVER)
void aaTestMenuReplayTime(double time) {replayTestTime=time;}
#endif
void aaLightMenuArt(bool artwork) {
    if(!sr_glOut) return;
    State state;
    aaLightRect(-1,-1,1,1,.028f,.032f,.033f);
    drawMenuReplay(artwork);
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
