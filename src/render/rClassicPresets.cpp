// Native camera and wall preset menus. GPL-2.0-or-later.
#include "rClassicPresets.h"

#if defined(AA_LIGHT_EDITION) && !defined(DEDICATED)
#include "rLightSettings.h"
#include "rLightTheme.h"
#include "rTexture.h"
#include "rScreen.h"
#include "tDirectories.h"
#include "uMenu.h"

#include <algorithm>
#include <map>
#include <memory>
#include <string>
#include <vector>
#ifdef AA_TEST_DRIVER
#include "tConfiguration.h"
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <sstream>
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
    };
    if(fov) camera["START_FOV_1"]=fov;
    if(turnSpeed) camera["CAMERA_CUSTOM_TURN_SPEED"]=turnSpeed;
    if(riseFromSpeed && backFromSpeed)
    {
        camera["CAMERA_CUSTOM_RISE_FROMSPEED"]=riseFromSpeed;
        camera["CAMERA_CUSTOM_BACK_FROMSPEED"]=backFromSpeed;
        camera["CAMERA_GLANCE_RISE_FROMSPEED"]=riseFromSpeed;
        camera["CAMERA_GLANCE_BACK_FROMSPEED"]=backFromSpeed;
    }
    return camera;
}

const std::vector<Preset>& cameras()
{
    // Original uses the effective stock defaults loaded by settings_visual.cfg.
    // See presets/sources.json for that source and each RCL preset.
    static const std::vector<Preset> presets={
        {"legacy","presets/camera-previews/legacy.png",768,432,
         "custom camera / 90 fov","armagetron advanced 0.2.9.3.1",
         cameraSettings({"4","6","-.58"},{"4","6","-.58"},"90","4",".4",".5")},
        {"balanced","presets/camera-previews/balanced.png",768,432,
         "custom camera / 85 fov","camera settings: koala",
         cameraSettings({"19.5","20","-0.75"},{"19.5","20","-0.75"},"85")},
        {"elevated","presets/camera-previews/elevated.png",768,432,
         "custom camera / 50 fov","camera settings: ellis",
         cameraSettings({"34","44","-0.7"},{"53","58","-0.75"},"50")},
        {"steady","presets/camera-previews/steady.png",768,432,
         "keeps your fov / preview at 90","camera settings: olive",
         cameraSettings({"22","20","-.8"},{"22","20","-.8"},nullptr,"5","0","0")},
        {"close","presets/camera-previews/close.png",768,432,
         "keeps your fov / preview at 90","camera settings: kronkleberry",
         cameraSettings({"18","18","-.7"},{"18","18","-.7"},nullptr,"4.5")},
    };
    return presets;
}

