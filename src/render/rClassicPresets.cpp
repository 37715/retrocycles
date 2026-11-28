// Native camera and wall preset menus. GPL-2.0-or-later.
#include "rClassicPresets.h"

#if defined(AA_LIGHT_EDITION) && !defined(DEDICATED)
#include "rLightSettings.h"
#include "rLightTheme.h"
#include "rTexture.h"
#include "rScreen.h"
#include "tDirectories.h"
#include "uMenu.h"
#include "tConfiguration.h"
#include "rSDL.h"

#include <algorithm>
#include <map>
#include <memory>
#include <string>
#include <vector>
#include <cmath>
#include <fstream>
#include <iterator>
#include <sstream>
#ifdef AA_TEST_DRIVER
#include <cstdlib>
#include <chrono>
#endif

namespace
{
using CameraSettings=std::map<std::string,std::string>;
constexpr int keepWallMode=-2;
constexpr int noWallTextures=-1;
constexpr int stockWallFilter=GL_LINEAR_MIPMAP_LINEAR;

struct Preset
{
    const char* name;
    const char* preview;
    int width;
    int height;
    const char* detail;
    const char* credit;
    CameraSettings camera;
    const char* wall=nullptr;
    int wallMode=keepWallMode;
};

struct Angle
{
    const char* rise;
    const char* back;
    const char* pitch;
};

CameraSettings cameraSettings(Angle custom,Angle glance,const char* fov,const char* turnSpeed=nullptr,
                              const char* riseFromSpeed=nullptr,const char* backFromSpeed=nullptr)
{
    CameraSettings camera={
        {"CAMERA_CUSTOM_RISE",custom.rise},
        {"CAMERA_CUSTOM_BACK",custom.back},
        {"CAMERA_CUSTOM_PITCH",custom.pitch},
        {"CAMERA_GLANCE_RISE",glance.rise},
        {"CAMERA_GLANCE_BACK",glance.back},
        {"CAMERA_GLANCE_PITCH",glance.pitch},
        {"START_CAM_1","1"}, // CAMERA_CUSTOM, not the previously active mode.
        {"START_FOV_1",fov?fov:"90"},
        {"CAMERA_CUSTOM_TURN_SPEED",turnSpeed?turnSpeed:"4"},
        {"CAMERA_CUSTOM_TURN_SPEED_180","4"},
        {"CAMERA_CUSTOM_ZOOM","0"},
        {"CAMERA_CUSTOM_RISE_FROMSPEED",riseFromSpeed?riseFromSpeed:".4"},
        {"CAMERA_CUSTOM_BACK_FROMSPEED",backFromSpeed?backFromSpeed:".5"},
        {"CAMERA_GLANCE_RISE_FROMSPEED",riseFromSpeed?riseFromSpeed:".4"},
        {"CAMERA_GLANCE_BACK_FROMSPEED",backFromSpeed?backFromSpeed:".5"},
    };
    return camera;
}

const std::vector<Preset>& cameras()
{
    // Original uses the effective stock defaults loaded by settings_visual.cfg.
    // See presets/sources.json for that source and each RCL preset.
    static const std::vector<Preset> presets={
        {"legacy","presets/camera-previews/legacy.png",512,288,
         "custom camera / 90 fov","armagetron advanced 0.2.9.3.1",
         cameraSettings({"4","6","-.58"},{"4","6","-.58"},"90","4",".4",".5")},
        {"balanced","presets/camera-previews/balanced.png",512,288,
         "custom camera / 85 fov","camera settings: koala",
         cameraSettings({"19.5","20","-0.75"},{"19.5","20","-0.75"},"85")},
        {"elevated","presets/camera-previews/elevated.png",512,288,
         "custom camera / 50 fov","camera settings: ellis",
         cameraSettings({"34","44","-0.7"},{"53","58","-0.75"},"50")},
        {"fixed","presets/camera-previews/fixed.png",512,288,
         "90 fov / distance independent of speed","camera settings: olive",
         cameraSettings({"22","20","-.8"},{"22","20","-.8"},nullptr,"5","0","0")},
        {"adaptive","presets/camera-previews/adaptive.png",512,288,
         "90 fov / distance increases with speed","camera settings: kronkleberry",
         cameraSettings({"18","18","-.7"},{"18","18","-.7"},nullptr,"4.5")},
    };
    return presets;
}

const std::vector<Preset>& walls()
{
    static const std::vector<Preset> presets={
        {"legacy","presets/wall-previews/legacy.png",512,288,
         "stock wall texture","armagetron advanced 0.2.9.3.1",
         {},"presets/wall-textures/original/dir_wall.png",stockWallFilter},
        {"glass","presets/wall-previews/glass.png",512,288,
         "textured trails","wall texture: ellis",
         {},"presets/wall-textures/ellis/dir_wall.png",stockWallFilter},
        {"smooth","presets/wall-previews/smooth.png",512,288,
         "textured trails","wall texture: koala",
         {},"presets/wall-textures/koala/dir_wall.png",stockWallFilter},
        {"neon","presets/wall-previews/neon.png",512,288,
         "wall textures off","original engine / untextured trails",
         {},nullptr,noWallTextures},
    };
    return presets;
}

std::string configValue(const char* name)
{
    const auto& items=tConfItemBase::GetConfItemMap();
    const auto item=items.find(tString(name));
    std::ostringstream value;
    if(item!=items.end()) item->second->WriteVal(value);
    return value.str();
}

std::string fileBytes(const tPath& directory,const char* relative)
{
    const tString path=directory.GetReadPath(relative);
    std::ifstream file(static_cast<const char*>(path),std::ios::binary);
    return {std::istreambuf_iterator<char>(file),std::istreambuf_iterator<char>()};
}

bool apply(const Preset& preset,std::string& error)
{
    std::string path;
    if(preset.wall)
    {
        path=static_cast<const char*>(tDirectories::Data().GetReadPath(preset.wall));
        if(path.empty())
        {
            error="the selected wall texture file is missing.";
            return false;
        }
    }

    int mode=preset.wallMode;
    const int current=rTextureGroups::TextureMode[rTextureGroups::TEX_WALL];
    if(mode==stockWallFilter && current>0)
        mode=current;
    return sr_ClassicApplyPreset(preset.camera,path,mode,error);
}

bool matchesCamera(const Preset& preset)
{
    for(const auto& entry:preset.camera)
    {
        const std::string actual=configValue(entry.first.c_str());
        if(actual.empty() || std::fabs(std::stod(actual)-std::stod(entry.second))>.00001) return false;
    }
    return true;
}
const Preset* currentPreset(const std::vector<Preset>& presets)
{
    if(!presets.front().camera.empty())
    {
        for(const auto& preset:presets) if(matchesCamera(preset)) return &preset;
    }
    else
    {
        if(rTextureGroups::TextureMode[rTextureGroups::TEX_WALL]<=0) return &presets.back();
        // Read the small texture files once on entry, never while selecting.
        const auto current=fileBytes(tDirectories::Data(),"textures/dir_wall.png");
        for(const auto& preset:presets)
            if(preset.wall && !current.empty() && current==fileBytes(tDirectories::Data(),preset.wall)) return &preset;
    }
    return nullptr;
}

void text(float x,float y,float height,const char* value,bool muted=false)
{
    sr_LightFitText(value,height,.81f);
    rTextField::SetDefaultColor(muted ? tColor(.68f,.74f,.84f,1) : tColor(.90f,.93f,.98f,1));
    rTextField::SetBlendColor(tColor(1,1,1,1));
    DisplayTextAutoWidth(x,y,value,height,-1);
    RenderEnd(true);
}

// CPU pixels survive screen/context resets. Unlike rFileTexture, re-uploading
// these never reopens a PNG. All entries are decoded and uploaded before Enter.
unsigned previewDecodes=0,previewUploads=0;
class PreviewTexture:public rITexture
{
    const rSurface& pixels;
    GLuint texture=0;
    int paddedWidth=1,paddedHeight=1;
public:
    explicit PreviewTexture(const rSurface& surface):pixels(surface) {}
    ~PreviewTexture() override {Unload();}
    bool Loaded() const {return texture!=0;}
    float u() const {return float(pixels.GetSurface()->w)/paddedWidth;}
    float v() const {return float(pixels.GetSurface()->h)/paddedHeight;}
protected:
    void OnSelect(bool enforce) override
    {
        if(!sr_glOut || !pixels.GetSurface()) return;
        RenderEnd(true);
        if(!texture)
        {
            SDL_Surface* surface=pixels.GetSurface();
            while(paddedWidth<surface->w) paddedWidth*=2;
            while(paddedHeight<surface->h) paddedHeight*=2;
            const int channels=surface->format->BytesPerPixel;
            std::vector<unsigned char> padded(paddedWidth*paddedHeight*channels,0);
            for(int row=0;row<paddedHeight;++row)
            {
                const auto* source=static_cast<unsigned char*>(surface->pixels)+std::min(row,surface->h-1)*surface->pitch;
                auto* destination=padded.data()+row*paddedWidth*channels;
                std::copy_n(source,surface->w*channels,destination);
                for(int column=surface->w;column<paddedWidth;++column)
                    std::copy_n(source+(surface->w-1)*channels,channels,destination+column*channels);
            }
            glGenTextures(1,&texture);glBindTexture(GL_TEXTURE_2D,texture);
            glPushClientAttrib(GL_CLIENT_PIXEL_STORE_BIT);glPixelStorei(GL_UNPACK_ALIGNMENT,1);
            glTexImage2D(GL_TEXTURE_2D,0,GL_RGB8,paddedWidth,paddedHeight,0,pixels.GetFormat(),GL_UNSIGNED_BYTE,padded.data());
            glPopClientAttrib();
            glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,0x812F); // GL_CLAMP_TO_EDGE (Win32 GL1.1 headers omit it).
            glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,0x812F);
            ++previewUploads;
        }
        else glBindTexture(GL_TEXTURE_2D,texture);
        glEnable(GL_TEXTURE_2D);
        rITexture::OnSelect(enforce);
    }
    void OnUnload() override
    {
        if(texture) {glDeleteTextures(1,&texture);texture=0;}
        rITexture::OnUnload();
    }
};
struct Preview
{
    rSurface pixels;
    PreviewTexture texture;
    explicit Preview(const char* path):pixels(path),texture(pixels) {++previewDecodes;}
};
using PreviewCache=std::map<const Preset*,std::unique_ptr<Preview>>;
PreviewCache& previewCache()
{
    static PreviewCache cache;
    return cache;
}
void warmPreviews()
{
    if(!sr_glOut) return;
    glPushAttrib(GL_ENABLE_BIT|GL_TEXTURE_BIT);
    auto& cache=previewCache();
    for(const auto* group:{&cameras(),&walls()})
        for(const auto& preset:*group)
        {
            auto& entry=cache[&preset];
            if(!entry)
            {
                const tString path=tDirectories::Data().GetReadPath(preset.preview);
                if(path.Len()>1) entry.reset(new Preview(preset.preview));
            }
            if(entry && entry->pixels.GetSurface()) entry->texture.Select(true);
        }
    glPopAttrib();
    // Captions use several glyph sizes. Warm them too: first selection must not
    // trigger DirectWrite rasterization or an atlas allocation/upload.
    glPushAttrib(GL_SCISSOR_BIT|GL_ENABLE_BIT);glEnable(GL_SCISSOR_TEST);glScissor(0,0,0,0);
    for(const auto* group:{&cameras(),&walls()})
        for(const auto& preset:*group)
        {
            text(0,0,.064f,preset.name);text(0,0,.035f,preset.detail);text(0,0,.026f,preset.credit,true);
        }
    text(0,0,.040f,"current pending",true);
    text(0,0,.027f,"current: custom settings",true);
    glPopAttrib();
    glFinish();
}
void restorePreviews()
{
    // The engine unloads registered textures before destroying the old context.
    // Only restore an already-used gallery, without doing file I/O on startup.
    if(!previewCache().empty()) warmPreviews();
}
rCallbackAfterScreenModeChange restorePreviewContext(&restorePreviews);

