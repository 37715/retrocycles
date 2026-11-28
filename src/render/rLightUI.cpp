// Native presentation only. GPL-2.0-or-later.
#if defined(AA_LIGHT_EDITION) && !defined(DEDICATED)
#define NOMINMAX
#include <windows.h>
#include <vector>
#include <algorithm>
#include "rLightUI.h"
#include "rLightTheme.h"
#include "rSysdep.h"
#include "rSDL.h"
#include "tSysTime.h"
#include "uMenu.h"
#include <GL/glext.h>
#include <cmath>
#include <cstdio>
#include <string>
#include <iostream>
#include <fstream>
#include <cstring>
#include <SDL_image.h>
#include "tDirectories.h"

namespace {

// Reject foreign formats and oversized JPEG dimensions before the decoder can
// allocate an image. The encoder emits 8-bit, three-component baseline JPEG.
static bool menuJPEG(const unsigned char* p,size_t size,unsigned width,unsigned height) {
    if(size<4 || p[0]!=0xff || p[1]!=0xd8) return false;
    bool frame=false;size_t at=2;
    while(at<size) {
        if(p[at++]!=0xff) return false;
        while(at<size && p[at]==0xff) ++at;
        if(at>=size) return false;
        unsigned marker=p[at++];
        if(marker==0 || marker==0xd8 || marker==0xd9 || (marker>=0xd0 && marker<=0xd7)) return false;
        if(at+2>size) return false;
        size_t length=(unsigned(p[at])<<8)|p[at+1];
        if(length<2 || length>size-at) return false;
        const bool sof=(marker>=0xc0 && marker<=0xcf && marker!=0xc4 && marker!=0xc8 && marker!=0xcc);
        if(sof) {
            if(frame || marker!=0xc0 || length!=17 || p[at+2]!=8 || p[at+7]!=3) return false;
            if(((unsigned(p[at+3])<<8)|p[at+4])!=height || ((unsigned(p[at+5])<<8)|p[at+6])!=width) return false;
            frame=true;
        }
        if(marker==0xda) return frame;
        at+=length;
    }
    return false;
}

// A short recording of the native arena. Only two decoded frames live on the
// GPU; there is no match, audio mixer voice or network connection behind menus.
struct MenuMovie {
    struct Frame {size_t offset;unsigned length;};
    std::vector<unsigned char> data;
    std::vector<Frame> frames;
    GLuint textures[2]={0,0};int loaded[2]={-1,-1};
    unsigned width=0,height=0,fps=0;
    bool attempted=false,failed=false;
    double started=-1;
    unsigned read32(size_t at) const {
        return unsigned(data[at])|(unsigned(data[at+1])<<8)|(unsigned(data[at+2])<<16)|(unsigned(data[at+3])<<24);
    }
    void releaseTextures() {
        for(int i=0;i<2;++i) {if(textures[i]) glDeleteTextures(1,&textures[i]);textures[i]=0;loaded[i]=-1;}
    }
    bool load() {
        if(attempted) return !frames.empty() && !failed;
        attempted=true;
        std::ifstream in(tDirectories::Data().GetReadPath("textures/menu-loop.dclip"),std::ios::binary|std::ios::ate);
        if(!in) return false;
        auto size=in.tellg();if(size<24 || size>64*1024*1024) return false;
        data.resize(size_t(size));in.seekg(0);in.read(reinterpret_cast<char*>(data.data()),size);
        if(!in || std::memcmp(data.data(),"DTCLIP1",8)!=0) {data.clear();return false;}
        unsigned count=read32(8);fps=read32(12);width=read32(16);height=read32(20);
        if(count<48 || count>1200 || fps<12 || fps>30 || width<64 || width>1920 || height<64 || height>1080) {data.clear();return false;}
        size_t at=24;
        for(unsigned i=0;i<count;++i) {
            if(at+4>data.size()) {frames.clear();data.clear();return false;}
            unsigned length=read32(at);at+=4;
            if(length<4 || length>2*1024*1024 || length>data.size()-at) {frames.clear();data.clear();return false;}
            frames.push_back({at,length});at+=length;
        }
        if(at!=data.size() || count<=fps*3) {frames.clear();data.clear();return false;}
        std::cerr<<"detached menu recording: "<<width<<"x"<<height<<", "<<fps<<" fps, "<<count<<" frames\n";
        return true;
    }
    bool upload(int slot,int index) {
        if(loaded[slot]==index) return true;
        const auto& frame=frames[index];
        if(!menuJPEG(data.data()+frame.offset,frame.length,width,height)) {failed=true;return false;}
        SDL_RWops* rw=SDL_RWFromMem(data.data()+frame.offset,int(frame.length));
        if(!rw) {failed=true;return false;}
        SDL_Surface* decoded=IMG_LoadJPG_RW(rw);SDL_RWclose(rw);
        if(!decoded || decoded->w!=int(width) || decoded->h!=int(height)) {if(decoded) SDL_FreeSurface(decoded);failed=true;return false;}
        SDL_Surface* format=SDL_CreateRGBSurface(SDL_SWSURFACE,1,1,32,0xff,0xff00,0xff0000,0xff000000);
        SDL_Surface* pixels=format?SDL_ConvertSurface(decoded,format->format,SDL_SWSURFACE):nullptr;
        if(format) SDL_FreeSurface(format);SDL_FreeSurface(decoded);
        if(!pixels || pixels->pitch!=int(width*4)) {if(pixels) SDL_FreeSurface(pixels);failed=true;return false;}
        glPushClientAttrib(GL_CLIENT_PIXEL_STORE_BIT);
        glPixelStorei(GL_UNPACK_ALIGNMENT,4);glPixelStorei(GL_UNPACK_ROW_LENGTH,0);
        glPixelStorei(GL_UNPACK_SKIP_ROWS,0);glPixelStorei(GL_UNPACK_SKIP_PIXELS,0);
        if(!textures[slot]) {
            glGenTextures(1,&textures[slot]);glBindTexture(GL_TEXTURE_2D,textures[slot]);
            glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
            glTexImage2D(GL_TEXTURE_2D,0,GL_RGB8,width,height,0,GL_RGBA,GL_UNSIGNED_BYTE,pixels->pixels);
        } else {
            glBindTexture(GL_TEXTURE_2D,textures[slot]);glTexSubImage2D(GL_TEXTURE_2D,0,0,0,width,height,GL_RGBA,GL_UNSIGNED_BYTE,pixels->pixels);
        }
        glPopClientAttrib();SDL_FreeSurface(pixels);loaded[slot]=index;return true;
    }
    void draw(int slot,float alpha) {
        const float screen=float(sr_screenWidth)/sr_screenHeight,source=float(width)/height;
        const float u=screen<source?(1-screen/source)*.5f:0,v=screen>source?(1-source/screen)*.5f:0;
        glEnable(GL_TEXTURE_2D);glBindTexture(GL_TEXTURE_2D,textures[slot]);
        glTexEnvi(GL_TEXTURE_ENV,GL_TEXTURE_ENV_MODE,GL_MODULATE);glColor4f(1,1,1,alpha);
        BeginQuads();glTexCoord2f(u,1-v);glVertex2f(-1,-1);glTexCoord2f(1-u,1-v);glVertex2f(1,-1);
        glTexCoord2f(1-u,v);glVertex2f(1,1);glTexCoord2f(u,v);glVertex2f(-1,1);RenderEnd(true);
        glDisable(GL_TEXTURE_2D);
    }
    bool render(double time) {
        if(!load()) return false;
        const double duration=double(frames.size())/fps,blend=1.25,period=duration-blend;
        // Start after the overlap, then blend the tail into the opening frames.
        const double t=std::fmod(std::max(0.,time),period)+blend;
        int a=std::min(int(frames.size())-1,int(t*fps));
        if(!upload(0,a)) return false;
        draw(0,1);
        if(t>=duration-blend) {
            double head=t-(duration-blend);
            if(!upload(1,std::min(int(frames.size())-1,int(head*fps)))) return false;
            float alpha=float(head/blend);draw(1,alpha*alpha*(3-2*alpha));
        }
        return true;
    }
};
MenuMovie menuMovie;

PFNGLCREATESHADERPROC createShader;
PFNGLSHADERSOURCEPROC shaderSource;
PFNGLCOMPILESHADERPROC compileShader;
PFNGLGETSHADERIVPROC getShaderiv;
PFNGLDELETESHADERPROC deleteShader;
PFNGLCREATEPROGRAMPROC createProgram;
PFNGLATTACHSHADERPROC attachShader;
PFNGLLINKPROGRAMPROC linkProgram;
PFNGLGETPROGRAMIVPROC getProgramiv;
PFNGLDELETEPROGRAMPROC deleteProgram;
PFNGLUSEPROGRAMPROC useProgram;
PFNGLGETUNIFORMLOCATIONPROC location;
PFNGLACTIVETEXTUREPROC activeTexture;
PFNGLUNIFORM1IPROC uniform1i;
PFNGLUNIFORM2FPROC uniform2f;
GLuint blurProgram=0,blurTexture=0,roundTexture=0;
int textureWidth=0,textureHeight=0,roundWidth=0,roundHeight=0;
bool canceled=false,needsTeam=false;
bool framePresented=false;
bool attempted=false,loading=false,roundActive=false,worldReady=false,seenWorld=false,starting=false;
int suspended=0;
float countdown=0;
double loadingStart=0,roundStart=0,lastTick=-1;
std::string loadingLabel;

void release() {
    menuMovie.releaseTextures();
    if(blurProgram && deleteProgram) deleteProgram(blurProgram);
    if(blurTexture) glDeleteTextures(1,&blurTexture);
    if(roundTexture) glDeleteTextures(1,&roundTexture);
    blurProgram=blurTexture=roundTexture=0;
    textureWidth=textureHeight=roundWidth=roundHeight=0;attempted=false;
}
rCallbackBeforeScreenModeChange beforeChange(&release);

void init() {
    if(attempted) return;attempted=true;
#define LOAD(name,glname) name=reinterpret_cast<decltype(name)>(SDL_GL_GetProcAddress(glname));if(!name) return;
    LOAD(createShader,"glCreateShader");LOAD(shaderSource,"glShaderSource");LOAD(compileShader,"glCompileShader");
    LOAD(getShaderiv,"glGetShaderiv");LOAD(deleteShader,"glDeleteShader");
    LOAD(createProgram,"glCreateProgram");LOAD(attachShader,"glAttachShader");LOAD(linkProgram,"glLinkProgram");
    LOAD(getProgramiv,"glGetProgramiv");LOAD(deleteProgram,"glDeleteProgram");LOAD(useProgram,"glUseProgram");
    LOAD(activeTexture,"glActiveTexture");LOAD(location,"glGetUniformLocation");LOAD(uniform1i,"glUniform1i");LOAD(uniform2f,"glUniform2f");
#undef LOAD
    const char* vertex="#version 120\nvarying vec2 uv;void main(){uv=gl_Vertex.xy*.5+.5;gl_Position=vec4(gl_Vertex.xy,0.,1.);}";
    const char* fragment=R"GLSL(#version 120
uniform sampler2D scene;
uniform vec2 stepSize;
varying vec2 uv;
void main(){
    vec3 c=texture2D(scene,uv).rgb*0.15007775;
    c+=(texture2D(scene,uv+stepSize*1.44874039).rgb+texture2D(scene,uv-stepSize*1.44874039).rgb)*0.25419860;
    c+=(texture2D(scene,uv+stepSize*3.38222621).rgb+texture2D(scene,uv-stepSize*3.38222621).rgb)*0.13103998;
    c+=(texture2D(scene,uv+stepSize*5.31985067).rgb+texture2D(scene,uv-stepSize*5.31985067).rgb)*0.03972254;
    gl_FragColor=vec4(c,1.);
})GLSL";
    GLuint vs=createShader(GL_VERTEX_SHADER),fs=createShader(GL_FRAGMENT_SHADER);
    shaderSource(vs,1,&vertex,0);compileShader(vs);
    shaderSource(fs,1,&fragment,0);compileShader(fs);
    GLint okV=0,okF=0;getShaderiv(vs,GL_COMPILE_STATUS,&okV);getShaderiv(fs,GL_COMPILE_STATUS,&okF);
    if(okV && okF) {
        blurProgram=createProgram();attachShader(blurProgram,vs);attachShader(blurProgram,fs);linkProgram(blurProgram);
        GLint linked=0;getProgramiv(blurProgram,GL_LINK_STATUS,&linked);
        if(!linked) {deleteProgram(blurProgram);blurProgram=0;}
    }
    deleteShader(vs);deleteShader(fs);
    std::cerr<<"detached menu blur: "<<(blurProgram?"ready":"translucent fallback")<<'\n';
}

