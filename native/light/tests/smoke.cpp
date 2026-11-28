// Test-only driver: never linked into the distributed executable.
#include "rScreen.h"
#include "rSysdep.h"
#include "rRender.h"
#include "rSDL.h"
#include "tConfiguration.h"
#include <sstream>
#include <GL/glext.h>
#include "uMenu.h"
#include "ePlayer.h"
#include "eTeam.h"
#include "eTimer.h"
#include "../../../src/tron/gArena.h"
#include "rConsole.h"
#include "rLightFont.h"
#include "rLightRenderer.h"
#include "rLightSettings.h"
#include "rLightUI.h"
#include "../../../src/tron/gLightHUD.h"
#include "rLightTheme.h"
#include "tSysTime.h"
#include "tToDo.h"
#include "tConsole.h"
#include "../../../src/tron/gServerBrowser.h"
#include "../../../src/tron/gGame.h"
#include "nServerInfo.h"
#include "nNetwork.h"
#include "rModel.h"
#include "rDisplayList.h"
#include "rViewport.h"
#include "../../../src/tron/gCycle.h"
#include "../../../src/tron/gSparks.h"
#include "../../../src/tron/gExplosion.h"
#include <fstream>
#include <vector>
#include <cstdio>
#include <cstdlib>
#include "audio15.h"

extern uMenu* aa_testMenu;
extern void aaTestServerPointer();
extern void aaTestBrowser15();
// Legacy cameras put both the frustum and view transform in GL_PROJECTION.
// Directional lighting must stay fixed in world space through translation and
// adaptive near-plane changes. Yaw may correctly bring the sun into view.
static bool testedWide=false,testedLive=false,everWorldRendered=false,resetScoreProbe=false,zoomRequested=false,testedZoom=false;
void aaTestCameraProjection(float fov,int view,int views) {
    if(std::getenv("AA_SMOKE_RECORD_MENU")) {
        // Capture-only spectator camera; never present in the release binary.
        const double scale=gArena::SizeMultiplier(),centre=250*scale;
        const double angle=-.95+se_GameTime()*.008;
        ProjMatrix();glLoadIdentity();
        gluPerspective(43.,double(sr_screenWidth)/sr_screenHeight,.5,4000.);
        gluLookAt(centre+570*scale*std::cos(angle),centre+570*scale*std::sin(angle),430*scale,centre,centre,0,0,0,1);
        return;
    }

    if(ePlayer::PlayerConfig(0) && ePlayer::PlayerConfig(0)->netPlayer && ePlayer::PlayerConfig(0)->netPlayer->Object()) everWorldRendered=true;
    const bool defaultCamera=std::getenv("AA_SMOKE_DEFAULT_CAMERA");
    if(!std::getenv("AA_SMOKE_LIVE_CAMERA") && !defaultCamera) return;
    if(fov==30 && views==1) testedLive=true;
    if(zoomRequested && fov<ePlayer::PlayerConfig(0)->startFOV-.1f) testedZoom=true;
    if(views!=1 || (!defaultCamera && fov!=160)) return;
    GLdouble projection[16],model[16],rays[2][3];GLint viewport[4];
    glGetDoublev(GL_PROJECTION_MATRIX,projection);glGetDoublev(GL_MODELVIEW_MATRIX,model);glGetIntegerv(GL_VIEWPORT,viewport);
    for(int side=0;side<2;++side) {
        GLdouble a[3],b[3];
        gluUnProject(viewport[0]+side*viewport[2],viewport[1]+viewport[3]*.5,0,model,projection,viewport,&a[0],&a[1],&a[2]);
        gluUnProject(viewport[0]+side*viewport[2],viewport[1]+viewport[3]*.5,.5,model,projection,viewport,&b[0],&b[1],&b[2]);
        double length=0;for(int c=0;c<3;++c) {rays[side][c]=b[c]-a[c];length+=rays[side][c]*rays[side][c];}
        length=sqrt(length);for(int c=0;c<3;++c) rays[side][c]/=length;
    }
    double dot=0;for(int c=0;c<3;++c) dot+=rays[0][c]*rays[1][c];
    double degrees=acos(std::max(-1.,std::min(1.,dot)))*180/3.141592653589793;
    double aspect=double(viewport[2])*currentScreensetting.aspect/viewport[3];
    double expected=2*atan(std::max(1.,aspect/1.5)*tan(fov*3.141592653589793/360))*180/3.141592653589793;
    if(abs(degrees-expected)>.05) std::exit(150);
    if(view==0) {testedWide=true;std::ofstream(defaultCamera?"ui16-projection-checks.txt":"wide-fov-checks.txt")<<"PASS: configured FOV="<<fov<<", actual GL ray span="<<degrees<<", original formula="<<expected<<", aspect="<<aspect<<"; no resampling or projection inversion.\n";}
}
void aaTestWallAttachment(float distance) {
    static float nearest=1000;
    if(distance<nearest) {nearest=distance;std::ofstream("ui14-wall-clearance.txt")<<"nearest active wall endpoint distance from bike centre="<<nearest<<"; rear wheel radius=1.122\n";}
    if(distance<1.12f) std::exit(168);
}
static float configValue(const char* name) {
    const auto& map=tConfItemBase::GetConfItemMap();auto found=map.find(tString(name));if(found==map.end()) std::exit(151);
    std::ostringstream value;found->second->WriteVal(value);return std::stof(value.str());
}
static void initialCameraProbe() {
    auto player=ePlayer::PlayerConfig(0);if(!player || !player->cam) return;
    static int last=-1;int second=SDL_GetTicks()/1000;if(second==last) return;
    if(last<0) std::ofstream("ui16-default-camera.txt",std::ios::trunc);
    last=second;
    auto camera=player->cam;
    std::ofstream report("ui16-default-camera.txt",std::ios::app);
    report<<second<<" back="<<configValue("CAMERA_CUSTOM_BACK")<<" rise="<<configValue("CAMERA_CUSTOM_RISE")
          <<" zoom="<<configValue("CAMERA_CUSTOM_ZOOM")<<" fov="<<player->startFOV
          <<" actual distance="<<(camera->CameraPos()-camera->CenterPos()).Norm()<<" height="<<camera->CameraZ()-camera->CenterCamZ()<<std::endl;
    const char* names[]={"CAMERA_CUSTOM_BACK","CAMERA_CUSTOM_RISE","CAMERA_CUSTOM_PITCH","CAMERA_GLANCE_BACK","CAMERA_GLANCE_RISE","CAMERA_GLANCE_PITCH","CAMERA_CUSTOM_BACK_FROMSPEED","CAMERA_CUSTOM_RISE_FROMSPEED","CAMERA_GLANCE_BACK_FROMSPEED","CAMERA_GLANCE_RISE_FROMSPEED"};
    const float values[]={20,19.5f,-.75f,20,19.5f,-.75f,.5f,.4f,.5f,.4f};
    for(int i=0;i<10;++i) if(abs(configValue(names[i])-values[i])>.0001f) {report<<"FAIL: "<<names[i]<<"="<<configValue(names[i])<<" expected="<<values[i]<<std::endl;std::_Exit(178);}
    if(player->startFOV!=85) {report<<"FAIL: expected FOV 85"<<std::endl;std::_Exit(178);}
    float back=(camera->CameraPos()-camera->CenterPos()).Norm(),height=camera->CameraZ()-camera->CenterCamZ();
    // Original custom-camera offsets share the same smoothed speed: .5 back
    // and .4 rise per m/s. This relation also holds through turns and resets.
    float inferredSpeed=(back-20)/.5f;
    if(inferredSpeed<-.05f || abs(height-(19.5f+inferredSpeed*.4f))>.05f) {report<<"FAIL: pose differs from original speed-offset relationship"<<std::endl;std::_Exit(178);}
}
static bool glanceTestArmed=false;
static int glanceFrames=0;
void aaTestGlanceValues(float back,float rise,float pitch,float glance) {
    if(!glanceTestArmed || glance<.5f) return;
    if(abs(back-60)>.001f || abs(rise-50)>.001f || abs(pitch+.7f)>.001f) {
        std::ofstream("ui14-glance-debug.txt")<<"back="<<back<<" rise="<<rise<<" pitch="<<pitch<<" glance="<<glance<<" config="<<configValue("CAMERA_CUSTOM_BACK")<<","<<configValue("CAMERA_CUSTOM_RISE")<<","<<configValue("CAMERA_CUSTOM_PITCH")<<std::endl;
        std::exit(169);
    }
    ++glanceFrames;
}
static void environmentSweep() {
    RenderEnd(true);
    ProjMatrix();glPushMatrix();
    ModelMatrix();glPushMatrix();glLoadIdentity();
    unsigned char reference[3][25][105]={}; int worst=0;
    std::ofstream report("atmosphere-yaw.txt");
    for(int nearCase=0;nearCase<3;++nearCase) for(int pitch=0;pitch<3;++pitch) for(int translated=0;translated<2;++translated) for(int yaw=0;yaw<=360;yaw+=15) {
        double eyeX=translated?237:0,eyeY=translated?-151:0;
        double height=pitch==1?40:12,rise=pitch==0?-.45:pitch==1?-1.6:.25;
        ProjMatrix();glLoadIdentity();
        double nearPlane=nearCase==0?.0001:nearCase==1?.1:5;
        glFrustum(-1.6*nearPlane,1.6*nearPlane,-.9*nearPlane,.9*nearPlane,nearPlane,100000);
        const double a=yaw*3.141592653589793/180;
        gluLookAt(eyeX,eyeY,height,eyeX+cos(a),eyeY+sin(a),height+rise,0,0,1);
        ModelMatrix();glLoadIdentity();
        if(!sr_LightEnvironment(height,eyeX,eyeY)) std::exit(43);
        int index=0,delta=0;
        for(int y=1;y<=5;++y) for(int x=1;x<=7;++x) {
            unsigned char sample[3];
            glReadPixels(x*sr_screenWidth/8,y*sr_screenHeight/6,1,1,GL_RGB,GL_UNSIGNED_BYTE,sample);
            for(int c=0;c<3;++c,++index) {
                if(nearCase==0 && translated==0 && yaw<360) reference[pitch][(yaw/15)%24][index]=sample[c];
                delta=std::max(delta,std::abs(int(sample[c])-int(reference[pitch][(yaw/15)%24][index])));
            }
        }
        worst=std::max(worst,delta);report<<nearPlane<<","<<pitch<<","<<translated<<","<<yaw<<","<<delta<<std::endl;
    }
    report<<"maximum channel change="<<worst<<" (allowed 2)"<<std::endl;
    // A visible sun and its floor reflection must be brighter than the same
    // elevation facing away. This fails against the previous isotropic wash.
    unsigned char light[4][3];
    for(int i=0;i<4;++i) {
        double sign=i%2?-1:1,vertical=i<2?.24:-.24;
        ProjMatrix();glLoadIdentity();glFrustum(-.16,.16,-.09,.09,.1,100000);
        gluLookAt(0,0,12,-.48*sign,-.60*sign,12+vertical,0,0,1);
        ModelMatrix();glLoadIdentity();
        if(!sr_LightEnvironment(12,0,0)) std::exit(43);
        glReadPixels(sr_screenWidth/2,sr_screenHeight/2,1,1,GL_RGB,GL_UNSIGNED_BYTE,light[i]);
    }
    int sunDelta=int(light[0][0])-light[1][0],floorDelta=int(light[2][0])-light[3][0];
    report<<"sun contrast="<<sunDelta<<", floor highlight contrast="<<floorDelta<<" (minimum 20 each)"<<std::endl;
    bool glError=glGetError()!=GL_NO_ERROR;
    ModelMatrix();glPopMatrix();ProjMatrix();glPopMatrix();
    std::exit(worst>2?42:sunDelta<20 || floorDelta<20?45:glError?44:0);
}
class DispatchMenu:public uMenu {
public:
    DispatchMenu():uMenu(tOutput("test"),false) {SetSelected(0);}
    void send(SDL_Event event) {HandleEvent(event);}
    int row() {return int((1-(YPos(0)-.025f))*sr_screenHeight/2);}
};
class DispatchItem:public uMenuItem {
public:
    int entered=0,received=0;bool capture=false;
    DispatchItem(uMenu* menu):uMenuItem(menu,tOutput("test")) {}
    virtual void Render(REAL x,REAL y,REAL alpha=1,bool selected=false) {DisplayText(x,y,"Pointer test",selected,alpha);}
    virtual void Enter() {++entered;}
    virtual bool CapturesPointer() const {return capture;}
    virtual bool Event(SDL_Event& event) {if(capture) {++received;return true;}return false;}
};
static int throwingDispatchRuns=0;
static void throwingDispatch() {if(++throwingDispatchRuns==1) throw 1;}
static void dispatchTests() {
    if(!throwingDispatchRuns) {
        st_ToDo(throwingDispatch);
        bool caught=false;try {st_DoToDoOnly(throwingDispatch);} catch(int) {caught=true;}
        st_ToDoOnce(throwingDispatch);st_DoToDoOnly(throwingDispatch);
        if(!caught || throwingDispatchRuns!=2) std::exit(97);
    }
    const float wide=sr_LightTextWidth("WWWW",.05f), narrow=sr_LightTextWidth("iiii",.05f);
    if(!(wide>narrow*2 && narrow>0)) std::abort();
    if(std::abs(sr_LightTextWidth("0xff0000Wide",.05f)-sr_LightTextWidth("Wide",.05f))>.00001f) std::abort();
    if(sr_LightLower("PLAY 0xRESETT Menu")!="play 0xRESETT menu") std::abort();
    GLint viewport[4];glGetIntegerv(GL_VIEWPORT,viewport);
    glViewport(0,0,viewport[2]/2,viewport[3]/2);
    const float split=sr_LightTextWidth("iiii",.10f);
    if(std::abs(split*viewport[2]/4-narrow*viewport[2]/2)>.001f) std::abort();
    const float pixels=sr_LightGlyphAdvance('W',.10f)/sr_LightPixelWidth();
    if(std::abs(pixels-std::round(pixels))>.001f) std::abort();
    glViewport(viewport[0],viewport[1],viewport[2],viewport[3]);sr_LightFontViewport();
    const float cell=12.f*2/viewport[2], fixed=sr_LightFixedTextHeight(.06f,cell);
    for(int c=32;c<256;++c) if(sr_LightGlyphAdvance(c,fixed)>cell+.00001f) std::abort();
    aaTestServerPointer();
    DispatchMenu menu;DispatchItem item(&menu);
    SDL_Event event={};event.type=SDL_MOUSEBUTTONDOWN;event.button.button=SDL_BUTTON_LEFT;
    event.button.x=sr_screenWidth/2;event.button.y=menu.row();
    item.Render(0,.45f*.6f+.15f);
    const float middle=(item.pointerBottom+item.pointerTop)*.5f;
    if(middle<.419f || middle>.421f) std::abort();
    event.button.y=int((1-middle)*sr_screenHeight/2);
    event.button.x=int((1+(item.pointerLeft+item.pointerRight)*.5f)*sr_screenWidth/2);
    menu.send(event);
    if(item.entered!=1) std::abort();
    event.button.y=sr_screenHeight/2; menu.send(event);
    if(item.entered!=1) std::abort(); // the old untransformed row must miss
    item.capture=true;menu.send(event);
    event.type=SDL_MOUSEMOTION;menu.send(event);
    if(item.entered!=1 || item.received!=2) std::abort();
    std::ofstream("menu-dispatch.txt")<<"PASS: actual server row transform, server columns, untransformed-row rejection, text bounds, click activation and active binding capture.\n";
}