class PresetMenu:public uMenu
{
public:
    explicit PresetMenu(const char* title):uMenu(tOutput(title),false) {}
    int selectedRow() const {return selected;}
};
struct Browser
{
    PresetMenu menu;
    const Preset* chosen;
    const Preset* current;
    bool pending=false;
    int applyRow=-1;

    Browser(const char* title,const std::vector<Preset>& presets):menu(title),current(currentPreset(presets))
    {
        chosen=current?current:&presets.front();
        menu.SetCenter(-.78f);
        menu.SetTop(.53f);
        menu.SetBot(-.72f);
        menu.SetRowSpacing(.078f);
    }

    void draw(const Preset& preset)
    {
        constexpr float left=.09f,right=.90f,bottom=-.43f,top=.40f;
        aaLightRect(left-.008f,bottom-.009f,right+.008f,top+.009f,.12f,.17f,.27f);
        aaLightRect(left,bottom,right,top,.025f,.035f,.062f);
        text(left,.53f,.064f,preset.name);

        const auto found=previewCache().find(&preset);
        Preview* image=found==previewCache().end()?nullptr:found->second.get();
        if(image && image->pixels.GetSurface())
        {
            const float aspect=float(preset.width)*std::max(1,sr_screenHeight)/
                               (float(preset.height)*std::max(1,sr_screenWidth));
            const float width=std::min(right-left,(top-bottom)*aspect);
            const float height=width/aspect;
            const float x=(left+right-width)*.5f,y=(bottom+top-height)*.5f;

            glPushAttrib(GL_ENABLE_BIT|GL_TEXTURE_BIT|GL_CURRENT_BIT|GL_COLOR_BUFFER_BIT);
            glDisable(GL_CULL_FACE);
            image->texture.Select(true);
            glTexEnvi(GL_TEXTURE_ENV,GL_TEXTURE_ENV_MODE,GL_MODULATE);
            glColor4f(1,1,1,1);
            BeginQuads();
            glTexCoord2f(0,0);glVertex2f(x,y+height);
            glTexCoord2f(image->texture.u(),0);glVertex2f(x+width,y+height);
            glTexCoord2f(image->texture.u(),image->texture.v());glVertex2f(x+width,y);
            glTexCoord2f(0,image->texture.v());glVertex2f(x,y);
            RenderEnd(true);
            glPopAttrib();
        }
        else
        {
            text(left+.04f,.02f,.034f,"preview unavailable",true);
        }
        text(left,-.47f,.035f,preset.detail);
        text(left,-.55f,.026f,preset.credit,true);
        if(!current) text(left,-.62f,.027f,"current: custom settings",true);
    }
};