struct State {
    GLint mode,program;
    State() {
        RenderEnd(true);init();
        glGetIntegerv(GL_MATRIX_MODE,&mode);program=0;
        if(useProgram) {glGetIntegerv(GL_CURRENT_PROGRAM,&program);useProgram(0);}
        glPushAttrib(GL_ALL_ATTRIB_BITS);
        if(activeTexture) activeTexture(GL_TEXTURE0);
        TexMatrix();glPushMatrix();
        ProjMatrix();glPushMatrix();ModelMatrix();glPushMatrix();
        sr_ResetRenderState(true);
        glDisable(GL_DEPTH_TEST);glDisable(GL_ALPHA_TEST);glDisable(GL_CULL_FACE);glDisable(GL_SCISSOR_TEST);
        glDisable(GL_FOG);glPolygonMode(GL_FRONT_AND_BACK,GL_FILL);
        glDepthMask(GL_FALSE);glEnable(GL_BLEND);glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
    }
    ~State() {
        RenderEnd(true);TexMatrix();glPopMatrix();ModelMatrix();glPopMatrix();ProjMatrix();glPopMatrix();
        if(mode==GL_TEXTURE) TexMatrix();else if(mode==GL_PROJECTION) ProjMatrix();else ModelMatrix();glPopAttrib();if(useProgram) useProgram(program);
    }
};
void texture(GLuint& id,int& w,int& h) {
    if(!id) glGenTextures(1,&id);
    glBindTexture(GL_TEXTURE_2D,id);
    if(w!=sr_screenWidth || h!=sr_screenHeight) {
        w=sr_screenWidth;h=sr_screenHeight;
        glTexImage2D(GL_TEXTURE_2D,0,GL_RGB8,w,h,0,GL_RGB,GL_UNSIGNED_BYTE,0);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
    }
}
void quad() {BeginQuads();glVertex2f(-1,-1);glVertex2f(1,-1);glVertex2f(1,1);glVertex2f(-1,1);RenderEnd(true);}
void blur(float amount,GLuint source=0) {
    if(!blurProgram || amount<=0) return;
    glDisable(GL_BLEND);glEnable(GL_TEXTURE_2D);
    texture(blurTexture,textureWidth,textureHeight);
    glReadBuffer(GL_BACK);
    if(!source) glCopyTexSubImage2D(GL_TEXTURE_2D,0,0,0,0,0,textureWidth,textureHeight);
    else glBindTexture(GL_TEXTURE_2D,source);
    useProgram(blurProgram);uniform1i(location(blurProgram,"scene"),0);
    // A six-pixel softening at 1080p, scaled with framebuffer density.
    float radius=amount*sr_screenHeight/1080.f;
    uniform2f(location(blurProgram,"stepSize"),radius/sr_screenWidth,0);quad();
    glBindTexture(GL_TEXTURE_2D,blurTexture);
    glCopyTexSubImage2D(GL_TEXTURE_2D,0,0,0,0,0,textureWidth,textureHeight);
    uniform2f(location(blurProgram,"stepSize"),0,radius/sr_screenHeight);quad();
    useProgram(0);glDisable(GL_TEXTURE_2D);glEnable(GL_BLEND);
}
void label(float x,float y,float height,const char* text,float alpha=1,bool secondary=false) {
    rTextField::SetDefaultColor(secondary?tColor(.40f,.45f,.51f,alpha):tColor(.135f,.145f,.165f,alpha));
    rTextField::SetBlendColor(tColor(1,1,1,1));
    DisplayText(x,y,height*.5f*rTextField::AspectWidthMultiplier(),height,text,-1);
    RenderEnd(true);
}
float smooth(float x) {x=std::max(0.f,std::min(1.f,x));return x*x*(3-2*x);}
void disc(float x,float y,float radius,float r,float g,float b,float alpha) {
    const float aspect=float(sr_screenHeight)/sr_screenWidth;
    glColor4f(r,g,b,alpha);BeginTriangleFan();glVertex2f(x,y);
    for(int i=0;i<=24;++i) {float a=i*6.2831853f/24;glVertex2f(x+std::cos(a)*radius*aspect,y+std::sin(a)*radius);}
    RenderEnd(true);
}
// Arc-length parameterization keeps the moving ends at a constant speed even
// as they pass each rounded corner (a superellipse angle causes speed spikes).
void circuitPoint(float phase,float radius,float& x,float& y) {
    float w=radius,h=radius,c=radius*.55f;
    float horizontal=2*(w-c),vertical=2*(h-c),arc=1.570796327f*c;
    float d=(phase-std::floor(phase))*(2*horizontal+2*vertical+4*arc);
    for(int side=0;side<4;++side) {
        float straight=side%2?vertical:horizontal;
        if(d<straight) {
            if(side==0) {x=-w+c+d;y=h;}
            else if(side==1) {x=w;y=h-c-d;}
            else if(side==2) {x=w-c-d;y=-h;}
            else {x=-w;y=-h+c+d;}
            return;
        }
        d-=straight;
        if(d<arc) {
            float a=(1-side)*1.570796327f-d/c;
            x=(side<2?w-c:-w+c)+c*std::cos(a);
            y=(side==0 || side==3?h-c:-h+c)+c*std::sin(a);
            return;
        }
        d-=arc;
    }
    x=-w+c;y=h;
}
// Rounded circuit segments: a continuous, quiet motion with no brightness pulse.
void trails(float cx,float cy,float scale,double time,float alpha) {
    const float colors[3][3]={{.48f,.55f,.83f},{.34f,.67f,.65f},{.88f,.62f,.57f}};
    const float aspect=float(sr_screenHeight)/sr_screenWidth;
    glDisable(GL_TEXTURE_2D);
    for(int lane=0;lane<3;++lane) {
        float radius=(.13f+lane*.075f)*scale;
        float phase=float(time*.26-lane*.13);
        for(int ghost=1;ghost>=0;--ghost) {
            float start=ghost?0:phase,length=ghost?1.f:.36f;
            float a=alpha*(ghost?.12f:1.f);
            glColor4f(colors[lane][0],colors[lane][1],colors[lane][2],a);
            BeginTriangleStrip();
            for(int i=0;i<=128;++i) {
                float t=start+length*i/128.f,x,y,bx,by,ax,ay;
                circuitPoint(t,radius,x,y);
                circuitPoint(t-.0001f,radius,bx,by);circuitPoint(t+.0001f,radius,ax,ay);
                float dx=ax-bx,dy=ay-by,len=std::max(.000001f,std::sqrt(dx*dx+dy*dy));
                float nx=-dy/len*.0065f*scale,ny=dx/len*.0065f*scale;
                glVertex2f(cx+(x+nx)*aspect,cy+y+ny);
                glVertex2f(cx+(x-nx)*aspect,cy+y-ny);
            }
            RenderEnd(true);
            if(!ghost) for(int end=0;end<2;++end) {
                float x,y;circuitPoint(start+end*length,radius,x,y);
                disc(cx+x*aspect,cy+y,.0065f*scale,colors[lane][0],colors[lane][1],colors[lane][2],a);
            }
        }
    }
}
void background() {aaLightRect(-1,-1,1,1,.973f,.961f,.929f);}
}

