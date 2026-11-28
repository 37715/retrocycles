// Offline gallery authoring only. Never linked into the released game.
// GPL-2.0-or-later. The world, bikes, trails, textures and camera are rendered
// by the original engine; this file only constructs a repeatable frozen scene.
#if defined(AA_TEST_DRIVER) && defined(AA_LIGHT_EDITION) && !defined(DEDICATED)
#include "rClassicPresets.h"
#include "../../src/tron/gCamera.h"
#include "../../src/tron/gCycle.h"
#include "../../src/tron/gWall.h"
#include "eGrid.h"
#include "eTimer.h"
#include "rScreen.h"
#include "rRender.h"
#include "rSysdep.h"
#include "rTexture.h"
#include "rSDL.h"
#include "tConfiguration.h"
#include "tDirectories.h"
#include <png.h>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <direct.h>
#include <fstream>
#include <iterator>
#include <sstream>
#include <stdexcept>
#include <vector>

namespace
{
constexpr int width=512,height=288;
using Settings=std::map<std::string,std::string>;
std::string bytes(const std::string& path)
{
    std::ifstream in(path,std::ios::binary);
    return {std::istreambuf_iterator<char>(in),std::istreambuf_iterator<char>()};
}
void write(const std::string& path,const std::string& data)
{
    std::ofstream out(path,std::ios::binary);out<<data;
    if(!out) throw std::runtime_error("cannot write capture texture");
}
struct Configuration
{
    Settings original;
    void set(const std::string& name,const std::string& value)
    {
        const auto& map=tConfItemBase::GetConfItemMap();
        const auto found=map.find(tString(name.c_str()));
        if(found==map.end()) throw std::runtime_error("missing setting: "+name);
        if(!original.count(name)) {std::ostringstream out;found->second->WriteVal(out);original[name]=out.str();}
        std::istringstream input(value);found->second->ReadVal(input);
    }
    void set(const Settings& values) {for(const auto& entry:values)set(entry.first,entry.second);}
    ~Configuration() {for(const auto& entry:original) {std::istringstream input(entry.second);tConfItemBase::GetConfItemMap().find(tString(entry.first.c_str()))->second->ReadVal(input);}}
};
// Supersample offscreen: this is an ordinary native GL framebuffer, with the
// original engine drawing every pixel. The production executable excludes it.
struct CaptureTarget
{
    using Gen=void(APIENTRY*)(GLsizei,GLuint*);
    using Bind=void(APIENTRY*)(GLenum,GLuint);
    using Delete=void(APIENTRY*)(GLsizei,const GLuint*);
    using Storage=void(APIENTRY*)(GLenum,GLenum,GLsizei,GLsizei);
    using AttachTexture=void(APIENTRY*)(GLenum,GLenum,GLenum,GLuint,GLint);
    using AttachRenderbuffer=void(APIENTRY*)(GLenum,GLenum,GLenum,GLuint);
    using Status=GLenum(APIENTRY*)(GLenum);
    GLuint framebuffer=0,color=0,depth=0;
    GLint previous=0,previousRead=GL_BACK,previousDraw=GL_BACK;
    int scale=2;
    Bind bindFramebuffer=nullptr,bindRenderbuffer=nullptr;
    Delete deleteFramebuffer=nullptr,deleteRenderbuffer=nullptr;
    template<class Function> static Function load(const char* core,const char* extension)
    {
        void* function=SDL_GL_GetProcAddress(core);
        if(!function) function=SDL_GL_GetProcAddress(extension);
        return reinterpret_cast<Function>(function);
    }
    CaptureTarget()
    {
        const auto genFramebuffer=load<Gen>("glGenFramebuffers","glGenFramebuffersEXT");
        const auto genRenderbuffer=load<Gen>("glGenRenderbuffers","glGenRenderbuffersEXT");
        bindFramebuffer=load<Bind>("glBindFramebuffer","glBindFramebufferEXT");
        bindRenderbuffer=load<Bind>("glBindRenderbuffer","glBindRenderbufferEXT");
        deleteFramebuffer=load<Delete>("glDeleteFramebuffers","glDeleteFramebuffersEXT");
        deleteRenderbuffer=load<Delete>("glDeleteRenderbuffers","glDeleteRenderbuffersEXT");
        const auto storage=load<Storage>("glRenderbufferStorage","glRenderbufferStorageEXT");
        const auto attachTexture=load<AttachTexture>("glFramebufferTexture2D","glFramebufferTexture2DEXT");
        const auto attachRenderbuffer=load<AttachRenderbuffer>("glFramebufferRenderbuffer","glFramebufferRenderbufferEXT");
        const auto status=load<Status>("glCheckFramebufferStatus","glCheckFramebufferStatusEXT");
        if(!genFramebuffer || !genRenderbuffer || !bindFramebuffer || !bindRenderbuffer ||
           !deleteFramebuffer || !deleteRenderbuffer || !storage || !attachTexture || !attachRenderbuffer || !status) return;
        glGetIntegerv(0x8CA6,&previous);glGetIntegerv(GL_READ_BUFFER,&previousRead);glGetIntegerv(GL_DRAW_BUFFER,&previousDraw);
        genFramebuffer(1,&framebuffer);bindFramebuffer(0x8D40,framebuffer);
        glGenTextures(1,&color);glBindTexture(GL_TEXTURE_2D,color);
        glTexImage2D(GL_TEXTURE_2D,0,GL_RGB8,width*4,height*4,0,GL_RGB,GL_UNSIGNED_BYTE,nullptr);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
        attachTexture(0x8D40,0x8CE0,GL_TEXTURE_2D,color,0);
        genRenderbuffer(1,&depth);bindRenderbuffer(0x8D41,depth);
        storage(0x8D41,0x81A6,width*4,height*4);attachRenderbuffer(0x8D40,0x8D00,0x8D41,depth);
        glDrawBuffer(0x8CE0);glReadBuffer(0x8CE0);
        if(status(0x8D40)==0x8CD5) scale=4;
        else clear();
    }
    void clear()
    {
        if(framebuffer)
        {
            bindFramebuffer(0x8D40,previous);glReadBuffer(previousRead);glDrawBuffer(previousDraw);
            deleteFramebuffer(1,&framebuffer);framebuffer=0;
        }
        if(depth) {deleteRenderbuffer(1,&depth);depth=0;}
        if(color) {glDeleteTextures(1,&color);color=0;}
    }
    ~CaptureTarget() {clear();}
};
class SceneCycle:public gCycle
{
public:
    SceneCycle(eGrid* grid,const eCoord& location,const eCoord& heading,REAL r,REAL g,REAL b)
        :gCycle(grid,location,heading,nullptr)
    {
        // Freeze a healthy cycle at a known speed and age. No simulation or AI
        // is run while comparing presets. Keep its native model and renderer.
        pos=predictPosition_=location;dir=dirDrive=lastDirDrive=heading;
        lastTime=20;verletSpeed_=20;distance=400;
        color_.r=trailColor_.r=r;color_.g=trailColor_.g=g;color_.b=trailColor_.b=b;
        AddToList();
    }
    void trailDistance(REAL total) {distance=total;}
    ~SceneCycle() override {}
};
class SceneCamera:public gCamera
{
public:
    SceneCamera(eGrid* grid,rViewport* viewport,gCycle* cycle)
        :gCamera(grid,viewport,nullptr,nullptr,CAMERA_CUSTOM)
    {
        center=cycle;lastCenter=cycle;fov=90;centerIncam=0;
        pos=lastPos=centerPos=centerPosSmooth=centerPosLast=cycle->CamPos();
        dir=centerDirLast=centerDirSmooth=cycle->Direction();
        centerSpeedSmooth=cycle->Speed();
    }
    void wallView()
    {
        mode=CAMERA_FREE;pos=lastPos=eCoord(242,222);z=10.5f;
        dir=eCoord(20,22);dir=dir*(1/std::sqrt(dir.NormSquared()));
        rise=-.28f;top=eCoord(0,0);fov=58;
    }
};
void savePNG(const std::string& path,const CaptureTarget& target)
{
    const int scale=target.scale,renderWidth=width*scale,renderHeight=height*scale;
    std::vector<unsigned char> rendered(renderWidth*renderHeight*3),pixels(width*height*3);
    glPixelStorei(GL_PACK_ALIGNMENT,1);
    glReadBuffer(target.framebuffer?0x8CE0:GL_BACK);
    glReadPixels(0,0,renderWidth,renderHeight,GL_RGB,GL_UNSIGNED_BYTE,rendered.data());
    for(int row=0;row<height;++row)
        for(int column=0;column<width;++column)
            for(int channel=0;channel<3;++channel)
            {
                unsigned sum=0;
                for(int y=0;y<scale;++y) for(int x=0;x<scale;++x)
                    sum+=rendered[((row*scale+y)*renderWidth+column*scale+x)*3+channel];
                pixels[(row*width+column)*3+channel]=static_cast<unsigned char>((sum+scale*scale/2)/(scale*scale));
            }
    FILE* file=std::fopen(path.c_str(),"wb");
    if(!file) throw std::runtime_error("cannot open capture PNG");
    png_structp png=png_create_write_struct(PNG_LIBPNG_VER_STRING,nullptr,nullptr,nullptr);
    png_infop info=png_create_info_struct(png);
    if(setjmp(png_jmpbuf(png))) {png_destroy_write_struct(&png,&info);std::fclose(file);throw std::runtime_error("PNG write failed");}
    png_init_io(png,file);
    png_set_IHDR(png,info,width,height,8,PNG_COLOR_TYPE_RGB,PNG_INTERLACE_NONE,PNG_COMPRESSION_TYPE_DEFAULT,PNG_FILTER_TYPE_DEFAULT);
    png_write_info(png,info);
    for(int row=height-1;row>=0;--row) png_write_row(png,pixels.data()+row*width*3);
    png_write_end(png,info);png_destroy_write_struct(&png,&info);std::fclose(file);
}
}