enum class RowKind {Preset,Apply,Back};

class Row:public uMenuItemAction
{
    Browser& browser;
    RowKind kind;
    const Preset* preset;

public:
    Row(Browser& owner,RowKind rowKind,const char* label,const char* help,const Preset* entry=nullptr)
        :uMenuItemAction(&owner.menu,tOutput(label),tOutput(help)),browser(owner),kind(rowKind),preset(entry)
    {}

    std::string ApplyLabel() const {return browser.chosen==browser.current ? "applied" : std::string("apply ")+browser.chosen->name;}

    void Render(REAL x,REAL y,REAL alpha,bool selected) override
    {
        if(kind==RowKind::Apply)
        {
            const std::string label=ApplyLabel();
            DisplayTextSpecial(x,y,label.c_str(),selected,alpha);
        }
        else
        {
            uMenuItemAction::Render(x,y,alpha,selected);
            if(preset && preset==browser.current) text(x+.38f,y,.040f,"current",true);
            else if(preset==browser.chosen && browser.pending) text(x+.38f,y,.040f,"pending");
        }
        if(selected) browser.draw(preset?*preset:*browser.chosen);
    }

    void Enter() override
    {
        switch(kind)
        {
        case RowKind::Preset:
            browser.chosen=preset;
            browser.pending=preset!=browser.current;
            break;
        case RowKind::Back:
            browser.menu.Exit();
            break;
        case RowKind::Apply:
            {
                std::string error;
                if(apply(*browser.chosen,error))
                {
                    browser.current=browser.chosen;
                    browser.pending=false;
                    // Applying a wall invalidates the engine texture registry.
                    // Refill every gallery texture before returning to input.
                    warmPreviews();
                }
                else
                    uMenu::Message(tOutput("could not apply preset"),tOutput(error.c_str()));
            }
            break;
        }
    }
};