bool sr_LightMenuMotion() {
    // Follow Windows' animation preference, also on machines without modern APIs.
    static const bool enabled=[](){BOOL value=TRUE;SystemParametersInfo(SPI_GETMENUANIMATION,0,&value,0);return value!=FALSE;}();
    return enabled;
}
void aaLightMenuArt(bool artwork) {
    if(!sr_glOut) return;
    State state;
    const double now=tRealSysTimeFloat();
    if(menuMovie.started<0) menuMovie.started=now;
    bool shown=menuMovie.render(sr_LightMenuMotion()?now-menuMovie.started:0);
    if(!shown) {background();return;}
    // Concentrate the readability veil behind navigation; let the arena breathe
    // on the right. Dense settings pages use a stronger continuous veil.
    glDisable(GL_TEXTURE_2D);glShadeModel(GL_SMOOTH);
    if(!artwork) aaLightRect(-1,-1,1,1,.973f,.961f,.929f,.86f);
    else {
        BeginQuads();
        glColor4f(.973f,.961f,.929f,.96f);glVertex2f(-1,-1);glVertex2f(-1,1);
        glColor4f(.973f,.961f,.929f,.56f);glVertex2f(0,1);glVertex2f(0,-1);
        glColor4f(.973f,.961f,.929f,.56f);glVertex2f(0,-1);glVertex2f(0,1);
        glColor4f(.973f,.961f,.929f,.05f);glVertex2f(1,1);glVertex2f(1,-1);RenderEnd(true);
    }
}