const std::vector<Preset>& walls()
{
    static const std::vector<Preset> presets={
        {"legacy","presets/wall-previews/legacy.png",768,432,
         "stock wall texture","armagetron advanced 0.2.9.3.1",
         {},"presets/wall-textures/original/dir_wall.png",stockWallFilter},
        {"glass","presets/wall-previews/glass.png",768,432,
         "textured trails","wall texture: ellis",
         {},"presets/wall-textures/ellis/dir_wall.png",stockWallFilter},
        {"smooth","presets/wall-previews/smooth.png",768,432,
         "textured trails","wall texture: koala",
         {},"presets/wall-textures/koala/dir_wall.png",stockWallFilter},
        {"neon","presets/wall-previews/neon.png",768,432,
         "wall textures off","original engine / untextured trails",
         {},nullptr,noWallTextures},
    };
    return presets;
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
class PreviewTexture:public rSurfaceTexture
{
public:
    explicit PreviewTexture(const rSurface& pixels):rSurfaceTexture(rTextureGroups::TEX_FONT,pixels) {}
protected:
    void OnSelect() override {++previewUploads;rSurfaceTexture::OnSelect();}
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
}
void restorePreviews()
{
    // The engine unloads registered textures before destroying the old context.
    // Only restore an already-used gallery, without doing file I/O on startup.
    if(!previewCache().empty()) warmPreviews();
}
rCallbackAfterScreenModeChange restorePreviewContext(&restorePreviews);

struct Browser
{
    uMenu menu;
    const Preset* chosen;
    const Preset* applied=nullptr;
    int applyRow=-1;

    Browser(const char* title,const Preset& first):menu(tOutput(title),false),chosen(&first)
    {
        menu.SetCenter(-.78f);
        menu.SetTop(.53f);
        menu.SetBot(-.72f);
        menu.SetRowSpacing(.14f);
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
            GLint viewport[4];
            glGetIntegerv(GL_VIEWPORT,viewport);
            const float aspect=float(preset.width)*std::max(1,viewport[3])/
                               (float(preset.height)*std::max(1,viewport[2]));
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
            glTexCoord2f(1,0);glVertex2f(x+width,y+height);
            glTexCoord2f(1,1);glVertex2f(x+width,y);
            glTexCoord2f(0,1);glVertex2f(x,y);
            RenderEnd(true);
            glPopAttrib();
        }
        else
        {
            text(left+.04f,.02f,.034f,"preview unavailable",true);
        }
        text(left,-.47f,.035f,preset.detail);
        text(left,-.55f,.026f,preset.credit,true);
        if(applied==&preset) text(left,-.62f,.027f,"applied",true);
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

    void Render(REAL x,REAL y,REAL alpha,bool selected) override
    {
        if(kind==RowKind::Apply)
        {
            const std::string label=std::string("apply ")+browser.chosen->name;
            DisplayTextSpecial(x,y,label.c_str(),selected,alpha);
        }
        else
        {
            uMenuItemAction::Render(x,y,alpha,selected);
        }
        if(selected) browser.draw(preset?*preset:*browser.chosen);
    }

    void Enter() override
    {
        switch(kind)
        {
        case RowKind::Preset:
            browser.chosen=preset;
            browser.menu.SetSelected(browser.applyRow);
            break;
        case RowKind::Back:
            browser.menu.Exit();
            break;
        case RowKind::Apply:
            {
                std::string error;
                if(apply(*browser.chosen,error))
                {
                    browser.applied=browser.chosen;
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

void browse(const char* title,const std::vector<Preset>& presets)
{
    warmPreviews();
    Browser browser(title,presets.front());
    Row back(browser,RowKind::Back,"back","return to settings.");
    Row confirm(browser,RowKind::Apply,"apply","save the selected preset.");
    browser.applyRow=confirm.GetID();
    std::vector<std::unique_ptr<Row>> rows;
    for(auto preset=presets.rbegin();preset!=presets.rend();++preset)
        rows.emplace_back(new Row(browser,RowKind::Preset,preset->name,"select for apply.",&*preset));

    browser.menu.SetSelected(rows.back()->GetID());
    browser.menu.Enter();
}
}

void sr_ClassicCameraPresets() {browse("camera presets",cameras());}
void sr_ClassicWallPresets() {browse("wall presets",walls());}

#ifdef AA_TEST_DRIVER
std::map<std::string,std::string> aaTestPresetCamera(unsigned index) {return cameras().at(index).camera;}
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

namespace
{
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
    require(configValue("START_FOV_1")=="50" && configValue("CAMERA_CUSTOM_TURN_SPEED")=="5" &&
            configValue("CAMERA_GLANCE_BACK_FROMSPEED")=="0","Olive keeps the current FOV");
    set(cameras()[4]); // Kronkleberry
    require(configValue("START_FOV_1")=="50" && configValue("CAMERA_CUSTOM_TURN_SPEED")=="4.5",
            "Kronkleberry keeps the current FOV");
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

    const auto& data=tDirectories::Data();
    const auto original=fileBytes(data,walls()[0].wall);
    const auto ellis=fileBytes(data,walls()[1].wall);
    const auto koala=fileBytes(data,walls()[2].wall);
    require(!original.empty() && !ellis.empty() && !koala.empty() &&
            original!=ellis && ellis!=koala && original!=koala,"distinct packaged wall textures");
    set(walls()[1]);
    require(fileBytes(data,"textures/dir_wall.png")==ellis,"Ellis wall applied to profile");
    set(walls()[2]);
    require(fileBytes(data,"textures/dir_wall.png")==koala,"Koala wall applied to profile");
    set(walls()[3]);
    require(rTextureGroups::TextureMode[rTextureGroups::TEX_WALL]==noWallTextures &&
            fileBytes(data,"textures/dir_wall.png")==koala,"Syn disables wall textures and retains the profile image");
    const auto user=fileBytes(tDirectories::Var(),"user.cfg");
    require(user.find("TEXTURE_MODE_1 -1")!=std::string::npos,"Syn mode persisted");

    set(walls()[0]);
    require(rTextureGroups::TextureMode[rTextureGroups::TEX_WALL]>0 &&
            fileBytes(data,"textures/dir_wall.png")==original &&
            fileBytes(data,walls()[0].wall)==original,"original wall restored without changing packaged asset");
    report<<"PASS: camera values and omissions, original camera, unrelated controls, alternate and original wall bytes, Syn wall mode, and saved profile settings.\n";
}
#endif
#endif