#ifdef AA_TEST_DRIVER
void measureGalleryFrames(std::ostream& report)
{
    using Clock=std::chrono::steady_clock;
    std::vector<double> cpu,complete;
    for(const auto* presets:{&cameras(),&walls()})
    {
        const char* title=presets==&cameras()?"camera presets":"wall presets";
        Browser browser(title,*presets);
        Row back(browser,RowKind::Back,"back","");
        Row confirm(browser,RowKind::Apply,"apply","");
        browser.menu.SetFooter(back.GetID());
        browser.menu.SetGroupGapBefore(confirm.GetID(),.04f);
        browser.applyRow=confirm.GetID();
        std::vector<std::unique_ptr<Row>> rows;
        for(const auto& preset:*presets)
            rows.emplace_back(new Row(browser,RowKind::Preset,preset.name,"select for apply.",&preset));
        for(int pass=0;pass<21;++pass)
            for(size_t selected=0;selected<rows.size();++selected)
            {
                glFinish();
                const auto start=Clock::now();
                browser.menu.SetSelected(rows[selected]->GetID());
                rows[selected]->Enter();
                sr_ResetRenderState(true);uMenu::GenericBackground();
                for(size_t i=0;i<rows.size();++i)
                    rows[i]->Render(-.78f,.53f-float(i)*.14f,1,i==selected);
                confirm.Render(-.78f,.53f-float(rows.size())*.14f,1,false);
                back.Render(-.78f,.39f-float(rows.size())*.14f,1,false);
                text(-.78f,.74f,.08f,title);
                text(-.92f,-.79f,.025f,"select for apply.",true);
                RenderEnd(true);
                const auto submitted=Clock::now();
                glFinish();
                const auto done=Clock::now();
                const double submitMs=std::chrono::duration<double,std::milli>(submitted-start).count();
                const double completeMs=std::chrono::duration<double,std::milli>(done-start).count();
                if(pass==0) report<<"first full frame "<<(*presets)[selected].name<<": CPU "<<submitMs<<" ms, GPU-complete "<<completeMs<<" ms\n";
                else {cpu.push_back(submitMs);complete.push_back(completeMs);}
            }
    }
    const auto summary=[&](std::vector<double>& values,const char* label)
    {
        std::sort(values.begin(),values.end());
        report<<label<<" ("<<values.size()<<" full selection frames): p50="<<values[values.size()/2]
              <<" ms, p95="<<values[values.size()*95/100]<<" ms, max="<<values.back()<<" ms\n";
    };
    summary(cpu,"CPU submission");summary(complete,"GPU completion");
}
#endif