#ifdef AA_TEST_DRIVER
void aaTestMenuMovie() {
    State state;
    if(!menuMovie.load()) std::exit(265);
    const auto& sample=menuMovie.frames.front();
    std::vector<unsigned char> malformed(menuMovie.data.begin()+sample.offset,menuMovie.data.begin()+sample.offset+sample.length);
    if(!menuJPEG(malformed.data(),malformed.size(),menuMovie.width,menuMovie.height)) std::exit(271);
    bool changed=false;
    for(size_t i=2;i+10<malformed.size();++i) if(malformed[i]==0xff && malformed[i+1]==0xc0) {
        malformed[i+5]=0xff;malformed[i+6]=0xff;changed=true;break;
    }
    if(!changed || menuJPEG(malformed.data(),malformed.size(),menuMovie.width,menuMovie.height)) std::exit(272);
    malformed[0]=0x89;
    if(menuJPEG(malformed.data(),malformed.size(),menuMovie.width,menuMovie.height)) std::exit(273);
    glPushClientAttrib(GL_CLIENT_PIXEL_STORE_BIT);
    glPixelStorei(GL_UNPACK_ROW_LENGTH,17);glPixelStorei(GL_UNPACK_SKIP_ROWS,2);
    glPixelStorei(GL_UNPACK_SKIP_PIXELS,3);glPixelStorei(GL_UNPACK_ALIGNMENT,8);
    const double period=double(menuMovie.frames.size())/menuMovie.fps-1.25;
    double start=tRealSysTimeFloat();
    for(int i=0;i<120;++i) if(!menuMovie.render(double(i)/24.)) std::exit(266);
    glFinish();double ms=(tRealSysTimeFloat()-start)*1000/120;
    for(double time:{period-1.,period-.01,period,period+.01,period*10000+.1}) if(!menuMovie.render(time)) std::exit(267);
    GLint row,skipRows,skipPixels,alignment;
    glGetIntegerv(GL_UNPACK_ROW_LENGTH,&row);glGetIntegerv(GL_UNPACK_SKIP_ROWS,&skipRows);
    glGetIntegerv(GL_UNPACK_SKIP_PIXELS,&skipPixels);glGetIntegerv(GL_UNPACK_ALIGNMENT,&alignment);
    if(row!=17 || skipRows!=2 || skipPixels!=3 || alignment!=8 || glGetError()) std::exit(268);
    glPopClientAttrib();
    if(!menuMovie.textures[0] || !menuMovie.textures[1]) std::exit(269);
    menuMovie.releaseTextures();
    if(menuMovie.textures[0] || menuMovie.textures[1] || !menuMovie.render(.4)) std::exit(270);
    std::ofstream("menu-movie-checks.txt")<<"PASS: native JPEG playback, oversized/foreign image preflight rejection, crossfade boundary and long-running wrap, dirty pixel-store preservation, two texture slots, texture recreation; mean decode/upload/draw "<<ms<<" ms per recorded frame.\n";
}
#endif