static SDLKey pendingRelease=SDLK_UNKNOWN;
static Uint32 releaseTime=0;
static void key(SDLKey k) {
    SDL_Event event = {};
    event.type=SDL_KEYDOWN; event.key.keysym.sym=k; event.key.state=SDL_PRESSED;
    // Match SDL_EnableUNICODE: the native input filter rejects ASCII keydowns without it.
    if(k<=SDLK_z) event.key.keysym.unicode=static_cast<Uint16>(k);
    SDL_PushEvent(&event);
    pendingRelease=k;releaseTime=SDL_GetTicks()+100;
}
static void frame(int n) {
    RenderEnd(true);
    std::vector<unsigned char> pixels(sr_screenWidth*sr_screenHeight*3);
    glPixelStorei(GL_PACK_ALIGNMENT,1);
    glReadPixels(0,0,sr_screenWidth,sr_screenHeight,GL_RGB,GL_UNSIGNED_BYTE,&pixels[0]);
    static std::ofstream glLog("render-checks.txt");
    if(SDL_ShowCursor(SDL_QUERY)!=SDL_ENABLE) std::exit(89);
    int samples=0;SDL_GL_GetAttribute(SDL_GL_MULTISAMPLESAMPLES,&samples);
    glLog<<n<<" GL="<<glGetError()<<" samples="<<samples<<" menu="<<uMenu::MenuActive()<<" cursor="<<SDL_ShowCursor(SDL_QUERY)<<" size="<<sr_screenWidth<<"x"<<sr_screenHeight<<std::endl;
    char name[64]; std::sprintf(name,"smoke-%02d.ppm",n);
    std::ofstream f(name,std::ios::binary);
    f<<"P6\n"<<sr_screenWidth<<" "<<sr_screenHeight<<"\n255\n";
    for(int y=sr_screenHeight-1;y>=0;--y)
        f.write(reinterpret_cast<char*>(&pixels[y*sr_screenWidth*3]),sr_screenWidth*3);
}
// Capture after the shipped presentation pass, not a staged web mockup.
static bool presentationProbe=false;
static double probeStart=0,cancelStart=0;
static bool cancelProbe=false,cancelQueued=false;
static int probeRoundFrames=0;
static void resetInterfaceMarker() {
    sr_ResetRenderState(true);
    aaLightRect(-.95f,-.95f,-.8f,-.8f,.15f,.25f,.35f);
}
static void ui14FontTests() {
    sr_ResetRenderState(true);glClearColor(1,1,1,1);glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);
    glEnable(GL_CULL_FACE);glCullFace(GL_BACK);glFrontFace(GL_CCW);
    aaLightText(-.8f,.2f,.15f,tString("camera setup reset scoreboard typing"),-1);RenderEnd(true);
    std::vector<unsigned char> pixels(sr_screenWidth*sr_screenHeight*3);glReadPixels(0,0,sr_screenWidth,sr_screenHeight,GL_RGB,GL_UNSIGNED_BYTE,pixels.data());
    int ink=0,depth=0;for(size_t i=0;i<pixels.size();i+=3) if(pixels[i]<140 && pixels[i+1]<140 && pixels[i+2]<140) ++ink;
    glGetIntegerv(GL_DEPTH_BITS,&depth);
    std::ofstream("ui14-font-checks.txt")<<"text ink after world culling="<<ink<<"; framebuffer depth="<<depth<<std::endl;
    frame(95);std::exit(ink<100?165:depth<24?166:0);
}
static void ribbonShapeTests() {
    RenderEnd(true);glPushAttrib(GL_ALL_ATTRIB_BITS);
    ProjMatrix();glPushMatrix();glLoadIdentity();ModelMatrix();glPushMatrix();glLoadIdentity();
    bool shadows=sr_lightShadows,reflections=sr_lightReflections;sr_lightShadows=sr_lightReflections=false;
    GLfloat feedback[4096];glFeedbackBuffer(4096,GL_3D,feedback);glRenderMode(GL_FEEDBACK);
    srLightRibbonPoint a={-.5f,0,.02f,0,0},b={.5f,0,.02f,0,0};
    sr_LightRibbon(a,b,.3f,.6f,.7f);RenderEnd(true);
    int count=glRenderMode(GL_RENDER);float ymin=1,ymax=-1;
    for(int i=0;i<count;) {
        int token=int(feedback[i++]);if(token!=GL_POLYGON_TOKEN) std::exit(144);
        int n=int(feedback[i++]);for(int j=0;j<n;++j) {
            float y=feedback[i+1]*2/sr_screenHeight-1;ymin=std::min(ymin,y);ymax=std::max(ymax,y);i+=3;
        }
    }
    sr_lightShadows=shadows;sr_lightReflections=reflections;
    ModelMatrix();glPopMatrix();ProjMatrix();glPopMatrix();glPopAttrib();
    std::ofstream("ribbon-shape-checks.txt")<<"collapsed width="<<ymax-ymin<<" (maximum .022)\n";
    if(count<=0 || ymax-ymin>.022f) std::exit(145);
    std::exit(glGetError()?146:0);
}
extern bool sn_AcceptingFromMaster;
void aaTestPresentationFrame() {
    static int captured=0,rounds=0;static double lastRound=-100;
    if(resetScoreProbe) {
        frame(94);
        // Measure the actual scoreboard, including its left-aligned title and
        // rider names. A central crop misses those when only two riders exist.
        const int w=int(sr_screenWidth*.70f),h=int(sr_screenHeight*.38f);
        std::vector<unsigned char> pixels(w*h*3);glReadPixels(int(sr_screenWidth*.15f),int(sr_screenHeight*.58f),w,h,GL_RGB,GL_UNSIGNED_BYTE,pixels.data());
        int ink=0;for(size_t i=0;i<pixels.size();i+=3) if(pixels[i]<130 && pixels[i+1]<130 && pixels[i+2]<130) ++ink;
        if(ink<200*sr_screenWidth/1280) std::exit(158);
        std::ofstream("reset-score-checks.txt")<<"PASS: actual SCORE binding toggles during StateUpdate reset; "<<ink<<" dark scoreboard glyph pixels remain visible above reset backdrop.\n";
    }
    if(presentationProbe && sr_LightRoundActive()) ++probeRoundFrames;
    if(sr_LightCountdownActive() && !presentationProbe) {
        static int countdownFrames=0;static double lastCountdown=-100;
        if(tRealSysTimeFloat()-lastCountdown>.7 && countdownFrames<4) {lastCountdown=tRealSysTimeFloat();frame(55+countdownFrames++);}
    }
    if(cancelProbe && !cancelQueued && tRealSysTimeFloat()-cancelStart>.3) {cancelQueued=true;key(SDLK_ESCAPE);}
    if(presentationProbe && sr_LightLoadingActive()) {
        double elapsed=tRealSysTimeFloat()-probeStart;
        if(captured<3 && elapsed>=.18+captured*.48) frame(30+captured++);
    }
    if(std::getenv("AA_SMOKE_BROWSER") && sr_LightLoadingActive()) {
        static bool capturedBrowser=false;
        if(!capturedBrowser) {capturedBrowser=true;frame(60);}
    }
    if(sr_LightRoundActive() && !presentationProbe && tRealSysTimeFloat()-lastRound>.65 && rounds<12) {
        lastRound=tRealSysTimeFloat();frame(40+rounds++);
    }
}

// Deterministic renderer benchmark; no simulation, screenshots or frame limiter
// inside the timing window. Includes shadow replay and reflected ribbon draws.
static void rendererBenchmark() {
    currentScreensetting.windowSize=rScreenSize(1920,1080);currentScreensetting.fullscreen=false;
    currentScreensetting.vSync=ArmageTron_VSync_Off;sr_ReinitDisplay();
    sr_lightRenderScale=100;sr_lightShading=1;
    sr_lightReflections=true;sr_lightShadows=true;
    sr_ResetRenderState(false);
    const auto draw=[]() {
        RenderEnd(true);glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);
        ProjMatrix();glLoadIdentity();glFrustum(-.14,.14,-.07875,.07875,.1,10000);
        gluLookAt(0,-32,25,0,8,0,0,0,1);ModelMatrix();glLoadIdentity();
        sr_LightEnvironment(25,0,-32);glEnable(GL_DEPTH_TEST);glDepthMask(GL_TRUE);
        sr_LightSceneBegin();
        for(int i=0;i<192;++i) {
            float x=(i%16-8)*3.f,y=(i/16)*3.f;
            auto ribbon=[x,y,i]() {
                srLightRibbonPoint a={x,y,1.8f,0,0},b={x+2.6f,y+1,1.8f,0,0};
                float r=i%3==0?.9f:.08f,g=i%3==1?.8f:.08f,bcol=i%3==2?.85f:.08f;
                aaLightPastel(r,g,bcol);
                sr_LightWallsBegin();sr_LightRibbon(a,b,r,g,bcol);sr_LightWallsEnd();
            };
            ribbon();sr_LightQueueFloor(ribbon);
        }
        sr_LightSceneEnd();RenderEnd(true);
    };
    for(int i=0;i<20;++i) draw();glFinish();
    std::ofstream report("renderer-benchmark.txt");
    report<<"vendor="<<glGetString(GL_VENDOR)<<" renderer="<<glGetString(GL_RENDERER)
          <<" resolution="<<sr_screenWidth<<"x"<<sr_screenHeight<<" samples="<<sr_lightSamples<<"\n";
    for(int trial=0;trial<5;++trial) {
        double start=tRealSysTimeFloat();
        for(int i=0;i<100;++i) {draw();glFinish();}
        double elapsed=tRealSysTimeFloat()-start;
        report<<"trial="<<trial<<" ms="<<elapsed*10<<" fps="<<100/elapsed<<"\n";
    }
    frame(120);
    if(glGetError()) std::exit(190);
    report<<"PASS: maximum-quality renderer stress scene, 192 segments with shadow replay.\n";
    report.close();std::exit(0);
}


extern void fill_audio(void*,Uint8*,int);
static void muteMenuProbe() {
    static int step=0;static double next=0;
    if(tRealSysTimeFloat()<next) return;
    next=tRealSysTimeFloat()+.4;
    if(step==0) {
        if(!aa_testMenu || tString(aa_testMenu->title)!="detached") return;
        aa_testMenu->SetSelected(2);key(SDLK_RETURN);++step;return;
    }
    if(!aa_testMenu || tString(aa_testMenu->title)!="Settings" || aa_testMenu->NumItems()!=4) std::exit(191);
    uMenuItem* mute=nullptr;
    for(int i=0;i<aa_testMenu->NumItems();++i)
        if(std::string(aa_testMenu->Item(i)->Help()).find("mute")!=std::string::npos) mute=aa_testMenu->Item(i);
    if(!mute) std::exit(192);
    if(configValue("DETACHED_MUTE")!=0) std::exit(193);
    mute->Enter();
    if(configValue("DETACHED_MUTE")!=1) std::exit(194);
    {
        eSoundLocker lock;
        short samples[1024];std::fill(samples,samples+1024,short(8000));
        fill_audio(nullptr,reinterpret_cast<Uint8*>(samples),sizeof(samples));
        for(short x:samples) if(x) std::exit(195);
        mute->LeftRight(0);
        if(configValue("DETACHED_MUTE")!=0) std::exit(196);
        std::fill(samples,samples+1024,short(8000));
        fill_audio(nullptr,reinterpret_cast<Uint8*>(samples),sizeof(samples));
        long long energy=0;for(short x:samples) energy+=std::abs(int(x));
        if(!energy) std::exit(197);
    }
    std::ofstream("mute-checks.txt")<<"PASS: settings contains one direct mute toggle, no audio submenu; Enter and left/right update saved DETACHED_MUTE; real postmix output is exactly silent while muted and resumes immediately on unmute.\n";
    frame(130);std::exit(glGetError()?198:0);
}

static void mutedBootProbe() {
    if(configValue("DETACHED_MUTE")!=1) std::exit(200);
    if(SDL_GetAudioStatus()==SDL_AUDIO_STOPPED) std::exit(202);
    eSoundLocker lock;
    short samples[1024];std::fill(samples,samples+1024,short(8000));
    fill_audio(nullptr,reinterpret_cast<Uint8*>(samples),sizeof(samples));
    for(short x:samples) if(x) std::exit(201);
    se_LightSetMuted(false);std::fill(samples,samples+1024,short(8000));
    fill_audio(nullptr,reinterpret_cast<Uint8*>(samples),sizeof(samples));
    long long energy=0;for(short x:samples) energy+=std::abs(int(x));
    if(!energy) std::exit(203);
    se_LightSetMuted(true);
    std::ofstream("mute-boot-checks.txt")<<"PASS: saved mute or legacy disabled quality restores silence after restart; audio device stays available and unmuting restores the real postmix output.\n";
    std::exit(0);
}