void browse(const char* title,const std::vector<Preset>& presets)
{
    warmPreviews();
    Browser browser(title,presets);
    Row back(browser,RowKind::Back,"back","return to settings.");
    Row confirm(browser,RowKind::Apply,"apply","save the selected preset.");
    browser.menu.SetFooter(back.GetID());
    browser.menu.SetGroupGapBefore(confirm.GetID(),.04f);
    browser.applyRow=confirm.GetID();
    std::vector<std::unique_ptr<Row>> rows;
    for(auto preset=presets.rbegin();preset!=presets.rend();++preset)
        rows.emplace_back(new Row(browser,RowKind::Preset,preset->name,"select for apply.",&*preset));

    browser.menu.SetSelected(rows.back()->GetID());
    for(size_t i=0;i<presets.size();++i)
        if(browser.current==&presets[i]) browser.menu.SetSelected(rows[rows.size()-1-i]->GetID());
    browser.menu.Enter();
}
}

void sr_ClassicCameraPresets() {browse("camera presets",cameras());}
void sr_ClassicWallPresets() {browse("wall presets",walls());}

#ifdef AA_TEST_DRIVER
std::map<std::string,std::string> aaTestPresetCamera(unsigned index) {return cameras().at(index).camera;}
bool aaTestApplyPresetCamera(unsigned index,std::string& error) {return apply(cameras().at(index),error);}
const char* aaTestPresetName(bool camera,unsigned index) {return (camera?cameras():walls()).at(index).name;}
const char* aaTestPresetWall(unsigned index) {return walls().at(index).wall;}