void sr_LightPauseBackdrop() {
    if(!sr_glOut) return;
    State state;blur(1);
    // One continuous veil. No card, opaque sheet, or text-sized backplates.
    aaLightRect(-1,-1,1,1,.973f,.961f,.929f,.22f);
}
void sr_LightLoadingBegin(const char* text) {
    loadingLabel=text;loading=true;canceled=false;loadingStart=tRealSysTimeFloat();lastTick=-1;
    sr_LightPresentationTick();
}
void sr_LightLoadingEnd() {loading=false;}
bool sr_LightLoadingActive() {return loading && !suspended;}
void sr_LightLoadingCancel() {if(loading) canceled=true;}
bool sr_LightLoadingCanceled() {return canceled;}
void sr_LightPresentationTick() {
    static bool presenting=false;
    if(presenting || !sr_glOut || (!sr_LightLoadingActive() && !(sr_LightRoundActive() && !worldReady))) return;
    double now=tRealSysTimeFloat();if(now-lastTick<1./60.) return;
    struct Guard {bool& value;Guard(bool& v):value(v){value=true;}~Guard(){value=false;}} guard(presenting);
    lastTick=now;rSysDep::ClearGL();rSysDep::SwapGL();
}
void sr_LightRoundPrepare() {
    if(roundActive) return;
    roundActive=true;worldReady=false;starting=false;countdown=0;roundStart=tRealSysTimeFloat();
    if(seenWorld && sr_glOut) {
        State state;texture(roundTexture,roundWidth,roundHeight);
        glReadBuffer(GL_FRONT);glCopyTexSubImage2D(GL_TEXTURE_2D,0,0,0,0,0,roundWidth,roundHeight);
    }
    sr_LightPresentationTick();
}
void sr_LightRoundTime(float time,bool ready) {
    if(ready || time>=0) {
        roundActive=false;worldReady=false;seenWorld=true;countdown=std::max(0.f,-time);starting=time<0;
        return;
    }
    sr_LightRoundPrepare();countdown=0;starting=false;
}
bool sr_LightRoundWaiting() {return roundActive && !worldReady && !suspended;}
void sr_LightRoundBackdrop() {
    if(!sr_glOut) return;
    State state;
    if(roundTexture && seenWorld && roundWidth==sr_screenWidth && roundHeight==sr_screenHeight && blurProgram) blur(1,roundTexture);
    else background();
}
void sr_LightRoundLobby(bool value) {needsTeam=value;}
void sr_LightRoundClear() {needsTeam=false;roundActive=worldReady=seenWorld=starting=false;}
bool sr_LightCountdownActive() {return starting && !suspended && !uMenu::MenuActive();}
bool sr_LightRoundActive() {return roundActive && !suspended && !uMenu::MenuActive();}
void sr_LightPresentation() {
    if(!sr_glOut || suspended || framePresented) return;
    if(!loading && !sr_LightRoundActive() && !sr_LightCountdownActive()) return;
    framePresented=true;
    State state;
    const float aspect=rTextField::AspectWidthMultiplier();
    if(loading) {
        background();
        trails(.36f*aspect,.06f,.90f,tRealSysTimeFloat()-loadingStart,1);
        label(-.67f*aspect,.13f,.070f,loadingLabel.c_str());
        label(-.67f*aspect,.025f,.033f,"getting the arena ready",1,true);
        label(-.67f*aspect,-.15f,.028f,"esc to cancel",1,true);
        return;
    }
    if(sr_LightCountdownActive()) {
        char text[64];std::snprintf(text,sizeof(text),"starts in %d",int(std::ceil(countdown)));
        label(-.09f*aspect,.87f,.032f,text,1,true);
        return; // The live arena's pixels remain untouched outside this small label.
    }
    if(roundTexture && seenWorld && roundWidth==sr_screenWidth && roundHeight==sr_screenHeight && blurProgram) blur(1,roundTexture);
    else background();
    aaLightRect(-1,-1,1,1,.973f,.961f,.929f,.38f);
    extern bool se_LightScoresShown();
    if(se_LightScoresShown()) {
        label(-.12f*aspect,-.83f,.028f,"resetting the arena",1,true);
        return; // Keep the animation clear of the scoreboard's data columns.
    }
    trails(0,.23f,.56f,tRealSysTimeFloat()-roundStart,1);
    label((needsTeam?-.28f:-.19f)*aspect,-.075f,.052f,needsTeam?"choose a team to play":"resetting the arena");
    if(needsTeam) label(-.28f*aspect,-.18f,.029f,"esc / team menu to join",1,true);
}
void sr_LightPresentationFrameEnd() {framePresented=false;}
void sr_LightBrowserActivity(bool checking) {
    const float aspect=rTextField::AspectWidthMultiplier();
    label(.57f*aspect,.73f,.027f,checking?"checking connections":"servers ready",1,true);
    if(checking) {
        glDisable(GL_TEXTURE_2D);
        for(int i=0;i<3;++i) {
            float a=.25f+.55f*(.5f+.5f*std::sin(float(tRealSysTimeFloat()*4-i)));
            disc(.52f*aspect+i*.012f*aspect,.73f,.0035f,.35f,.61f,.65f,a);
        }
    }
}
void sr_LightServerFocus(float left,float bottom,float right,float top,float alpha) {
    aaLightRect(left,bottom,right,top,.85f,.89f,.83f,alpha);
    aaLightRect(left,bottom,left+6.f/sr_screenWidth,top,.20f,.49f,.40f,alpha);
}
srLightPresentationSuspender::srLightPresentationSuspender() {++suspended;}
srLightPresentationSuspender::~srLightPresentationSuspender() {--suspended;}
#endif