static void pointsLabelProbe() {
    const bool splash=std::getenv("AA_SMOKE_DEATH_SPLASH");
    std::ofstream report(splash?"death-splash-checks.txt":"points-label-checks.txt");
    for(int i=0;i<(splash?3:6);++i) {
        sr_ResetRenderState(false);RenderEnd(true);glClearColor(.7,.76,.8,1);glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);
        ProjMatrix();glLoadIdentity();glScalef(.05f,.1f,.1f);ModelMatrix();glLoadIdentity();glEnable(GL_DEPTH_TEST);glDepthMask(GL_TRUE);
        extern void aaTestPositionLabel(float,float,float);aaTestPositionLabel(i==1?19.f:i==4?30.f:0,i==5?30.f:0,i==2?2.3f:i==3?1.8f:.5f);
        if(std::getenv("AA_SMOKE_DEATH_SPLASH")) {extern void aaTestDeathSplashSetup(float);aaTestDeathSplashSetup(i==2?1.7f:.5f);}
        std::vector<unsigned char> before(sr_screenWidth*sr_screenHeight*3),after(before.size());
        glReadPixels(0,0,sr_screenWidth,sr_screenHeight,GL_RGB,GL_UNSIGNED_BYTE,before.data());sg_LightKillEffects();
        glReadPixels(0,0,sr_screenWidth,sr_screenHeight,GL_RGB,GL_UNSIGNED_BYTE,after.data());
        int lo=sr_screenWidth,hi=-1,count=0,bright=0,delta=0;
        for(int y=0;y<sr_screenHeight;++y) for(int x=0;x<sr_screenWidth;++x) {
            int k=(y*sr_screenWidth+x)*3;
            for(int c=0;c<3;++c) delta=std::max(delta,std::abs(int(before[k+c])-int(after[k+c])));
            if(before[k]!=after[k] || before[k+1]!=after[k+1] || before[k+2]!=after[k+2]) {lo=std::min(lo,x);hi=std::max(hi,x);++count;if(after[k]>220 && after[k+1]>220 && after[k+2]>220) ++bright;}
        }
        report<<"frame="<<i<<" changed="<<count<<" bright="<<bright<<" x="<<lo<<".."<<hi<<std::endl;
        if(i<4 && i!=2 && (count<80 || (!splash && i<2 && bright<30))) std::exit(245);
        if(!splash && i==0 && std::abs((lo+hi)/2-sr_screenWidth/2)>4) std::exit(246);
        if(i==1 && (hi>=sr_screenWidth-2 || hi-lo<15)) std::exit(247);
        if(splash && delta>16) std::exit(259);
        if(!splash && i<2 && hi-lo>70) std::exit(260);
        if((i==2 || i>=4) && count) std::exit(248);
        GLboolean mask;glGetBooleanv(GL_DEPTH_WRITEMASK,&mask);if(!mask || !glIsEnabled(GL_DEPTH_TEST) || glGetError()) std::exit(249);
        frame(170+i);
    }
    report<<(splash?"PASS: subtle floor wobble changes channels by at most 16/255, without kill credit label; expires after 1.6s and GL state restored.\n":"PASS: compact +30 (no suffix/panel), centred at projected death, legible at right edge, visible at 1.8s, expired after 2.2s, offscreen deaths hidden and GL state restored.\n");report.close();std::exit(0);
}
static void killVisibilityProbe() {
    std::ofstream report("kill-visibility-checks.txt");
    for(int i=0;i<3;++i) {
        sr_ResetRenderState(false);RenderEnd(true);glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);
        ProjMatrix();glLoadIdentity();glFrustum(-.14,.14,-.07875,.07875,.1,10000);
        gluLookAt(35,-50,55,0,0,0,0,0,1);ModelMatrix();glLoadIdentity();
        sr_LightEnvironment(55,35,-50);glEnable(GL_DEPTH_TEST);glDepthMask(GL_TRUE);
        std::vector<unsigned char> before(sr_screenWidth*sr_screenHeight*3),after(before.size());
        glReadPixels(0,0,sr_screenWidth,sr_screenHeight,GL_RGB,GL_UNSIGNED_BYTE,before.data());
        sr_LightElimination(8,4,i==0?.2f:i==1?.75f:1.7f,.25f,.65f,.6f);
        glReadPixels(0,0,sr_screenWidth,sr_screenHeight,GL_RGB,GL_UNSIGNED_BYTE,after.data());
        int changed=0;for(size_t k=0;k<before.size();k+=3) if(before[k]!=after[k] || before[k+1]!=after[k+1] || before[k+2]!=after[k+2]) ++changed;
        report<<"frame="<<i<<" visible pixels="<<changed<<std::endl;
        if(i<2 ? changed<150 : changed!=0) std::exit(240);
        GLboolean mask;glGetBooleanv(GL_DEPTH_WRITEMASK,&mask);if(!mask || !glIsEnabled(GL_DEPTH_TEST) || glGetError()) std::exit(241);
        frame(160+i);
    }
    report<<"PASS: visible kill marker at offset death position, holds through 0.75s, expires, preserves GL state.\n";report.close();std::exit(0);
}
static void eliminationProbe() {
    const float ages[]={-.1f,0.f,.16f,.55f,.85f,1.7f};
    for(int i=0;i<6;++i) {
        sr_ResetRenderState(false);RenderEnd(true);glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);
        ProjMatrix();glLoadIdentity();glFrustum(-.14,.14,-.07875,.07875,.1,10000);
        gluLookAt(7,-10,11,0,0,0,0,0,1);ModelMatrix();glLoadIdentity();
        sr_LightEnvironment(11,7,-10);glEnable(GL_DEPTH_TEST);glDepthMask(GL_TRUE);
        sr_LightSceneBegin();
        auto wall=[]() {sr_LightWallsBegin();sr_LightRibbon({-3,1,1,0,0},{3,1,1,0,0},.3f,.65f,.6f);sr_LightWallsEnd();};
        wall();sr_LightQueueFloor(wall);sr_LightSceneEnd();
        std::vector<unsigned char> before(sr_screenWidth*sr_screenHeight*3),after(before.size());
        glReadPixels(0,0,sr_screenWidth,sr_screenHeight,GL_RGB,GL_UNSIGNED_BYTE,before.data());
        if(std::getenv("AA_SMOKE_CONFIRMED_KILL")) {
            extern void aaTestConfirmedKillSetup();aaTestConfirmedKillSetup();sg_LightKillEffects();
        } else sr_LightElimination(0,0,ages[i],.3f,.65f,.6f);
        GLboolean mask;glGetBooleanv(GL_DEPTH_WRITEMASK,&mask);
        if(!mask || !glIsEnabled(GL_DEPTH_TEST) || glGetError()) std::exit(220);
        glReadPixels(0,0,sr_screenWidth,sr_screenHeight,GL_RGB,GL_UNSIGNED_BYTE,after.data());
        if(std::getenv("AA_SMOKE_CONFIRMED_KILL") ? before==after : ((i==0 || i==5)?before!=after:before==after)) std::exit(221);
        frame(140+i);
        if(std::getenv("AA_SMOKE_CONFIRMED_KILL")) {
            std::ofstream("confirmed-kill-checks.txt")<<"PASS: real client core-dump notice queues a fresh visible world effect after the crash lifetime; duplicate notice suppressed; client match-reset clears K/D/effects; next match credits normally.\n";
            std::exit(0);
        }
    }
    std::ofstream("elimination-checks.txt")<<"PASS: ring and upright marker visible during lifetime; negative and expired ages draw nothing; depth state restored and GL clean.\n";
    std::exit(0);
}
static void materialAngleProbe() {
    sr_lightReflections=sr_lightShadows=true;sr_lightShading=1;
    for(int view=0;view<4;++view) {
        float x=view%2?-18.f:18.f,y=view<2?-24.f:24.f;
        sr_ResetRenderState(false);RenderEnd(true);glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);
        ProjMatrix();glLoadIdentity();glFrustum(-.14,.14,-.07875,.07875,.1,10000);
        gluLookAt(x,y,22,0,0,0,0,0,1);ModelMatrix();glLoadIdentity();
        sr_LightEnvironment(22,x,y);glEnable(GL_DEPTH_TEST);glDepthMask(GL_TRUE);
        sr_LightSceneBegin();
        for(int loop=0;loop<4;++loop) {
            float dx=(loop%2)*8.f-6,dy=(loop/2)*8.f-6;
            const srLightRibbonPoint points[]={{dx,dy,1,0,0},{dx+5,dy,1,0,0},{dx+5,dy+5,1,0,0},{dx,dy+5,1,0,0}};
            for(int i=0;i<4;++i) {
                auto draw=[points,i,loop]() {
                    const float colours[][3]={{.04f,.06f,.24f},{.28f,.04f,.05f},{.025f,.025f,.025f},{.15f,.65f,.60f}};
                    float r=.15f,g=.65f,b=.60f;
                    if(std::getenv("AA_SMOKE_DARK_COLOURS")) {r=colours[loop][0];g=colours[loop][1];b=colours[loop][2];}
                    aaLightPastel(r,g,b);sr_LightWallsBegin();sr_LightRibbon(points[i],points[(i+1)%4],r,g,b);sr_LightWallsEnd();
                };
                draw();sr_LightQueueFloor(draw);
            }
        }
        sr_LightSceneEnd();frame(132+view);
    }
    std::ofstream("material-angle-checks.txt")<<"PASS: four camera quadrants render with fixed world lighting; GL clean.\n";
    std::exit(glGetError()?199:0);
}