void aaTestClassicPreviewCache()
{
    std::ofstream report("preset-cache-checks.txt");
    auto require=[&](bool ok,const char* label)
    {
        report<<(ok?"PASS: ":"FAIL: ")<<label<<'\n';
        if(!ok) {report.close();std::exit(109);}
    };
    warmPreviews();
    require(previewCache().size()==9 && previewDecodes==9,"all nine previews decoded before interaction");
    for(const auto& entry:previewCache())
        require(entry.second && entry.second->pixels.GetSurface() && entry.second->texture.Loaded(),
                "packaged preview uploaded");
    const unsigned decodes=previewDecodes,uploads=previewUploads;
    measureGalleryFrames(report);
    require(previewDecodes==decodes && previewUploads==uploads,"189 complete gallery selection frames perform zero decodes/uploads");
    for(int reopen=0;reopen<10;++reopen) warmPreviews();
    glFinish();
    const auto start=std::chrono::steady_clock::now();
    for(int pass=0;pass<1000;++pass)
        for(const auto& entry:previewCache()) entry.second->texture.Select(true);
    glFinish();
    const auto elapsed=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();
    require(previewDecodes==decodes && previewUploads==uploads,"9000 selections and 10 reopenings perform zero decodes/uploads");
    // Exercise the same unload/after-screen-change path used for a lost GL context.
    for(const auto& entry:previewCache()) entry.second->texture.Unload();
    restorePreviews();
    require(previewDecodes==decodes && previewUploads==uploads+9,"context restore uploads nine retained surfaces without decoding");
    const auto restored=previewUploads;
    for(const auto& entry:previewCache()) entry.second->texture.Select(true);
    require(previewUploads==restored,"first selection after context restore needs no upload");
    report<<"9000 cached selections: "<<elapsed<<" ms; mean "<<elapsed/9.0<<" us/selection.\n"
          <<"decode count="<<previewDecodes<<", upload count="<<previewUploads<<" (includes nine reset uploads).\n";
}