void aaTestCapturePresetGallery()
{
    const char* output=std::getenv("AA_PRESET_OUTPUT");
    const char* isolated=std::getenv("AA_PRESET_ISOLATED");
    if(!output || !isolated || std::string(isolated)!="1" || !se_mainGameTimer || sr_screenWidth<width*2 || sr_screenHeight<height*2)
        throw std::runtime_error("capture requires AA_PRESET_OUTPUT, AA_PRESET_ISOLATED=1 and a 1024x576 live test viewport");
    _mkdir(output);
    _mkdir((std::string(output)+"/camera-previews").c_str());
    _mkdir((std::string(output)+"/wall-previews").c_str());
    // The smoke launcher supplies a disposable userdata directory. This guard
    // and the restoration below prevent profile or shipped-texture changes.
    const std::string texture(static_cast<const char*>(tDirectories::Data().GetWritePath("textures/dir_wall.png")));
    const bool textureExisted=bool(std::ifstream(texture,std::ios::binary));
    const std::string previousTexture=bytes(texture);
    std::vector<std::string> wallTextures;
    for(unsigned i=0;i<3;++i)
        wallTextures.push_back(bytes(static_cast<const char*>(tDirectories::Data().GetReadPath(aaTestPresetWall(i)))));
    for(const auto& data:wallTextures) if(data.empty()) throw std::runtime_error("packaged wall source missing");
    const REAL previousTime=se_GameTime(),previousSpeed=se_mainGameTimer->speed;
    const int previousWidth=sr_screenWidth,previousHeight=sr_screenHeight;
    Configuration config;
    config.set("CYCLE_INVULNERABLE_TIME","0");
    config.set("FLOOR_DETAIL","2");
    config.set("FLOOR_RED",".2");config.set("FLOOR_GREEN",".2");config.set("FLOOR_BLUE",".2");
    config.set("TEXTURE_MODE_0",std::to_string(GL_LINEAR_MIPMAP_LINEAR));
    config.set("HIGH_RIM","1");config.set("INFINITY_PLANE","0");
    CaptureTarget target;
    const auto render=[&](SceneCamera& camera,const std::string& path)
    {
        for(int frame=0;frame<3;++frame)
        {
            sr_ResetRenderState(false);
            glViewport(0,0,width*target.scale,height*target.scale);
            glClearColor(0,0,0,1);glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);
            camera.Render();RenderEnd(true);
        }
        glFinish();savePNG(path,target);
    };
    try
    {
        se_mainGameTimer->speed=0;se_mainGameTimer->Reset(0);
        sr_screenWidth=width*target.scale;sr_screenHeight=height*target.scale;
        tJUST_CONTROLLED_PTR<eGrid> grid=new eGrid;grid->Create();grid->SetWinding(4);grid->Range(1000000);
        ePoint* rim=grid->Insert(eCoord(100,100));
        for(const eCoord corner:{eCoord(400,100),eCoord(400,400),eCoord(100,400),eCoord(100,100)})
            rim=grid->DrawLine(rim,corner,new gWallRim(grid,10),false);
        eWallRim::UpdateBounds();
        tJUST_CONTROLLED_PTR<SceneCycle> blue=new SceneCycle(grid,eCoord(250,250),eCoord(1,0),.12f,.65f,1.f);
        tJUST_CONTROLLED_PTR<SceneCycle> orange=new SceneCycle(grid,eCoord(285,275),eCoord(-1,0),1.f,.40f,.10f);
        std::vector<tJUST_CONTROLLED_PTR<gNetPlayerWall>> trails;
        const auto trail=[&](SceneCycle* cycle,std::initializer_list<eCoord> corners)
        {
            auto previous=corners.begin();REAL distance=0,time=2;
            for(auto current=previous+1;current!=corners.end();++current)
            {
                eCoord direction=*current-*previous;REAL length=std::sqrt(direction.NormSquared());direction=direction*(1/length);
                tJUST_CONTROLLED_PTR<gNetPlayerWall> wall=new gNetPlayerWall(cycle,*previous,direction,time,distance);
                wall->Update(time+length/20,*current);wall->CopyIntoGrid(grid,true);
                trails.push_back(wall);distance+=length;time+=length/20;previous=current;
            }
            // Native RenderBegin uses cycle distance to taper the last five
            // units and connect to its own rear anchor (gCYCLE_LEN=1.5). A fake
            // distance beyond the end incorrectly makes a full-height wall
            // intersect the bike. Keep physical and rendered distances equal.
            cycle->trailDistance(distance);
        };
        trail(blue,{eCoord(310,242),eCoord(270,242),eCoord(270,230),eCoord(235,230),eCoord(235,250),eCoord(250,250)});
        trail(orange,{eCoord(267,300),eCoord(305,300),eCoord(305,275),eCoord(285,275)});
        se_mainGameTimer->Reset(20);se_mainGameTimer->speed=0;
        rViewport viewport(0,0,1,1);
        std::ofstream manifest(std::string(output)+"/capture-report.txt");
        manifest<<"Actual Armagetron Advanced 0.2.9.3.1 renderer; 512x288 RGB PNG.\n"
                <<"Offline native supersampling: "<<width*target.scale<<'x'<<height*target.scale
                <<", "<<target.scale<<'x'<<target.scale<<" area downsample; runtime linear sampling.\n"
                <<"Native trail attachment distances: blue="<<blue->GetDistance()<<", orange="<<orange->GetDistance()<<".\n"
                <<
                  "Frozen test grid, two native cycles at (250,250)/(285,275), speed 20, time 20; eight native trail segments.\n"
                  "Camera profiles contain all 15 camera fields. No gameplay timestep between captures.\n";
        write(texture,wallTextures[0]);config.set("TEXTURE_MODE_1",std::to_string(GL_LINEAR_MIPMAP_LINEAR));rITexture::UnloadAll();
        for(unsigned i=0;i<5;++i)
        {
            config.set(aaTestPresetCamera(0));config.set(aaTestPresetCamera(i));
            SceneCamera camera(grid,&viewport,blue);
            const auto settings=aaTestPresetCamera(i);const auto fov=settings.find("START_FOV_1");
            camera.SetFieldOfView(fov==settings.end()?90:std::stof(fov->second));
            for(int settle=0;settle<240;++settle) camera.Timestep(1.f/60);
            const std::string name=aaTestPresetName(true,i);
            render(camera,std::string(output)+"/camera-previews/"+name+".png");
            manifest<<"camera "<<name<<": pos "<<camera.CameraPos().x<<','<<camera.CameraPos().y<<", height "<<camera.CameraZ()<<", fov "<<camera.FieldOfView()<<'\n';
        }
        for(unsigned i=0;i<4;++i)
        {
            if(i<3) write(texture,wallTextures[i]);
            config.set("TEXTURE_MODE_1",std::to_string(i<3?GL_LINEAR_MIPMAP_LINEAR:-1));rITexture::UnloadAll();
            for(const auto& wall:trails) wall->ClearDisplayList(20,20);
            SceneCamera camera(grid,&viewport,blue);camera.wallView();
            render(camera,std::string(output)+"/wall-previews/"+aaTestPresetName(false,i)+".png");
        }
        grid->Clear();
        eWallRim::UpdateBounds();
    }
    catch(...)
    {
        if(textureExisted) write(texture,previousTexture);else std::remove(texture.c_str());
        sr_screenWidth=previousWidth;sr_screenHeight=previousHeight;
        se_mainGameTimer->Reset(previousTime);se_mainGameTimer->speed=previousSpeed;
        rITexture::UnloadAll();throw;
    }
    if(textureExisted) write(texture,previousTexture);else std::remove(texture.c_str());
    sr_screenWidth=previousWidth;sr_screenHeight=previousHeight;
    se_mainGameTimer->Reset(previousTime);se_mainGameTimer->speed=previousSpeed;
    rITexture::UnloadAll();
}
#endif