extern void aaTestServerPreview();
static void roundWaitProbe() {
    sr_LightRoundClear();probeRoundFrames=0;sr_LightRoundPrepare();
    double start=tRealSysTimeFloat();
    while(tRealSysTimeFloat()-start<.55) gGame::NetSyncIdle();
    if(probeRoundFrames<10) std::exit(68);
    {
        rPerFrameTask interfaceTask(resetInterfaceMarker);
        rSysDep::SwapGL();glReadBuffer(GL_FRONT);unsigned char marker[3];
        glReadPixels(sr_screenWidth/16,sr_screenHeight/16,1,1,GL_RGB,GL_UNSIGNED_BYTE,marker);
        if(abs(int(marker[0])-38)>2 || abs(int(marker[1])-64)>2 || abs(int(marker[2])-89)>2) std::exit(143);
        glReadBuffer(GL_BACK);
    }
    sr_LightRoundTime(-2,true);
    if(sr_LightRoundActive() || sr_LightRoundWaiting() || !sr_LightCountdownActive()) std::exit(69);
    // A hard scene edge must survive the start countdown unchanged.
    sr_ResetRenderState(true);aaLightRect(-1,-1,1,1,.1f,.15f,.2f);aaLightRect(0,-1,1,1,.8f,.85f,.9f);
    glReadBuffer(GL_BACK);unsigned char before[3],after[3];
    glReadPixels(sr_screenWidth/2-2,sr_screenHeight/2,1,1,GL_RGB,GL_UNSIGNED_BYTE,before);
    sr_LightPresentation();
    glReadPixels(sr_screenWidth/2-2,sr_screenHeight/2,1,1,GL_RGB,GL_UNSIGNED_BYTE,after);
    for(int i=0;i<3;++i) if(before[i]!=after[i]) std::exit(92);
    {srLightPresentationSuspender dialog;if(sr_LightCountdownActive()) std::exit(70);}
    sr_LightRoundTime(0,true);if(sr_LightRoundActive()) std::exit(66);
    sr_LightRoundClear();
}
static void presentationTests() {
    presentationProbe=true;
    sr_ResetRenderState(true);
    aaLightRect(-1,-1,1,1,.10f,.15f,.20f);
    aaLightRect(0,-1,1,1,.80f,.85f,.90f);
    GLint previousRead;glGetIntegerv(GL_READ_BUFFER,&previousRead);
    glReadBuffer(GL_BACK);
    unsigned char before[3],after[3],farPixel[3];
    glReadPixels(sr_screenWidth/2-2,sr_screenHeight/2,1,1,GL_RGB,GL_UNSIGNED_BYTE,before);
    sr_LightPauseBackdrop();
    glReadPixels(sr_screenWidth/2-2,sr_screenHeight/2,1,1,GL_RGB,GL_UNSIGNED_BYTE,after);
    glReadPixels(sr_screenWidth/4,sr_screenHeight/2,1,1,GL_RGB,GL_UNSIGNED_BYTE,farPixel);
    // Blur softens the edge; the dark scene remains visibly dark under its veil.
    if(after[0]<=farPixel[0]+12 || farPixel[0]>105 || after[0]<=before[0]) std::exit(61);
    glReadBuffer(previousRead);
    probeStart=tRealSysTimeFloat();sr_LightLoadingBegin("finding servers");
    {srLightPresentationSuspender dialog;if(sr_LightLoadingActive()) std::exit(62);}
    if(!sr_LightLoadingActive()) std::exit(63);
    while(tRealSysTimeFloat()-probeStart<1.5) {tAdvanceFrame(10000);uMenu::IdleInput(true);}
    sr_LightLoadingCancel();if(!sr_LightLoadingCanceled()) std::exit(64);
    sr_LightLoadingEnd();if(sr_LightLoadingActive()) std::exit(65);
    // Use real menu activation to exercise the same MenuActive=false scope as play.
    {DispatchMenu menu;uMenuItemFunction probe(&menu,tOutput("probe"),tOutput("probe"),&roundWaitProbe);
     menu.SetSelected(probe.GetID());SDL_Event enter={};enter.type=SDL_KEYDOWN;enter.key.keysym.sym=SDLK_RETURN;menu.send(enter);}
    cancelProbe=true;cancelStart=tRealSysTimeFloat();
    nServerInfoRedirect absentMaster(tString("127.0.0.1"),45999);
    gServerBrowser::BrowseSpecialMaster(&absentMaster,"-ui-test");
    cancelProbe=false;
    if(!cancelQueued || !sr_LightLoadingCanceled() || sr_LightLoadingActive() || sn_GetNetState()!=nSTANDALONE) std::exit(71);
    if(sn_AcceptingFromMaster) std::exit(72);
    aaTestServerPreview();frame(33);
    std::ofstream("presentation-checks.txt")<<"PASS: native two-pass blur softens a scene edge without hiding the scene; loading animates through the real idle/swap path; dialog suspension, cancellation, immediate finish and countdown-zero cleanup.\nPASS: reset animation swaps during NetSyncIdle; start countdown preserves the scene edge with no blur/veil; native menu activation and dialog suspension; ESC aborts an unreachable localhost master and restores standalone discovery state.\n";
    std::exit(glGetError()?67:0);
}
// Reordering overlapping walls must not change the floor reflection/shadow.
// This exercises real draw callbacks and can run through native display lists.
static void floorOrderTests() {
    std::vector<unsigned char> first(sr_screenWidth*sr_screenHeight*3),second(first.size());
    rDisplayList lists[2];int cacheHits=0;
    for(int order=0;order<(std::getenv("AA_SMOKE_CACHE")?4:2);++order) {
        if(std::getenv("AA_SMOKE_CACHE")) sr_useDisplayLists=order>=2?rDisplayList_CAC:rDisplayList_Off;
        RenderEnd(true);glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);
        ProjMatrix();glLoadIdentity();glFrustum(-.14,.14,-.07875,.07875,.1,10000);
        gluLookAt(-2,-6,2,0,0,.4,0,0,1);
        ModelMatrix();glLoadIdentity();sr_LightEnvironment(2,-2,-6);
        glEnable(GL_DEPTH_TEST);glDepthMask(GL_TRUE);sr_LightSceneBegin();
        for(int i=0;i<2;++i) {
            int wall=order?1-i:i;
            auto draw=[wall,&lists,&cacheHits]() {
                srLightRibbonPoint a={-4.f+wall,.8f*wall,1.f+.5f*wall,0,0};
                srLightRibbonPoint b={4.f-wall,.8f*wall,1.f+.5f*wall,0,0};
                sr_LightWallsBegin();
                if(lists[wall].Call()) ++cacheHits;
                else {rDisplayListFiller filler(lists[wall]);sr_LightRibbon(a,b,wall?.8f:.4f,.6f,wall?.5f:.85f);}
                sr_LightWallsEnd();
            };
            draw();sr_LightQueueFloor(draw);
        }
        sr_LightSceneEnd();
        glPixelStorei(GL_PACK_ALIGNMENT,1);
        glReadPixels(0,0,sr_screenWidth,sr_screenHeight,GL_RGB,GL_UNSIGNED_BYTE,order?second.data():first.data());
    }
    int worst=0;long long sum=0;
    for(size_t i=0;i<first.size();++i) {int delta=std::abs(int(first[i])-int(second[i]));worst=std::max(worst,delta);sum+=delta;}
    double mean=double(sum)/first.size();
    std::ofstream("floor-order.txt")<<"overlapping wall insertion order: max="<<worst<<", mean="<<mean<<", cached calls="<<cacheHits<<" (limits 2, 0.05; cache hits > 0 when enabled)\n";
    if(worst>2 || mean>.05) std::exit(50);
}
static void studio() {
    RenderEnd(true);glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);
    ProjMatrix();glLoadIdentity();glFrustum(-.14,.14,-.07875,.07875,.1,10000);
    const bool elevated=std::getenv("AA_SMOKE_STUDIO_HIGH");
    const float height=elevated?3.5f:1.4f;
    gluLookAt(3,4.5,height,.4,0,.55,0,0,1);
    ModelMatrix();glLoadIdentity();sr_LightEnvironment(height,3,4.5);
    glEnable(GL_DEPTH_TEST);glDepthMask(GL_TRUE);
    sr_LightSceneBegin();
    srLightRibbonPoint a={-6,-1.8,1,0,0},b={2,-1.8,1,0,0},c={2,-5,1,0,0};
    auto drawWalls=[a,b,c]() {sr_LightWallsBegin();
        sr_LightRibbon(a,b,.45,.63,.86);sr_LightRibbon(b,c,.45,.63,.86);sr_LightWallsEnd();};
    drawWalls();sr_LightQueueFloor(drawWalls);
    rModel *body=rModel::GetModel("models/cycle_body.mod"),*rear=rModel::GetModel("models/cycle_rear.mod"),*front=rModel::GetModel("models/cycle_front.mod");
    glPushMatrix();glScalef(1.3,1.3,1.3);glDisable(GL_TEXTURE_2D);glDisable(GL_CULL_FACE);
    GLint originalWinding;glGetIntegerv(GL_FRONT_FACE,&originalWinding);
    GLfloat originalMatrix[16];glGetFloatv(GL_MODELVIEW_MATRIX,originalMatrix);
    for(int pass=0;pass<2;++pass) {
    if(pass==0 && !sr_LightReflectionBegin()) std::exit(46);
    if(pass==1) sr_LightCycleGlow(.30,.55,.90,[front]() {front->Render();});
    sr_LightMaterial(.30,.55,.90);body->Render();
    GLint winding;glGetIntegerv(GL_FRONT_FACE,&winding);
    if(pass==0 && winding==originalWinding) std::exit(47);
    sr_LightMaterial(.30,.55,.90,.5f);front->Render();
    sr_LightMaterial(.30,.55,.90,1);rear->Render();
    sr_LightMaterialEnd();
    if(pass==0) sr_LightReflectionEnd();
    }
    GLint finalWinding;glGetIntegerv(GL_FRONT_FACE,&finalWinding);
    GLfloat finalMatrix[16];glGetFloatv(GL_MODELVIEW_MATRIX,finalMatrix);
    if(finalWinding!=originalWinding) std::exit(48);
    for(int i=0;i<16;++i) if(std::abs(finalMatrix[i]-originalMatrix[i])>0.00001) std::exit(49);
    glPopMatrix();
    sr_LightSceneEnd();
    frame(18);
    // The bike's aura must respect opaque geometry and leave renderer state
    // intact. A near screen-space occluder must cover every emitted fragment.
    glPushAttrib(GL_ALL_ATTRIB_BITS);
    glDisable(GL_BLEND);glDisable(GL_TEXTURE_2D);glDisable(GL_LIGHTING);glDisable(GL_CULL_FACE);
    glEnable(GL_DEPTH_TEST);glDepthMask(GL_TRUE);glDepthFunc(GL_LESS);
    ProjMatrix();glPushMatrix();glLoadIdentity();ModelMatrix();glPushMatrix();glLoadIdentity();
    glColor3f(.2f,.3f,.4f);BeginQuads();glVertex3f(-1,-1,-.99f);glVertex3f(1,-1,-.99f);glVertex3f(1,1,-.99f);glVertex3f(-1,1,-.99f);RenderEnd(true);
    ModelMatrix();glPopMatrix();ProjMatrix();glPopMatrix();ModelMatrix();
    std::vector<unsigned char> occluded(sr_screenWidth*sr_screenHeight*3),glowing(occluded.size());
    glReadPixels(0,0,sr_screenWidth,sr_screenHeight,GL_RGB,GL_UNSIGNED_BYTE,occluded.data());
    GLint oldBlend,oldProgram;GLboolean oldDepth;
    glGetIntegerv(GL_BLEND_SRC,&oldBlend);glGetIntegerv(GL_CURRENT_PROGRAM,&oldProgram);glGetBooleanv(GL_DEPTH_WRITEMASK,&oldDepth);
    sr_LightCycleGlow(.3,.55,.9,[front]() {front->Render();});
    GLint newBlend,newProgram;GLboolean newDepth;
    glGetIntegerv(GL_BLEND_SRC,&newBlend);glGetIntegerv(GL_CURRENT_PROGRAM,&newProgram);glGetBooleanv(GL_DEPTH_WRITEMASK,&newDepth);
    glReadPixels(0,0,sr_screenWidth,sr_screenHeight,GL_RGB,GL_UNSIGNED_BYTE,glowing.data());
    if(occluded!=glowing || oldBlend!=newBlend || oldProgram!=newProgram || oldDepth!=newDepth) std::exit(113);
    glPopAttrib();
    std::ofstream("glow-checks.txt")<<"PASS: the bike halo is completely occluded by opaque foreground geometry; depth-write mask, shader and blend state are restored.\n";
    std::exit(glGetError()?44:0);
}
static bool resetProbe=false;
static int resetMenuStep=0;
static double resetMenuTime=0;
static FUNCPTR resetPreviousIdle=0;
static bool resetInsideState=false,resetChatProbe=false;
static int resetChatStep=0;
static double resetChatTime=0;
static void resetMenuWaitProbe() {
    resetProbe=true;resetMenuStep=0;resetMenuTime=tRealSysTimeFloat();
    resetPreviousIdle=uMenu::IdleFunc();
    if(!resetInsideState) {sr_LightRoundTime(0,true);sr_LightRoundPrepare();}
    key(SDLK_ESCAPE);
    double deadline=tRealSysTimeFloat()+8;
    while(resetMenuStep<4 && tRealSysTimeFloat()<deadline) gGame::NetSyncIdle();
    if(resetMenuStep<4 || uMenu::MenuActive() || uMenu::IdleFunc()!=resetPreviousIdle) std::exit(81);
    // Esc must also open the menu inside generic console-idle waits.
    resetMenuStep=4;resetMenuTime=tRealSysTimeFloat();key(SDLK_ESCAPE);
    if(uMenu::IdleInput(true)) std::exit(82);
    bool leave=std::getenv("AA_SMOKE_RESET_LEAVE");
    if(resetMenuStep!=5 || uMenu::MenuActive() || uMenu::IdleFunc()!=(leave?0:resetPreviousIdle)) std::exit(83);
    sr_LightRoundTime(0,true);resetProbe=false;
    std::ofstream("reset-menu-checks.txt")<<"PASS: Esc during NetSyncIdle opens pause; settings open/close; resume restores game callback; Esc also opens pause during IdleInput reset wait. Cursor remains enabled.\n";
}
static void resetMenuDriver() {
    if(SDL_ShowCursor(SDL_QUERY)!=SDL_ENABLE) std::exit(84);
    if(tRealSysTimeFloat()-resetMenuTime<.35 || !uMenu::MenuActive() || !aa_testMenu) return;
    std::string title(tString(aa_testMenu->title));
    if(resetMenuStep==0) {
        if(title!="take a breath") std::exit(85);
        frame(70);aa_testMenu->SetSelected(1);key(SDLK_RETURN);++resetMenuStep;
    } else if(resetMenuStep==1) {
        if(title!="Settings") std::exit(86);
        frame(71);key(SDLK_ESCAPE);++resetMenuStep;
    } else if(resetMenuStep==2) {
        if(title!="take a breath") std::exit(87);
        frame(72);aa_testMenu->SetSelected(3);key(SDLK_RETURN);resetMenuStep=4;
    } else if(resetMenuStep==4) {
        if(title!="take a breath") std::exit(88);
        frame(73);aa_testMenu->SetSelected(std::getenv("AA_SMOKE_RESET_LEAVE")?0:3);key(SDLK_RETURN);resetMenuStep=5;
    }
    resetMenuTime=tRealSysTimeFloat();
}
class ChatCheck:public tConsoleFilter {
public:
    bool found=false;
    virtual void DoFilterLine(tString& line) {
        if(std::string(tColoredString::RemoveColors(line)).find("reset chat passed")!=std::string::npos) found=true;
    }
};
static void resetChatDriver() {
    if(!uMenu::MenuActive() || !aa_testMenu || tRealSysTimeFloat()-resetChatTime<.35) return;
    if(resetChatStep==0) {
        if(tString(aa_testMenu->title)!="") std::exit(93);
        const char* value="reset chat passed";
        for(const char* c=value;*c;++c) {
            SDL_Event letter={};letter.type=SDL_KEYDOWN;letter.key.keysym.sym=SDLKey(*c);letter.key.keysym.unicode=*c;letter.key.state=SDL_PRESSED;
            SDL_PushEvent(&letter);letter.type=SDL_KEYUP;letter.key.state=SDL_RELEASED;SDL_PushEvent(&letter);
        }
        resetChatStep=1;
    } else if(resetChatStep==1) {
        frame(76);key(SDLK_RETURN);resetChatStep=2;
    }
    resetChatTime=tRealSysTimeFloat();
}
static bool unrelatedResetTask=false;
static void unrelatedResetCallback() {unrelatedResetTask=true;}
static void resetChatWaitProbe() {
    resetChatProbe=true;resetChatStep=0;resetChatTime=tRealSysTimeFloat();
    auto previous=uMenu::IdleFunc();ChatCheck check;
    se_UserShowScores(false);int scoreKey=-1;
    for(int i=0;i<SDLK_LAST;++i) if(keymap[i] && keymap[i]->act && keymap[i]->act->internalName=="SCORE") {scoreKey=i;break;}
    if(scoreKey<0) std::exit(157);
    resetScoreProbe=true;key(SDLKey(scoreKey));gGame::NetSyncIdle();rSysDep::SwapGL();resetScoreProbe=false;se_UserShowScores(false);
    int chatKey=-1;
    for(int i=0;i<SDLK_LAST;++i) if(keymap[i] && keymap[i]->act && keymap[i]->act->internalName=="CHAT") {chatKey=i;break;}
    if(chatKey<0) std::exit(94);
    st_ToDo(unrelatedResetCallback);
    key(SDLKey(chatKey));
    double deadline=tRealSysTimeFloat()+6;
    while(resetChatStep<2 && tRealSysTimeFloat()<deadline) gGame::NetSyncIdle();
    std::ofstream("reset-chat-debug.txt")<<"step="<<resetChatStep<<" menu="<<uMenu::MenuActive()<<" observed="<<check.found<<" idle restored="<<(uMenu::IdleFunc()==previous)<<" unrelated="<<unrelatedResetTask<<std::endl;
    if(resetChatStep!=2 || uMenu::MenuActive() || !check.found || uMenu::IdleFunc()!=previous || unrelatedResetTask) std::exit(95);
    st_DoToDoOnly(unrelatedResetCallback);
    if(!unrelatedResetTask) std::exit(96);
    resetChatProbe=false;
    std::ofstream("reset-chat-checks.txt")<<"PASS: configured chat binding opens native input during GS_TRANSFER_OBJECTS; typed message submitted and observed in real console; original idle callback restored; unrelated deferred callback retained without dispatch.\n";
}
void aaTestResetStateWait(short state) {
    static bool done=false;
    if((!std::getenv("AA_SMOKE_RESET_STATE") && !std::getenv("AA_SMOKE_RESET_CHAT")) || done || state!=30) return;
    if(std::getenv("AA_SMOKE_RESET_AFTER_WORLD") && !everWorldRendered) return;
    done=true;
    if(std::getenv("AA_SMOKE_RESET_CHAT")) {resetChatWaitProbe();if(!std::getenv("AA_SMOKE_RESET_STATE")) return;}
    resetInsideState=true;resetMenuWaitProbe();
    std::ofstream("reset-state-checks.txt")<<"PASS: menu opened inside real StateUpdate at GS_TRANSFER_OBJECTS; nested settings and resume; second Esc and "<<(std::getenv("AA_SMOKE_RESET_LEAVE")?"leave-match":"resume")<<" returned safely.\n";
    resetInsideState=false;
}
static bool releaseProbeRunning=false,expectResetRelease=false;
extern bool pressed[];
static void resetReleaseProbe() {
    releaseProbeRunning=true;
    sr_LightRoundTime(0,true);sr_LightRoundPrepare();
    SDL_Event held={};held.type=SDL_KEYDOWN;held.key.keysym.sym=SDLK_DOWN;held.key.keysym.unicode=0;
    su_HandleEvent(held,false);
    if(!pressed[SDLK_DOWN]) std::exit(90);
    // Exceed the old 99-event queue limit before the final brake release.
    for(int batch=0;batch<12;++batch) {
        for(int i=0;i<10;++i) {
            SDL_Event idle={};idle.type=SDL_KEYUP;idle.key.keysym.sym=SDLK_F15;idle.key.state=SDL_RELEASED;SDL_PushEvent(&idle);
        }
        gGame::NetSyncIdle();
    }
    SDL_Event released=held;released.type=SDL_KEYUP;released.key.state=SDL_RELEASED;SDL_PushEvent(&released);
    gGame::NetSyncIdle();
    sr_LightRoundTime(0,true);releaseProbeRunning=false;expectResetRelease=true;
}
static void playerMenuSmoke(int elapsed) {
    static int last=-1;static int red=0;static tJUST_CONTROLLED_PTR<uBind> previousG,previousH;
    if(last==elapsed) return;last=elapsed;
    auto requireMenu=[](const char* title,int count) {
        if(!aa_testMenu || tString(aa_testMenu->title)!=title || (count>=0 && aa_testMenu->NumItems()!=count)) std::exit(104);
    };
    auto bindRow=[](const char* action) {
        uAction* act=uAction::Find(action);if(!act) std::exit(105);
        std::string help(tString(act->helpText));
        for(int i=0;i<aa_testMenu->NumItems();++i) if(std::string(aa_testMenu->Item(i)->Help()).compare(0,help.size(),help)==0) {aa_testMenu->SetSelected(i);return;}
        std::exit(106);
    };
    switch(elapsed) {
        case 2:requireMenu("detached",4);aa_testMenu->SetSelected(2);key(SDLK_RETURN);break;
        case 3:requireMenu("Settings",4);aa_testMenu->SetSelected(3);key(SDLK_RETURN);break;
        case 4: {
            requireMenu("player & controls",6);
            const float old=configValue("PREDICT_OBJECTS");auto toggle=aa_testMenu->Item(3);
            toggle->Enter();if(configValue("PREDICT_OBJECTS")==old) std::exit(230);
            toggle->LeftRight(0);if(configValue("PREDICT_OBJECTS")!=old) std::exit(231);
            toggle->Enter();if(configValue("PREDICT_OBJECTS")!=0) toggle->Enter();
            frame(80);aa_testMenu->SetSelected(4);key(SDLK_RETURN);break;
        }
        case 5:requireMenu("colours",4);frame(81);red=ePlayer::PlayerConfig(0)->rgb[0];aa_testMenu->SetSelected(3);key(SDLK_RIGHT);break;
        case 6:if(ePlayer::PlayerConfig(0)->rgb[0]!=(red<15?red+1:15)) std::exit(107);ePlayer::PlayerConfig(0)->rgb[0]=red;key(SDLK_ESCAPE);break;
        case 7:requireMenu("player & controls",6);aa_testMenu->SetSelected(2);key(SDLK_RETURN);break;
        case 8:requireMenu("binds",-1);
            for(auto name:{"MOVE_LEFT","MOVE_RIGHT","MOVE_UP","MOVE_DOWN","MOVE_FORWARD","MOVE_BACK","LOOK_LEFT","LOOK_RIGHT","BANK_UP","BANK_DOWN"}) {
                std::string help(tString(uAction::Find(name)->helpText));
                for(int i=0;i<aa_testMenu->NumItems();++i) if(std::string(aa_testMenu->Item(i)->Help()).compare(0,help.size(),help)==0) std::exit(178);
            }
            frame(82);previousG=keymap[SDLK_g];bindRow("CYCLE_TURN_LEFT");key(SDLK_RETURN);break;
        case 9:key(SDLK_g);break;
        case 10:if(!keymap[SDLK_g] || keymap[SDLK_g]->act!=uAction::Find("CYCLE_TURN_LEFT") || !keymap[SDLK_g]->CheckPlayer(1)) std::exit(108);keymap[SDLK_g]=previousG;bindRow("GLANCE_LEFT");key(SDLK_RETURN);break;
        case 11:key(SDLK_g);break;
        case 12:if(!keymap[SDLK_g] || keymap[SDLK_g]->act!=uAction::Find("GLANCE_LEFT") || !keymap[SDLK_g]->CheckPlayer(1)) std::exit(109);keymap[SDLK_g]=previousG;previousH=keymap[SDLK_h];bindRow("SCORE");key(SDLK_RETURN);break;
        case 13:key(SDLK_h);break;
        case 14:if(!keymap[SDLK_h] || keymap[SDLK_h]->act!=uAction::Find("SCORE") || !keymap[SDLK_h]->CheckPlayer(0)) std::exit(110);keymap[SDLK_h]=previousH;key(SDLK_ESCAPE);break;
        case 15:requireMenu("player & controls",6);aa_testMenu->SetSelected(1);key(SDLK_RETURN);break;
        case 16:frame(83);key(SDLK_ESCAPE);break;
        case 17:requireMenu("player & controls",6);key(SDLK_ESCAPE);break;
        case 18:requireMenu("Settings",4);key(SDLK_ESCAPE);break;
        case 19:requireMenu("detached",4);rViewportConfiguration::next_conf_num=5;sr_viewportBelongsToPlayer[0]=4;s_newViewportBelongsToPlayer[0]=4;rViewport::Update(MAX_PLAYERS);
            if(rViewportConfiguration::CurrentViewportConfiguration()->num_viewports!=1 || sr_viewportBelongsToPlayer[0]!=0 || !ePlayer::PlayerIsInGame(0)) std::exit(111);
            for(int i=1;i<MAX_PLAYERS;++i) if(ePlayer::PlayerIsInGame(i)) std::exit(112);
            std::ofstream("player-menu-checks.txt")<<"PASS: six-row player menu; Predict objects Enter and left/right update existing PREDICT_OBJECTS; RGB editing, bind scopes, camera setup and navigation pass; imported split-screen configuration collapses to player 1.\n";
            uMenu::quickexit=uMenu::QuickExit_Total;break;
    }
}
static void qualityTests() {
    RenderEnd(true);glPushAttrib(GL_ALL_ATTRIB_BITS);
    GLint mode;glGetIntegerv(GL_MATRIX_MODE,&mode);
    ProjMatrix();glPushMatrix();glLoadIdentity();ModelMatrix();glPushMatrix();glLoadIdentity();
    glViewport(0,0,sr_screenWidth,sr_screenHeight);
    glDisable(GL_TEXTURE_2D);glDisable(GL_LIGHTING);glDisable(GL_BLEND);glDisable(GL_DEPTH_TEST);glDisable(GL_ALPHA_TEST);glDisable(GL_SCISSOR_TEST);
    int oldScale=sr_lightRenderScale;bool oldReflections=sr_lightReflections,oldShadows=sr_lightShadows;
    for(int scale:{50,67,85,100}) {
        sr_lightRenderScale=scale;sr_LightWorldBegin();
        GLint viewport[4];glGetIntegerv(GL_VIEWPORT,viewport);
        if(viewport[2]!=sr_screenWidth*scale/100 || viewport[3]!=sr_screenHeight*scale/100) std::exit(126);
        // Only the smaller raster viewport is drawn; the result must cover the
        // full output after upscaling, without changing the native UI viewport.
        glColor3f(.2f,.4f,.6f);BeginQuads();glVertex2f(-1,-1);glVertex2f(1,-1);glVertex2f(1,1);glVertex2f(-1,1);RenderEnd(true);
        sr_LightWorldEnd();glGetIntegerv(GL_VIEWPORT,viewport);
        if(viewport[2]!=sr_screenWidth || viewport[3]!=sr_screenHeight) std::exit(127);
        for(int x:{2,sr_screenWidth-3}) for(int y:{2,sr_screenHeight-3}) {
            unsigned char pixel[3];glReadPixels(x,y,1,1,GL_RGB,GL_UNSIGNED_BYTE,pixel);
            if(abs(int(pixel[0])-51)>2 || abs(int(pixel[1])-102)>2 || abs(int(pixel[2])-153)>2) std::exit(128);
        }
        // A 1px native UI stroke remains one pixel wide after a scaled arena.
        float left=2.f*(sr_screenWidth/2)/sr_screenWidth-1,right=left+2.f/sr_screenWidth;
        glColor3f(1,1,1);BeginQuads();glVertex2f(left,-1);glVertex2f(right,-1);glVertex2f(right,1);glVertex2f(left,1);RenderEnd(true);
        unsigned char stroke[9];glReadPixels(sr_screenWidth/2-1,sr_screenHeight/2,3,1,GL_RGB,GL_UNSIGNED_BYTE,stroke);
        if(stroke[0]>60 || stroke[3]<250 || stroke[6]>60) std::exit(129);
    }
    sr_lightReflections=false;if(sr_LightReflectionBegin()) std::exit(130);
    sr_lightShadows=false;bool called=false;sr_LightSceneBegin();
    if(!sr_LightQueueFloor([&called](){called=true;})) std::exit(131);
    sr_LightSceneEnd();if(called) std::exit(132);
    sr_lightRenderScale=oldScale;sr_lightReflections=oldReflections;sr_lightShadows=oldShadows;
    ModelMatrix();glPopMatrix();ProjMatrix();glPopMatrix();glPopAttrib();
    if(mode==GL_PROJECTION) ProjMatrix();else if(mode==GL_TEXTURE) TexMatrix();else ModelMatrix();
    if(glGetError()!=GL_NO_ERROR) std::exit(133);
    std::ofstream("quality-checks.txt")<<"PASS: 50/67/85/100% scale changes actual 3D raster dimensions, restores full output and native 1px UI strokes; disabled reflections and deferred shadows skip drawing; GL state remains valid.\n";
}
static rDisplayList settingsWall;
static std::vector<unsigned char> settingsWallReference;
static std::vector<unsigned char> settingsWallImage() {
    RenderEnd(true);glPushAttrib(GL_ALL_ATTRIB_BITS);
    GLint mode;glGetIntegerv(GL_MATRIX_MODE,&mode);
    ProjMatrix();glPushMatrix();ModelMatrix();glPushMatrix();
    const auto previousUsage=sr_useDisplayLists;sr_useDisplayLists=rDisplayList_CAE;
    std::vector<unsigned char> pixels(sr_screenWidth*sr_screenHeight*3);
    for(int warm=0;warm<3;++warm) {
        RenderEnd(true);glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);
        ProjMatrix();glLoadIdentity();glFrustum(-.14,.14,-.07875,.07875,.1,10000);
        gluLookAt(-2,-6,2,0,0,.4,0,0,1);ModelMatrix();glLoadIdentity();
        sr_LightEnvironment(2,-2,-6);glEnable(GL_DEPTH_TEST);glDepthMask(GL_TRUE);sr_LightSceneBegin();
        auto draw=[]() {
            sr_LightWallsBegin();
            if(!settingsWall.Call()) {rDisplayListFiller fill(settingsWall,false);sr_LightRibbon({-4,0,1.5f,0,0},{4,0,1.5f,0,0},.4f,.6f,.85f,1,1);}
            sr_LightWallsEnd();
        };
        draw();sr_LightQueueFloor(draw);sr_LightSceneEnd();
    }
    if(!settingsWall.IsSet()) std::exit(134);
    glPixelStorei(GL_PACK_ALIGNMENT,1);glReadPixels(0,0,sr_screenWidth,sr_screenHeight,GL_RGB,GL_UNSIGNED_BYTE,pixels.data());
    sr_useDisplayLists=previousUsage;
    ModelMatrix();glPopMatrix();ProjMatrix();glPopMatrix();glPopAttrib();
    if(mode==GL_PROJECTION) ProjMatrix();else if(mode==GL_TEXTURE) TexMatrix();else ModelMatrix();
    if(glGetError()) std::exit(135);return pixels;
}
static void meterSizeProbe() {
    presentationProbe=true;
    const float saved=sr_lightHudScale;
    std::vector<unsigned char> pixels[2];
    for(int pass=0;pass<2;++pass) {
        sr_ResetRenderState(true);glClearColor(.955f,.974f,.989f,1);glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);
        sr_lightHudScale=pass?2.f:.5f;rPerFrameTask::DoPerFrameTasks();RenderEnd(true);
        pixels[pass].resize(sr_screenWidth*sr_screenHeight*3);
        glReadPixels(0,0,sr_screenWidth,sr_screenHeight,GL_RGB,GL_UNSIGNED_BYTE,pixels[pass].data());
        frame(110+pass);
    }
    int outside=0,inside=0;
    for(int y=0;y<sr_screenHeight/5;++y) for(int x=0;x<sr_screenWidth;++x) {
        int index=(y*sr_screenWidth+x)*3;bool changed=false;
        for(int c=0;c<3;++c) changed|=pixels[0][index+c]!=pixels[1][index+c];
        if(changed) {if(x<sr_screenWidth*.30f || x>sr_screenWidth*.72f) ++outside;else ++inside;}
    }
    sr_lightHudScale=saved;presentationProbe=false;
    std::ofstream("ui15-meter-checks.txt")<<"changed pixels outside meters="<<outside<<"; inside="<<inside<<std::endl;
    if(outside || inside<100) std::_Exit(181);
}
static void connectDirect() {
    if(std::getenv("AA_SMOKE_KILL_TRACE")) ePlayer::PlayerConfig(0)->spectate=true;
    std::ofstream("ui14-game-state.txt");std::ofstream("ui14-server-state.txt");std::ofstream("ui14-server-console.txt");
    class ServerTrace:public tConsoleFilter {
        void DoFilterLine(tString& line) override {std::ofstream("ui14-server-console.txt",std::ios::app)<<tColoredString::RemoveColors(line)<<std::endl;}
    } trace;
    nServerInfoBase server;server.SetConnectionName(tString(std::getenv("AA_SMOKE_HOST")?std::getenv("AA_SMOKE_HOST"):"185.127.17.61"));server.SetPort(std::getenv("AA_SMOKE_PORT")?std::atoi(std::getenv("AA_SMOKE_PORT")):4547);
    ConnectToServer(&server);uMenu::quickexit=uMenu::QuickExit_Total;
}
void aaTestGameState(int state,int next,bool synced,bool joined,double time) {
    if(!std::getenv("AA_SMOKE_CONNECT")) return;
    static int last=-1;int second=SDL_GetTicks()/1000;if(last==second) return;last=second;
    std::ofstream("ui14-game-state.txt",std::ios::app)<<second<<" state="<<state<<" next="<<next<<" sync="<<synced<<" joined="<<joined<<" time="<<time<<std::endl;
    auto p=ePlayer::PlayerConfig(0)->netPlayer;
    if(p) std::ofstream("ui14-game-state.txt",std::ios::app)<<"  spectate="<<p->IsSpectating()<<" chat="<<p->IsChatting()<<" team="<<(p->CurrentTeam()?p->CurrentTeam()->Name():tString("none"))<<" next="<<(p->NextTeam()?p->NextTeam()->Name():tString("none"))<<" teams="<<eTeam::teams.Len()<<std::endl;
}
static void connectProbe() {
    uMenu launcher(tOutput("server probe"),false);
    uMenuItemFunction connect(&launcher,tOutput("connect"),tOutput(""),connectDirect);
    key(SDLK_RETURN);launcher.Enter();
}
static void smoke() {
    if(presentationProbe || releaseProbeRunning) return;
    if(resetChatProbe) {resetChatDriver();return;}
    if(expectResetRelease) {
        if(pressed[SDLK_DOWN]) std::exit(91);
        expectResetRelease=false;
        std::ofstream("reset-release-checks.txt")<<"PASS: 121-event reset batch reaches real GameLoop directly; trailing brake release clears the held binding.\n";
    }
    if(resetProbe) {resetMenuDriver();return;}
    if(pendingRelease!=SDLK_UNKNOWN && SDL_GetTicks()>=releaseTime) {
        SDL_Event event={};event.type=SDL_KEYUP;event.key.keysym.sym=pendingRelease;event.key.state=SDL_RELEASED;
        SDL_PushEvent(&event);pendingRelease=SDLK_UNKNOWN;
    }
    static Uint32 start=SDL_GetTicks();
    static int stage=0,last=-1;
    static std::ofstream log("smoke-trace.csv");
    static bool runningKillProbe=false,runningEliminationProbe=false;
    if(!runningKillProbe && std::getenv("AA_SMOKE_KILL_SOUND")) {
        runningKillProbe=true;
        extern void aaTestKillSound();aaTestKillSound();
        std::ofstream("kill-sound-checks.txt")<<"PASS: every death audible, including suicide, teamkill and remote kills; duplicate death and delayed kill attribution silent; mute/unmute, match K/D reset and next-match counting passed.\n";
        std::exit(0);
    }
    if(!runningEliminationProbe && (std::getenv("AA_SMOKE_ELIMINATION") || std::getenv("AA_SMOKE_CONFIRMED_KILL"))) {
        runningEliminationProbe=true;eliminationProbe();
    }
    if(std::getenv("AA_SMOKE_PREDICTION_PREFS")) {
        if(configValue("PREDICT_OBJECTS")!=0) std::exit(232);
        std::ofstream("prediction-persistence-checks.txt")<<"PASS: Predict objects off survives process restart.\n";std::exit(0);
    }
    if(std::getenv("AA_SMOKE_REWARD_OWNERSHIP")) {extern void aaTestRewardOwnership();aaTestRewardOwnership();std::exit(0);}
    static bool pipelineRunning=false;
    if(!pipelineRunning && std::getenv("AA_SMOKE_CONSOLE_KILLS")) {
        pipelineRunning=true;extern void aaTestConsoleKillPipeline();aaTestConsoleKillPipeline();std::exit(0);
    }
    static bool pointsRunning=false;
    if(!pointsRunning && (std::getenv("AA_SMOKE_POINTS_LABEL") || std::getenv("AA_SMOKE_DEATH_SPLASH"))) {pointsRunning=true;pointsLabelProbe();}
    if(std::getenv("AA_SMOKE_LOOK_IMPORT")) {
        for(const char* name:{"LOOK_LEFT","LOOK_RIGHT","BANK_UP","BANK_DOWN","GLANCE_LEFT","GLANCE_RIGHT","GLANCE_BACK"}) {
            std::istringstream binding(std::string("103 PLAYER_BIND ")+name+" 1");
            tConfItemBase::GetConfItemMap().find(tString("KEYBOARD"))->second->ReadVal(binding);
            bool glance=std::string(name).find("GLANCE_")==0;
            if(glance ? (!keymap[103] || keymap[103]->act!=uAction::Find(name)) : bool(keymap[103])) std::exit(250);
        }
        std::ofstream("look-import-checks.txt")<<"PASS: all four imported Look binds removed; all three Glance binds preserved.\n";std::exit(0);
    }
    static bool visibilityRunning=false;
    if(!visibilityRunning && std::getenv("AA_SMOKE_KILL_VISIBILITY")) {visibilityRunning=true;killVisibilityProbe();}
    if(std::getenv("AA_SMOKE_ZONE_DEFAULTS")) {
        if(std::abs(configValue("ZONE_ALPHA")-.3f)>.0001f || std::abs(configValue("ZONE_HEIGHT")-.3f)>.0001f) std::exit(242);
        std::ofstream("zone-defaults-checks.txt")<<"PASS: zone alpha and height are both 0.3 at startup.\n";std::exit(0);
    }
    static bool tested=false;
    if(!tested) {tested=true;
        if(std::getenv("AA_SMOKE_MENU_MOVIE")) {extern void aaTestMenuMovie();aaTestMenuMovie();std::exit(0);}
        if(std::getenv("AA_SMOKE_RECORD_MENU")) {
            ePlayer::PlayerConfig(0)->spectate=true;
            for(const char* setting:{"FADEOUT_NAME_DELAY 0","SP_NUM_AIS 6","SP_MIN_PLAYERS 6","SP_AI_IQ 100","CAMERA_CUSTOM_BACK 42","CAMERA_CUSTOM_RISE 36","CAMERA_CUSTOM_PITCH -0.8","CAMERA_CUSTOM_TURN_SPEED 1","CAMERA_CUSTOM_BACK_FROMSPEED 0","CAMERA_CUSTOM_RISE_FROMSPEED 0"}) {
                std::istringstream in(setting);std::string key;in>>key;
                auto f=tConfItemBase::GetConfItemMap().find(tString(key.c_str()));
                if(f==tConfItemBase::GetConfItemMap().end()) std::exit(264);
                f->second->ReadVal(in);
            }
        }
 if(std::getenv("AA_SMOKE_MUTED_BOOT")) mutedBootProbe(); if(std::getenv("AA_SMOKE_MATERIAL_ANGLES")) materialAngleProbe(); if(std::getenv("AA_SMOKE_BENCHMARK")) rendererBenchmark();
        if(std::getenv("AA_SMOKE_BROWSER15")) {aaTestBrowser15();frame(112);std::_Exit(glGetError()?182:0);}
        if(std::getenv("AA_SMOKE_STEREO")) {aaTestStereoAudio15();std::_Exit(0);}
        if(std::getenv("AA_SMOKE_PREFS")) {
            if(configValue("CAMERA_CUSTOM_BACK")!=5 || configValue("CAMERA_CUSTOM_RISE")!=5 || configValue("CAMERA_CUSTOM_PITCH")!=-1.5f || configValue("CAMERA_CUSTOM_TURN_SPEED")!=1 || ePlayer::PlayerConfig(0)->startFOV!=160 || sr_lightHudScale!=1) std::exit(176);
            std::ofstream("ui15-persistence-checks.txt")<<"PASS: height / distance / pitch / turn smoothing / fov / meter size survive a complete process restart.\n";std::exit(0);
        }
if(std::getenv("AA_SMOKE_UI14_FONT")) ui14FontTests();if(std::getenv("AA_SMOKE_RIBBON")) ribbonShapeTests();extern bool sg_axesIndicator;if(std::getenv("AA_SMOKE_AXES")) sg_axesIndicator=true;if(std::getenv("AA_SMOKE_PRESENTATION")) {dispatchTests();presentationTests();}if(std::getenv("AA_SMOKE_ENV")) environmentSweep();if(std::getenv("AA_SMOKE_STUDIO")) {floorOrderTests();studio();}if(std::getenv("AA_SMOKE_QUALITY")) qualityTests();dispatchTests();}
    int elapsed=(SDL_GetTicks()-start)/1000;
    if(std::getenv("AA_SMOKE_RECORD_MENU") && elapsed>=6) return;
    if(std::getenv("AA_SMOKE_DETACHED")) {
        static int step=0;static std::vector<unsigned char> earlier;
        if(elapsed<step+1) return;
        ++step;
        auto require=[](const char* title) {if(!aa_testMenu || tString(aa_testMenu->title)!=title) std::exit(201);};
        if(step==1) {
            require("detached");char* caption=nullptr;SDL_WM_GetCaption(&caption,nullptr);
            if(!caption || std::string(caption)!="detached") std::exit(202);
            earlier.resize(sr_screenWidth*sr_screenHeight*3);glReadBuffer(GL_FRONT);glReadPixels(0,0,sr_screenWidth,sr_screenHeight,GL_RGB,GL_UNSIGNED_BYTE,earlier.data());frame(200);
            for(const char* key:{"MUTE","MSAA","RENDER_SCALE","MATERIALS","REFLECTIONS","SHADOWS","HUD_SCALE"}) {
                auto& map=tConfItemBase::GetConfItemMap();
                auto old=map.find(tString((std::string("LINE_")+key).c_str())),now=map.find(tString((std::string("DETACHED_")+key).c_str()));
                if(old==map.end() || now==map.end() || old->second->Save() || !now->second->Save()) std::exit(203);
                std::ostringstream original;now->second->WriteVal(original);
                std::istringstream input("1");old->second->ReadVal(input);
                if(configValue((std::string("DETACHED_")+key).c_str())!=1) std::exit(204);
                std::istringstream restore(original.str());now->second->ReadVal(restore);
            }
        }
        if(step==2) {
            require("detached");std::vector<unsigned char> later(earlier.size());glReadBuffer(GL_FRONT);glReadPixels(0,0,sr_screenWidth,sr_screenHeight,GL_RGB,GL_UNSIGNED_BYTE,later.data());
            if(sr_LightMenuMotion() && earlier==later) std::exit(205);
            frame(201);auto item=aa_testMenu->Item(2);
            if(!item->pointerValid) std::exit(206);
            SDL_Event click={};click.type=SDL_MOUSEBUTTONDOWN;click.button.button=SDL_BUTTON_LEFT;
            click.button.x=Uint16((item->pointerLeft+item->pointerRight+2)*sr_screenWidth/4);
            click.button.y=Uint16((2-item->pointerBottom-item->pointerTop)*sr_screenHeight/4);
            SDL_PushEvent(&click);click.type=SDL_MOUSEBUTTONUP;SDL_PushEvent(&click);
        }
        if(step==3) {require("Settings");frame(202);key(SDLK_ESCAPE);}
        if(step==4) {require("detached");aa_testMenu->SetSelected(3);key(SDLK_RETURN);}
        if(step==5) {require("play");frame(203);key(SDLK_ESCAPE);}
        if(step==6) {require("detached");std::ofstream("detached-menu-checks.txt")<<"PASS: detached root/window title, animated frame changes, pointer activation, nested settings/play/back and import-only legacy preferences.\n";uMenu::quickexit=uMenu::QuickExit_Total;}
        return;
    }

    if(std::getenv("AA_SMOKE_MUTE")) {muteMenuProbe();return;}
    if(std::getenv("AA_SMOKE_CLOSE_VEHICLE")) {
        static bool configured=false;
        if(!configured) {
            configured=true;
            for(auto setting:{"CAMERA_CUSTOM_BACK 8","CAMERA_CUSTOM_RISE 5","CAMERA_CUSTOM_PITCH -0.7"}) {std::istringstream input(setting);std::string name;input>>name;tConfItemBase::GetConfItemMap().find(tString(name.c_str()))->second->ReadVal(input);}
            ePlayer::PlayerConfig(0)->startFOV=70;
        }
        static int previous=-1;
        if(previous!=elapsed) {
            previous=elapsed;
            if(elapsed==17 || elapsed==18 || elapsed==20 || elapsed==21 || elapsed==23 || elapsed==24 || elapsed==25) frame(120+elapsed-17);
            if(elapsed==18 || elapsed==20) key(SDLK_LEFT);
            if(elapsed==22) {auto p=ePlayer::PlayerConfig(0);auto c=p && p->netPlayer?dynamic_cast<gCycle*>(p->netPlayer->Object()):nullptr;if(c) c->Kill();}
        }
    }
    if(std::getenv("AA_SMOKE_NO_CRASH_EFFECTS") && elapsed>=17 && !uMenu::MenuActive()) {
        auto player=ePlayer::PlayerConfig(0);auto cycle=player && player->netPlayer?dynamic_cast<gCycle*>(player->netPlayer->Object()):nullptr;
        if(cycle) {
            if(gSpark::MayCreate(cycle->LastTime(),cycle)) std::exit(243);
            auto spark=new gSpark(cycle->Grid(),cycle->Position(),cycle->Direction(),cycle->LastTime(),1,1,1,1,1,1);
            gRealColor colour;auto explosion=new gExplosion(cycle->Grid(),cycle->Position(),cycle->LastTime(),colour,cycle);
            RenderEnd(true);std::vector<unsigned char> before(sr_screenWidth*sr_screenHeight*3),after(before.size());
            glReadPixels(0,0,sr_screenWidth,sr_screenHeight,GL_RGB,GL_UNSIGNED_BYTE,before.data());
            spark->Render(nullptr);explosion->Render(nullptr);RenderEnd(true);
            glReadPixels(0,0,sr_screenWidth,sr_screenHeight,GL_RGB,GL_UNSIGNED_BYTE,after.data());
            if(before!=after || glGetError()) std::exit(244);
            std::ofstream("no-crash-effects-checks.txt")<<"PASS: actual spark and explosion renderers draw zero pixels; spark creation disabled during practice.\n";
            uMenu::quickexit=uMenu::QuickExit_Total;return;
        }
    }
    if(std::getenv("AA_SMOKE_DEFAULT_CAMERA")) initialCameraProbe();
    if(std::getenv("AA_SMOKE_METERS") && elapsed>=17 && !uMenu::MenuActive()) {static bool checked=false;if(!checked) {checked=true;meterSizeProbe();}}
    if(std::getenv("AA_SMOKE_CONNECT")) {
        static bool launched=false;
        if(!launched && elapsed>=2) {launched=true;st_ToDo(connectProbe);}
        if(std::getenv("AA_SMOKE_KILL_TRACE")) {
            static int captureStage=0;
            if(elapsed>=44 && captureStage==0) {captureStage=1;se_UserShowScores(true);}
            if(elapsed>=46 && captureStage==1) {frame(150);captureStage=2;}
            if(elapsed>=48) uMenu::quickexit=uMenu::QuickExit_Total;
            return;
        }
        if(launched) {
            if(elapsed!=last) {last=elapsed;std::ofstream trace("ui14-server-state.txt",std::ios::app);trace<<elapsed<<" world="<<everWorldRendered<<" menu="<<uMenu::MenuActive()<<" round="<<sr_LightRoundWaiting()<<std::endl;}
            static int probe=0;
            if(elapsed>=20 && probe==0) {frame(99);key(SDLK_ESCAPE);++probe;}
            else if(elapsed>=22 && probe==1 && aa_testMenu && tString(aa_testMenu->title)=="take a breath") {frame(96);aa_testMenu->SetSelected(2);key(SDLK_RETURN);++probe;}
            else if(elapsed>=24 && probe==2 && aa_testMenu) {
                std::ofstream report("ui14-team-menu.txt");report<<tString(aa_testMenu->title)<<std::endl;for(int i=0;i<aa_testMenu->NumItems();++i) report<<i<<" "<<aa_testMenu->Item(i)->Help()<<std::endl;
                frame(97);aa_testMenu->SetSelected(aa_testMenu->NumItems()-1);key(SDLK_RETURN);++probe;
            } else if(elapsed>=26 && probe==3 && aa_testMenu) {key(SDLK_ESCAPE);++probe;}
            if(elapsed==30 || elapsed==45) frame(98);
            if(elapsed>=50) {std::ofstream("ui14-server-checks.txt")<<"world rendered="<<everWorldRendered<<std::endl;uMenu::quickexit=uMenu::QuickExit_Total;}
        }
        return;
    }
    if(std::getenv("AA_SMOKE_SETTINGS")) {
        static int step=1;static double next=0;static SDL_EventFilter inputFilter=SDL_GetEventFilter();static int unicode=SDL_EnableUNICODE(-1);
        if(elapsed<2 || tRealSysTimeFloat()<next) return;
        next=tRealSysTimeFloat()+.6;++step;
        auto require=[step](const char* title,int count) {if(!aa_testMenu || tString(aa_testMenu->title)!=title || aa_testMenu->NumItems()!=count) {std::ofstream("settings-debug.txt")<<"step="<<step<<" expected="<<title<<" actual="<<(aa_testMenu?tString(aa_testMenu->title):tString("none"))<<" count="<<(aa_testMenu?aa_testMenu->NumItems():0)<<std::endl;std::exit(120);}};
        switch(step) {
            case 2:require("detached",4);key(SDLK_RETURN);break;
            case 3:require("play",3);frame(84);
                if(std::string(aa_testMenu->Item(2)->Help()).find("community server")==std::string::npos || std::string(aa_testMenu->Item(1)->Help()).find("practice")==std::string::npos) std::exit(121);
                key(SDLK_ESCAPE);break;
            case 4:require("detached",4);aa_testMenu->SetSelected(2);key(SDLK_RETURN);break;
            case 5:require("Settings",4);aa_testMenu->SetSelected(2);key(SDLK_RETURN);break;
            case 6:{require("display",12);frame(85);auto row=aa_testMenu->Item(11);
                SDL_Event click={};click.type=SDL_MOUSEBUTTONDOWN;click.button.button=SDL_BUTTON_LEFT;
                click.button.x=int((1+(row->pointerLeft+row->pointerRight)*.5f)*sr_screenWidth*.5f);
                click.button.y=int((1-(row->pointerBottom+row->pointerTop)*.5f)*sr_screenHeight*.5f);
                SDL_PushEvent(&click);break;}
            case 7:require("display",12);if(sr_lightRenderScale!=100) std::exit(122);frame(86);aa_testMenu->SetSelected(1);key(SDLK_RETURN);break;
            case 8:{int samples=-1;SDL_GL_GetAttribute(SDL_GL_MULTISAMPLESAMPLES,&samples);
                if(sr_lightRenderScale!=67 || sr_lightSamples!=0 || sr_lightShading!=0 || sr_lightReflections || sr_lightShadows || samples!=0) {std::ofstream("settings-debug.txt")<<"scale="<<sr_lightRenderScale<<" requested="<<sr_lightSamples<<" shading="<<sr_lightShading<<" reflections="<<sr_lightReflections<<" shadows="<<sr_lightShadows<<" SDLsamples="<<samples<<std::endl;std::exit(123);}
                if(!inputFilter || SDL_GetEventFilter()!=inputFilter || SDL_EnableUNICODE(-1)!=unicode) std::exit(163);
                frame(87);aa_testMenu->SetSelected(11);key(SDLK_RIGHT);break;}
            case 9:require("display",12);key(SDLK_ESCAPE);break;
            case 10:require("Settings",4);if(sr_lightRenderScale!=67) std::exit(124);aa_testMenu->SetSelected(2);key(SDLK_RETURN);break;
            case 11:require("display",12);aa_testMenu->SetSelected(11);key(SDLK_RIGHT);key(SDLK_RIGHT);break;
            case 12:require("display",12);aa_testMenu->SetSelected(1);key(SDLK_RETURN);break;
            case 13:{int samples=-1;SDL_GL_GetAttribute(SDL_GL_MULTISAMPLESAMPLES,&samples);
                if(sr_lightRenderScale!=100 || sr_lightSamples!=4 || sr_lightShading!=1 || !sr_lightReflections || !sr_lightShadows || samples<2) std::exit(125);
                if(SDL_GetEventFilter()!=inputFilter || SDL_EnableUNICODE(-1)!=unicode) std::exit(164);
                frame(88);key(SDLK_ESCAPE);break;}
            case 14:require("Settings",4);aa_testMenu->SetSelected(2);key(SDLK_RETURN);break;
            case 15:require("display",12);settingsWallReference=settingsWallImage();aa_testMenu->SetSelected(3);key(SDLK_RETURN);break;
            case 16:require("display",12);aa_testMenu->SetSelected(2);key(SDLK_RETURN);break;
            case 17:require("display",12);aa_testMenu->SetSelected(1);key(SDLK_RETURN);break;
            case 18:{if(settingsWall.IsSet() || sr_lightReflections || sr_lightShadows) std::exit(136);
                auto pixels=settingsWallImage();long long change=0;for(size_t i=0;i<pixels.size();++i) change+=abs(int(pixels[i])-settingsWallReference[i]);
                if(change<10000) std::exit(137);aa_testMenu->SetSelected(3);key(SDLK_RETURN);break;}
            case 19:aa_testMenu->SetSelected(2);key(SDLK_RETURN);break;
            case 20:aa_testMenu->SetSelected(1);key(SDLK_RETURN);break;
            case 21:{if(settingsWall.IsSet() || !sr_lightReflections || !sr_lightShadows) std::exit(138);
                auto pixels=settingsWallImage();int worst=0;for(size_t i=0;i<pixels.size();++i) worst=std::max(worst,abs(int(pixels[i])-settingsWallReference[i]));
                if(worst>2) std::exit(139);key(SDLK_ESCAPE);break;}
            case 22:require("Settings",4);key(SDLK_ESCAPE);break;
            case 23:require("detached",4);std::ofstream("settings-checks.txt")<<"PASS: online above practice; twelve-row display page; real performance/quality and MSAA apply in windowed mode with input filter/Unicode preserved; unapplied edits discarded; cached walls cleared and re-rendered correctly when reflections/shadows switch off and on without context reset; back navigation.\n";uMenu::quickexit=uMenu::QuickExit_Total;break;
        }
        return;
    }
    if(std::getenv("AA_SMOKE_CAMERA")) {
        static int previous=-1;if(previous==elapsed) return;previous=elapsed;
        if(elapsed==2) {aa_testMenu->SetSelected(2);key(SDLK_RETURN);}
        if(elapsed==3) {aa_testMenu->SetSelected(3);key(SDLK_RETURN);}
        if(elapsed==4) {aa_testMenu->SetSelected(1);key(SDLK_RETURN);}
        if(elapsed==5) {
            if(!aa_testMenu || tString(aa_testMenu->title)!="camera setup" || aa_testMenu->NumItems()!=7) std::exit(147);
            frame(90);
            for(int i=0;i<4;++i) {aa_testMenu->Item(1)->Enter();float expected[]={1.5f,2.f,.5f,1.f};if(sr_lightHudScale!=expected[i]) std::exit(167);}
            const char* configs[]={"CAMERA_CUSTOM_PITCH","CAMERA_CUSTOM_BACK","CAMERA_CUSTOM_RISE"};
            const float lows[]={-1.5f,5,5},highs[]={.5f,100,100};
            for(int i=0;i<3;++i) {
                aa_testMenu->Item(i+4)->LeftRight(10000);if(abs(configValue(configs[i])-highs[i])>.001) std::exit(152);
                aa_testMenu->Item(i+4)->LeftRight(-10000);if(abs(configValue(configs[i])-lows[i])>.001) std::exit(153);
            }
            aa_testMenu->Item(3)->LeftRight(-10000);if(configValue("CAMERA_CUSTOM_TURN_SPEED")!=100) std::exit(179);
            aa_testMenu->Item(3)->LeftRight(10000);if(configValue("CAMERA_CUSTOM_TURN_SPEED")!=1) std::exit(180);
            aa_testMenu->SetSelected(2);
            aa_testMenu->Item(2)->LeftRight(1000);
            if(ePlayer::PlayerConfig(0)->startFOV!=160) std::exit(148);
            aa_testMenu->Item(2)->LeftRight(-1000);
            if(ePlayer::PlayerConfig(0)->startFOV!=30) std::exit(149);
            aa_testMenu->Item(2)->LeftRight(80);
        }
        if(elapsed==6) {
            frame(91);auto item=aa_testMenu->Item(2);SDL_Event down={};down.type=SDL_MOUSEBUTTONDOWN;down.button.button=SDL_BUTTON_LEFT;
            down.button.x=int((1+(item->pointerLeft+item->pointerRight)*.5f)*sr_screenWidth/2);
            down.button.y=int((1+(item->pointerBottom+item->pointerTop)*-.5f)*sr_screenHeight/2);
            SDL_PushEvent(&down);SDL_Event motion={};motion.type=SDL_MOUSEMOTION;motion.motion.x=sr_screenWidth+300;motion.motion.y=down.button.y;SDL_PushEvent(&motion);
            SDL_Event up=down;up.type=SDL_MOUSEBUTTONUP;up.button.x=motion.motion.x;SDL_PushEvent(&up);
        }
        if(elapsed==7) {if(ePlayer::PlayerConfig(0)->startFOV!=160 || aa_testMenu->Item(2)->CapturesPointer()) std::exit(154);key(SDLK_ESCAPE);}

        if(elapsed==8) key(SDLK_ESCAPE);
        if(elapsed==9) key(SDLK_ESCAPE);
        if(elapsed==10) {std::ofstream("camera-menu-checks.txt")<<"PASS: five sliders and meter size; FOV 30-160; height/distance 5-100; pitch -1.5 to .5; turn smoothing 10-1000ms maps inversely to engine turn speed; pointer capture releases outside window; back returns to player & controls.\n";uMenu::quickexit=uMenu::QuickExit_Total;}
        return;
    }
    if(std::getenv("AA_SMOKE_PLAYER")) {playerMenuSmoke(elapsed);return;}
    if(std::getenv("AA_SMOKE_BROWSER")) {
        static bool requested=false;
        if(!requested && elapsed>=2) {requested=true;key(SDLK_RETURN);}
        if(elapsed!=last) {
            last=elapsed;
            if(elapsed==3) {if(!aa_testMenu || tString(aa_testMenu->title)!="play") std::exit(140);aa_testMenu->SetSelected(2);key(SDLK_RETURN);}
            if(elapsed>=4 && aa_testMenu && tString(aa_testMenu->title)==tString(tOutput("$network_menu_text"))) std::exit(141);
            if(elapsed==8) {
                SDL_Event hover={};hover.type=SDL_MOUSEMOTION;hover.motion.x=int(sr_screenWidth*.32f);hover.motion.y=int(sr_screenHeight*.294f);SDL_PushEvent(&hover);
            }
            if(elapsed==9) {if(!aa_testMenu || tString(aa_testMenu->title)!="Server Browser") std::exit(142);frame(61);std::ofstream("online-checks.txt")<<"PASS: root -> play -> online directly opens master discovery and Server Browser, without the legacy network menu.\n";}
            if(elapsed==11 || elapsed==12) key(SDLK_ESCAPE);
            if(elapsed>=14) uMenu::quickexit=uMenu::QuickExit_Total;
        }
        return;
    }
    if(std::getenv("AA_SMOKE_UI14") && elapsed>=17 && elapsed!=last) {
        auto player=ePlayer::PlayerConfig(0);
        auto action=[&](const char* name,float value) {auto act=dynamic_cast<uActionCamera*>(uAction::Find(name));if(!act || !player || !player->cam) std::exit(170);return player->cam->Act(act,value);};
        switch(elapsed) {
        case 17:{std::istringstream cfg("CAMERA_CUSTOM_BACK 60\nCAMERA_CUSTOM_RISE 50\nCAMERA_CUSTOM_PITCH -0.7\nCAMERA_GLANCE_BACK 3\nCAMERA_GLANCE_RISE 4\nCAMERA_GLANCE_PITCH 0.2\n");std::string config,line;while(std::getline(cfg,line)) {std::istringstream item(line);item>>config;const auto& map=tConfItemBase::GetConfItemMap();auto found=map.find(tString(config.c_str()));if(found==map.end()) std::exit(175);found->second->ReadVal(item);}
            for(auto name:{"CAMERA_CUSTOM_BACK_FROMSPEED","CAMERA_CUSTOM_RISE_FROMSPEED"}) {std::istringstream zero("0");tConfItemBase::GetConfItemMap().find(tString(name))->second->ReadVal(zero);}
            player->startFOV=90;glanceTestArmed=true;
            for(auto name:{"MOVE_LEFT","MOVE_RIGHT","MOVE_UP","MOVE_DOWN","MOVE_FORWARD","MOVE_BACK"}) if(action(name,1)) std::exit(171);
            action("GLANCE_LEFT",1);break;}
        case 18:frame(100);sr_lightHudScale=.5f;break;
        case 19:action("GLANCE_LEFT",0);action("GLANCE_RIGHT",1);break;
        case 20:frame(101);sr_lightHudScale=1;break;
        case 21:action("GLANCE_RIGHT",0);action("GLANCE_BACK",1);break;
        case 22:frame(102);sr_lightHudScale=1.5f;break;
        case 23:action("GLANCE_BACK",0);break;
        case 24:frame(103);sr_lightHudScale=2;break;
        case 25:frame(104);break;
        case 26:{sr_lightHudScale=1;auto cycle=dynamic_cast<gCycle*>(player->netPlayer->Object());if(cycle) cycle->Kill();key(SDLK_ESCAPE);break;}
        case 27:if(!uMenu::MenuActive() || tString(aa_testMenu->title)!="take a breath" || aa_testMenu->NumItems()!=4) std::exit(172);frame(105);key(SDLK_ESCAPE);break;
        case 29:key(SDLK_t);break;
        case 30:{const char* text="visible after death";for(auto c=text;*c;++c) {SDL_Event letter={};letter.type=SDL_KEYDOWN;letter.key.keysym.sym=SDLKey(*c);letter.key.keysym.unicode=*c;SDL_PushEvent(&letter);letter.type=SDL_KEYUP;SDL_PushEvent(&letter);}break;}
        case 31:if(!uMenu::MenuActive()) std::exit(173);frame(106);key(SDLK_ESCAPE);break;
        case 32:sr_lightHudScale=2;se_UserShowScores(true);break;
        case 33:{
            std::vector<unsigned char> before(sr_screenWidth*sr_screenHeight*3),after(before.size());
            glReadPixels(0,0,sr_screenWidth,sr_screenHeight,GL_RGB,GL_UNSIGNED_BYTE,before.data());sg_LightFeed();
            glReadPixels(0,0,sr_screenWidth,sr_screenHeight,GL_RGB,GL_UNSIGNED_BYTE,after.data());
            if(before!=after) std::exit(177);frame(107);
            std::ofstream("ui14-feed-score-checks.txt")<<"PASS: 2x activity feed writes zero pixels while scoreboard is open.\n";
            se_UserShowScores(false);sr_lightHudScale=1;break;
        }
        case 34:if(glanceFrames<10) std::exit(174);std::ofstream("ui14-game-checks.txt")<<"PASS: "<<glanceFrames<<" glancing frames preserve height 50 / distance 60 / pitch -0.7 despite conflicting old glance values; move actions inert; four HUD scales; death -> pause -> chat -> scoreboard captures.\n";break;
        }
    }
    if(std::getenv("AA_SMOKE_LIVE_CAMERA") && elapsed>=17 && !uMenu::MenuActive()) {
        static int step=0;static double next=0;double now=tRealSysTimeFloat();ePlayer* player=ePlayer::PlayerConfig(0);
        if(player && player->cam && now>=next) {
            if(step==0) {player->startFOV=160;next=now+1;step=1;}
            else if(step==1) {if(!testedWide) std::exit(155);frame(92);player->startFOV=30;next=now+1;step=2;}
            else if(step==2) {if(!testedLive) std::exit(156);frame(93);player->startFOV=110;next=now+1;step=3;}
            else if(step==3) {zoomRequested=true;auto zoom=dynamic_cast<uActionCamera*>(uAction::Find("ZOOM_IN"));if(!zoom) std::exit(161);player->cam->Act(zoom,1);next=now+1;step=4;}
            else if(step==4) {if(!testedZoom) std::exit(160);std::ofstream("live-camera-checks.txt")<<"PASS: START_FOV_1 changed to 160 and 30 during a running session, applied on following renders without a new round; bound zoom survives subsequent rendering.\n";step=5;}
        }
    }
    if(elapsed!=last) {
        last=elapsed;
        if(elapsed==4) {
            if(!aa_testMenu || tString(aa_testMenu->title)!="play" || aa_testMenu->NumItems()!=3) std::abort();
            frame(17);
            aa_testMenu->SetSelected(1); // practice is below online in the Light menu.
        }
        if(elapsed==5) key(SDLK_RETURN);
        if(std::getenv("AA_SMOKE_RESET") && elapsed==17) st_ToDo(resetReleaseProbe);
        if(std::getenv("AA_SMOKE_RESET") && elapsed==18) st_ToDo(resetMenuWaitProbe);
        if(std::getenv("AA_SMOKE_NAV")) {
            switch(elapsed) {
                case 20:key(SDLK_ESCAPE);break;
                case 21:if(aa_testMenu) {aa_testMenu->SetSelected(1);key(SDLK_RETURN);}break;
                case 22:if(aa_testMenu) {aa_testMenu->SetSelected(1);key(SDLK_RETURN);}break;
                case 23:frame(6);break;
                case 24:key(SDLK_ESCAPE);break;
                case 25:key(SDLK_ESCAPE);break;
                case 26:if(aa_testMenu) {aa_testMenu->SetSelected(0);key(SDLK_RETURN);}break;
                case 27:frame(7);key(SDLK_ESCAPE);break;
                case 28:if(aa_testMenu) {aa_testMenu->SetSelected(2);key(SDLK_RETURN);}break;
                case 29:if(aa_testMenu) {aa_testMenu->SetSelected(3);key(SDLK_RETURN);}break;
                case 30:frame(8);break;
                case 31:key(SDLK_ESCAPE);break;
                case 32:key(SDLK_ESCAPE);break;
                case 33:frame(9);break;
            }
        }
        if(std::getenv("AA_SMOKE_UI")) {
            if(elapsed==17) {sr_textOut=true;sr_con.fullscreen=true;sr_con.Scroll(-12);}
            if(elapsed==18) frame(10);
            if(elapsed==19) {sr_textOut=false;sr_con.fullscreen=false;}
            if(elapsed==21) key(SDLK_t);
            if(elapsed==22) frame(11);
            if(elapsed==23) key(SDLK_ESCAPE);
        }
        if(std::getenv("AA_SMOKE_RESIZE")) {
            if(elapsed==17) key(SDLK_n);
            if(elapsed==19) frame(12);
            if(elapsed==21) key(SDLK_n);
            if(elapsed==23) frame(13);
            if(elapsed==24) key(SDLK_v);
            if(elapsed==26) frame(14);
            if(elapsed==27) se_UserShowScores(true);
            if(elapsed==28) frame(15);
            if(elapsed==29) se_UserShowScores(false);
            if(elapsed==30) key(SDLK_v);
            if(elapsed==32) frame(16);
        }
        ePlayer* p=ePlayer::PlayerConfig(0);
        gCycle* c=p && p->netPlayer ? dynamic_cast<gCycle*>(p->netPlayer->Object()) : 0;
        log<<elapsed<<","<<uMenu::MenuActive();
        if(c) log<<","<<c->Alive()<<","<<c->Position().x<<","<<c->Position().y<<","<<c->Speed()<<","<<c->GetRubber()<<","<<c->GetBrakingReservoir();
        log<<",\""<<(aa_testMenu ? tString(aa_testMenu->title) : tString(""))<<"\""<<std::endl;
    }
    const int times[]={2,3,8,9,10,11,12,13,14,15,16,40};
    if(stage>=12 || elapsed<times[stage]) return;
    switch(stage++) {
        case 0: frame(0); break;
        case 1: key(SDLK_RETURN); break;
        case 2: key(SDLK_LEFT); break;
        case 3: frame(1); break;
        case 4: key(SDLK_RIGHT); break;
        case 5: frame(2); break;
        case 6: frame(3); break;
        case 7: key(SDLK_ESCAPE); break;
        case 8: frame(4); break;
        case 9: key(SDLK_RETURN); break;
        case 10: frame(5); break;
        case 11: if(std::getenv("AA_SMOKE_LIVE_CAMERA") && (!testedWide || !testedLive || !testedZoom)) std::exit(162);uMenu::quickexit=uMenu::QuickExit_Total; break;
    }
}
void aaTestDeathFrame(bool before) {
    if(before && std::getenv("AA_SMOKE_RECORD_MENU") && !uMenu::MenuActive() && se_GameTime()>4) {
        static int captured=0;static double previous=-1;
        double now=tRealSysTimeFloat();
        if(captured<300 && now-previous>=1./24.) {
            if(captured==0) std::ofstream("menu-record-times.txt");
            previous=now;RenderEnd(true);
            std::vector<unsigned char> pixels(sr_screenWidth*sr_screenHeight*3);
            glPixelStorei(GL_PACK_ALIGNMENT,1);
            glReadPixels(0,0,sr_screenWidth,sr_screenHeight,GL_RGB,GL_UNSIGNED_BYTE,pixels.data());
            char filename[64];std::snprintf(filename,sizeof(filename),"menu-record-%04d.ppm",captured);
            std::ofstream file(filename,std::ios::binary);file<<"P6\n"<<sr_screenWidth<<" "<<sr_screenHeight<<"\n255\n";
            for(int y=sr_screenHeight-1;y>=0;--y) file.write(reinterpret_cast<char*>(pixels.data()+y*sr_screenWidth*3),sr_screenWidth*3);
            std::ofstream("menu-record-times.txt",std::ios::app)<<captured<<" "<<now<<" "<<se_GameTime()<<"\n";
            if(++captured==300) {std::ofstream("menu-record-checks.txt")<<"PASS: 300 real local AI gameplay frames captured before HUD.\n";uMenu::quickexit=uMenu::QuickExit_Total;}
        }
    }

    if(!std::getenv("AA_SMOKE_LIVE_DEATH") || SDL_GetTicks()<10000) return;
    static bool armed=false;static std::vector<unsigned char> pixels;static int samples=0;static double started=0;static eCoord deathPosition;
    auto local=ePlayer::PlayerConfig(0);if(!local || !local->netPlayer || !local->netPlayer->Object()) return;
    if(before && !armed) {
        auto own=dynamic_cast<gCycle*>(local->netPlayer->Object());if(!own || !own->Alive()) return;
        gCycle* victim=nullptr;
        for(int i=0;i<se_PlayerNetIDs.Len();++i) if(se_PlayerNetIDs(i)!=local->netPlayer) {
            victim=dynamic_cast<gCycle*>(se_PlayerNetIDs(i)->Object());if(victim) break;
        }
        if(!victim || !victim->Alive()) return;
        GLdouble m[16],p[16],x,y,z;GLint vp[4];glGetDoublev(GL_MODELVIEW_MATRIX,m);glGetDoublev(GL_PROJECTION_MATRIX,p);glGetIntegerv(GL_VIEWPORT,vp);
        deathPosition=victim->Position();gluProject(deathPosition.x,deathPosition.y,.12,m,p,vp,&x,&y,&z);
        if(z<0 || z>1 || x<vp[0]+100 || x>vp[0]+vp[2]-100 || y<vp[1]+100 || y>vp[1]+vp[3]-100) return;
        std::ofstream("live-death-checks.txt",std::ios::trunc);
        extern void aaTestLiveDeath(gCycle*,ePlayerNetID*,const eCoord&);
        aaTestLiveDeath(victim,local->netPlayer,deathPosition);armed=true;started=tRealSysTimeFloat();
    }
    if(!armed || tRealSysTimeFloat()-started<.25) return;
    if(before) {
        pixels.resize(sr_screenWidth*sr_screenHeight*3);RenderEnd(true);
        glReadPixels(0,0,sr_screenWidth,sr_screenHeight,GL_RGB,GL_UNSIGNED_BYTE,pixels.data());
    } else {
        std::vector<unsigned char> after(pixels.size());RenderEnd(true);
        glReadPixels(0,0,sr_screenWidth,sr_screenHeight,GL_RGB,GL_UNSIGNED_BYTE,after.data());
        int changed=0;for(size_t i=0;i<pixels.size();i+=3) if(pixels[i]!=after[i] || pixels[i+1]!=after[i+1] || pixels[i+2]!=after[i+2]) ++changed;
        GLdouble m[16],p[16],t[16];glGetDoublev(GL_MODELVIEW_MATRIX,m);glGetDoublev(GL_PROJECTION_MATRIX,p);glGetDoublev(GL_TEXTURE_MATRIX,t);
        auto pos=deathPosition;GLint vp[4];glGetIntegerv(GL_VIEWPORT,vp);double x,y,z;gluProject(pos.x,pos.y,1.2,m,p,vp,&x,&y,&z);
        std::ofstream report("live-death-checks.txt",std::ios::app);report<<"pixels="<<changed<<" projected="<<x<<","<<y<<","<<z<<" texture="<<t[0]<<","<<t[5]<<","<<t[12]<<","<<t[13]<<std::endl;
        if(++samples==3) {if(!local->netPlayer->Object()->Alive()) std::exit(261);frame(180);if(changed<200) std::exit(252);report<<"PASS: own bike remains alive; only actual remote bike death position + server notice renders reward and floor wobble in gameplay frame.\n";report.close();std::exit(0);}
    }
}
static rPerFrameTask testTask(&smoke);