void aaTestClassicPresets()
{
    std::ofstream report("preset-checks.txt");
    auto require=[&](bool passed,const char* condition)
    {
        if(!passed)
        {
            report<<"FAIL: "<<condition<<'\n';
            report.close();
            std::exit(108);
        }
    };
    auto set=[&](const Preset& preset)
    {
        std::string error;
        const bool applied=apply(preset,error);
        if(!applied) report<<preset.name<<": "<<error<<'\n';
        require(applied,"applying a preset");
    };
    const std::string zones=configValue("ZONE_HEIGHT");
    const std::string incoming=configValue("MAX_IN_RATE");
    const std::string outgoing=configValue("MAX_OUT_RATE");
    const std::string axes=configValue("AXES_INDICATOR");
    require(!zones.empty() && !incoming.empty() && !outgoing.empty() && !axes.empty(),"reading unrelated settings");

    set(cameras()[2]); // Ellis
    require(configValue("CAMERA_CUSTOM_RISE")=="34" && configValue("CAMERA_CUSTOM_BACK")=="44"
            && configValue("CAMERA_GLANCE_RISE")=="53" && configValue("START_FOV_1")=="50","Ellis camera values");
    const auto exec=fileBytes(tDirectories::Var(),"autoexec.cfg");
    require(exec.find("CAMERA_CUSTOM_RISE 34")!=std::string::npos &&
            exec.find("START_FOV_1 50")!=std::string::npos,"camera settings persisted");

    set(cameras()[3]); // Olive
    require(configValue("START_FOV_1")=="90" && configValue("CAMERA_CUSTOM_TURN_SPEED")=="5" &&
            configValue("CAMERA_GLANCE_BACK_FROMSPEED")=="0","fixed uses FOV90 and zero speed factors");
    set(cameras()[4]); // Kronkleberry
    require(configValue("START_FOV_1")=="90" && configValue("CAMERA_CUSTOM_TURN_SPEED")=="4.5" &&
            configValue("CAMERA_CUSTOM_RISE_FROMSPEED")=="0.4" && configValue("CAMERA_GLANCE_BACK_FROMSPEED")=="0.5",
            "adaptive restores FOV90 and stock speed factors after fixed");
    set(cameras()[0]);
    // Effective stock values from settings_visual.cfg and the player FOV default.
    require(configValue("START_FOV_1")=="90" && configValue("CAMERA_CUSTOM_RISE")=="4" &&
            configValue("CAMERA_CUSTOM_BACK")=="6" && configValue("CAMERA_CUSTOM_PITCH")=="-0.58" &&
            configValue("CAMERA_GLANCE_RISE")=="4" && configValue("CAMERA_GLANCE_BACK")=="6" &&
            configValue("CAMERA_GLANCE_PITCH")=="-0.58" && configValue("CAMERA_CUSTOM_TURN_SPEED")=="4",
            "original camera and glance restored");
    require(configValue("CAMERA_CUSTOM_RISE_FROMSPEED")=="0.4" &&
            configValue("CAMERA_CUSTOM_BACK_FROMSPEED")=="0.5" &&
            configValue("CAMERA_GLANCE_RISE_FROMSPEED")=="0.4" &&
            configValue("CAMERA_GLANCE_BACK_FROMSPEED")=="0.5",
            "original camera and glance speed factors restored");
    require(configValue("ZONE_HEIGHT")==zones && configValue("MAX_IN_RATE")==incoming &&
            configValue("MAX_OUT_RATE")==outgoing && configValue("AXES_INDICATOR")==axes,
            "camera presets leave zone, network and axes settings alone");

    for(const auto& previous:cameras())
        for(const auto& next:cameras())
        {
            set(previous);set(next);
            require(next.camera.size()==15 && matchesCamera(next) && currentPreset(cameras())==&next,
                    "all 25 camera transitions reconstruct the same complete preset");
        }
    {
        Browser browser("camera presets",cameras());
        require(browser.current==&cameras()[4] && browser.chosen==browser.current && !browser.pending,
                "current camera reconstructed on entry");
        Row choose(browser,RowKind::Preset,"balanced","",&cameras()[1]);
        Row confirm(browser,RowKind::Apply,"apply","");
        browser.applyRow=confirm.GetID();browser.menu.SetSelected(choose.GetID());
        require(confirm.ApplyLabel()=="applied","active preset shows applied on entry");choose.Enter();
        require(confirm.ApplyLabel()=="apply balanced","pending choice offers apply");
        require(browser.menu.selectedRow()==choose.GetID() && browser.pending && browser.current==&cameras()[4],
                "choosing remains focused and marks pending separately from current");
        Browser reopened("camera presets",cameras());
        require(reopened.current==&cameras()[4] && !reopened.pending,"unapplied choice leaves saved current unchanged");
        confirm.Enter();
        require(confirm.ApplyLabel()=="applied","successful apply gives immediate applied feedback");
        require(browser.current==&cameras()[1] && !browser.pending && currentPreset(cameras())==&cameras()[1],
                "apply promotes pending to current and persists across reopening");
    }

    const auto& data=tDirectories::Data();
    const auto original=fileBytes(data,walls()[0].wall);
    const auto ellis=fileBytes(data,walls()[1].wall);
    const auto koala=fileBytes(data,walls()[2].wall);
    require(!original.empty() && !ellis.empty() && !koala.empty() &&
            original!=ellis && ellis!=koala && original!=koala,"distinct packaged wall textures");
    set(walls()[1]);
    require(fileBytes(data,"textures/dir_wall.png")==ellis && currentPreset(walls())==&walls()[1],"glass wall applied and current reconstructed");
    set(walls()[2]);
    require(fileBytes(data,"textures/dir_wall.png")==koala && currentPreset(walls())==&walls()[2],"smooth wall applied and current reconstructed");
    set(walls()[3]);
    require(rTextureGroups::TextureMode[rTextureGroups::TEX_WALL]==noWallTextures &&
            fileBytes(data,"textures/dir_wall.png")==koala && currentPreset(walls())==&walls()[3],"neon disables wall textures and reconstructs current");
    const auto user=fileBytes(tDirectories::Var(),"user.cfg");
    require(user.find("TEXTURE_MODE_1 -1")!=std::string::npos,"Syn mode persisted");

    set(walls()[0]);
    require(rTextureGroups::TextureMode[rTextureGroups::TEX_WALL]>0 &&
            fileBytes(data,"textures/dir_wall.png")==original &&
            fileBytes(data,walls()[0].wall)==original,"original wall restored without changing packaged asset");
    report<<"PASS: complete camera maps, all 25 transitions, current/pending state and focus, original camera, unrelated controls, wall bytes/current mode, and saved profile settings.\n";
}
#endif
#endif
