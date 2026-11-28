// Presentation preferences only. GPL-2.0-or-later.
#if defined(AA_LIGHT_EDITION) && !defined(DEDICATED)
#include "rLightSettings.h"
#include "rScreen.h"
#include "rSysdep.h"
#include "rSDL.h"
#include "rDisplayList.h"
#include "uMenu.h"
#include "tConfiguration.h"
#include <algorithm>
#include <sstream>

float sr_lightHudScale=1.f;
static tConfItem<float> hudScaleConf("DETACHED_HUD_SCALE",sr_lightHudScale);
static tSettingItem<float> hudScaleConfLegacy("LINE_HUD_SCALE",sr_lightHudScale);
int sr_lightRenderScale=100,sr_lightSamples=4,sr_lightShading=1;
bool sr_lightReflections=true,sr_lightShadows=true;
static tConfItem<int> scaleConf("DETACHED_RENDER_SCALE",sr_lightRenderScale);
static tSettingItem<int> scaleConfLegacy("LINE_RENDER_SCALE",sr_lightRenderScale);
static tConfItem<int> samplesConf("DETACHED_MSAA",sr_lightSamples);
static tSettingItem<int> samplesConfLegacy("LINE_MSAA",sr_lightSamples);
static tConfItem<int> shadingConf("DETACHED_MATERIALS",sr_lightShading);
static tSettingItem<int> shadingConfLegacy("LINE_MATERIALS",sr_lightShading);
static tConfItem<bool> reflectionConf("DETACHED_REFLECTIONS",sr_lightReflections);
static tSettingItem<bool> reflectionConfLegacy("LINE_REFLECTIONS",sr_lightReflections);
static tConfItem<bool> shadowConf("DETACHED_SHADOWS",sr_lightShadows);
static tSettingItem<bool> shadowConfLegacy("LINE_SHADOWS",sr_lightShadows);

namespace {
template<class T> class Choice:public uMenuItemSelection<T> {
public:
    using uMenuItemSelection<T>::uMenuItemSelection;
    void Enter() override {this->LeftRight(this->select+1>=this->choices.Len()?1-this->choices.Len():1);}
    tString Help() override {tString help=uMenuItemSelection<T>::Help();help<<"\nclick to cycle; left/right to adjust. apply changes to save.";return help;}
};
struct Draft {
    int scale=sr_lightRenderScale,samples=sr_lightSamples,shading=sr_lightShading,fps=sr_maxFPS,preset=2;
    bool reflections=sr_lightReflections,shadows=sr_lightShadows,fullscreen=currentScreensetting.fullscreen;
    bool vsync=currentScreensetting.vSync==ArmageTron_VSync_On;
    rScreenSize resolution=currentScreensetting.fullscreen?currentScreensetting.res:currentScreensetting.windowSize;
    void quality(int value) {
        if(value==0) {scale=67;samples=0;shading=0;reflections=false;shadows=false;}
        if(value==1) {scale=85;samples=2;shading=1;reflections=false;shadows=true;}
        if(value==2) {scale=100;samples=4;shading=1;reflections=true;shadows=true;}
    }
    int matchingPreset() const {
        if(scale==67 && samples==0 && shading==0 && !reflections && !shadows) return 0;
        if(scale==85 && samples==2 && shading==1 && !reflections && shadows) return 1;
        if(scale==100 && samples==4 && shading==1 && reflections && shadows) return 2;
        return 3;
    }
    void apply() {
        const rVSync sync=vsync?ArmageTron_VSync_On:ArmageTron_VSync_Off;
        const auto& oldResolution=fullscreen?currentScreensetting.res:currentScreensetting.windowSize;
        bool restart=fullscreen!=currentScreensetting.fullscreen || resolution!=oldResolution ||
            sync!=currentScreensetting.vSync || samples!=sr_lightSamples;
        sr_lightRenderScale=std::max(50,std::min(100,scale));sr_lightSamples=samples;
        sr_lightShading=shading;sr_lightReflections=reflections;sr_lightShadows=shadows;sr_maxFPS=fps;
        currentScreensetting.fullscreen=fullscreen;currentScreensetting.vSync=sync;
        // The resolution choice describes the output in either window mode.
        currentScreensetting.res=resolution;currentScreensetting.windowSize=resolution;
        // Legacy cached wall lists record reflection/shadow geometry. Rebuild
        // them when preferences are applied so live matches use the new choices.
        rDisplayList::ClearAll();
        if(restart) sr_ReinitDisplay();
        // Reflect any platform fallback in the controls after applying.
        fullscreen=currentScreensetting.fullscreen;
        resolution=fullscreen?currentScreensetting.res:currentScreensetting.windowSize;
    }
};
class Apply:public uMenuItem {
    Draft& draft;
public:
    Apply(uMenu* m,Draft& d):uMenuItem(m,tOutput("apply your display and quality choices. back discards unapplied edits.")),draft(d) {}
    void Render(REAL x,REAL y,REAL a,bool selected) override {DisplayTextSpecial(x,y,tString("apply changes"),selected,a);}
    void Enter() override {draft.apply();}
};
class Preset:public Choice<int> {
    Draft& draft;
public:
    Preset(uMenu* m,Draft& d):Choice<int>(m,tOutput("quality preset"),tOutput("choose a starting point, then fine-tune individual options."),d.preset),draft(d) {
        NewChoice("performance","fewer pixels, simple materials; no reflections or shadows. fastest.",0);
        NewChoice("balanced","85% render scale, smooth edges and glossy materials. no object reflections.",1);
        NewChoice("quality","native render scale, 4x smooth edges, glossy materials, reflections and shadows.",2);
        NewChoice("custom","your individual quality choices.",3);
    }
    void LeftRight(int direction) override {int current=draft.matchingPreset();draft.preset=std::max(0,std::min(2,(current==3?1:current)+direction));draft.quality(draft.preset);}
    void Enter() override {int current=draft.matchingPreset();draft.preset=current>=2?0:current+1;draft.quality(draft.preset);}
    void Render(REAL x,REAL y,REAL a,bool selected) override {draft.preset=draft.matchingPreset();uMenuItemSelection<int>::Render(x,y,a,selected);}
};
}

void sr_LightDisplayMenu() {
    Draft draft;
    uMenu menu(tOutput("display"),false);menu.SetPlainBackground();menu.SetCenter(-.42f);
    uMenuItemExit back(&menu,tOutput("back"),tOutput("return to settings. unapplied changes are discarded."));
    Apply apply(&menu,draft);
    uMenuItemToggle shadows(&menu,tOutput("shadows"),tOutput("soft ground shadows add depth. off reduces geometry and blending work."),draft.shadows);
    uMenuItemToggle reflections(&menu,tOutput("reflections"),tOutput("mirror bikes and trails on the floor. off avoids drawing them a second time."),draft.reflections);
    Choice<int> materials(&menu,tOutput("materials"),tOutput("simple uses cheaper lighting. glossy adds highlights and reflected sky colour."),draft.shading);
    materials.NewChoice("simple","less shader work; flatter surfaces.",0);materials.NewChoice("glossy","richer lighting and surface finish; more shader work.",1);
    Choice<int> edges(&menu,tOutput("edge smoothing"),tOutput("multisample anti-aliasing softens jagged edges. higher values use more GPU memory and work."),draft.samples);
    edges.NewChoice("off","fastest. edges can look jagged.",0);edges.NewChoice("2x","lighter smoothing. falls back to off if unsupported.",2);edges.NewChoice("4x","smoothest. falls back to 2x or off if unsupported.",4);
    uMenuItemToggle sync(&menu,tOutput("v-sync"),tOutput("on prevents tearing by waiting for your display; may add input delay. off favors responsiveness."),draft.vsync);
    Choice<int> fps(&menu,tOutput("frame rate limit"),tOutput("cap frame rate to reduce heat and GPU load. higher limits can improve responsiveness."),draft.fps);
    for(int value:{60,120,144,165,240,360,0}) {
        std::string label=value?std::to_string(value)+" fps":"unlimited";fps.NewChoice(label.c_str(),"",value);
    }
    if(draft.fps!=0 && draft.fps!=60 && draft.fps!=120 && draft.fps!=144 && draft.fps!=165 && draft.fps!=240 && draft.fps!=360) fps.NewChoice((std::to_string(draft.fps)+" fps").c_str(),"your saved limit.",draft.fps);
    Choice<int> scale(&menu,tOutput("render resolution"),tOutput("lower percentages draw fewer arena pixels for more speed. menus and HUD stay at output resolution."),draft.scale);
    for(int value:{50,67,75,85,100}) scale.NewChoice((std::to_string(value)+"%").c_str(),value==100?"native pixels; clearest arena.":"fewer pixels; softer arena. higher frame rate when GPU-limited.",value);
    if(draft.scale!=50 && draft.scale!=67 && draft.scale!=75 && draft.scale!=85 && draft.scale!=100) scale.NewChoice((std::to_string(draft.scale)+"%").c_str(),"your saved render scale.",draft.scale);
    Choice<rScreenSize> resolution(&menu,tOutput("resolution"),tOutput("output size. larger resolutions are sharper and cost more GPU work."),draft.resolution);
    resolution.NewChoice("desktop","use your display's desktop resolution.",rScreenSize(ArmageTron_Desktop));
    bool currentAdded=draft.resolution==rScreenSize(ArmageTron_Desktop);
    for(auto size:{rScreenSize(1280,720),rScreenSize(1600,900),rScreenSize(1920,1080),rScreenSize(2560,1440),rScreenSize(3840,2160)}) {
        std::string label=std::to_string(size.width)+" x "+std::to_string(size.height);
        resolution.NewChoice(label.c_str(),"",size);currentAdded=currentAdded || size==draft.resolution;
    }
    if(!currentAdded) resolution.NewChoice((std::to_string(draft.resolution.width)+" x "+std::to_string(draft.resolution.height)).c_str(),"your saved output size.",draft.resolution);
    Choice<bool> mode(&menu,tOutput("window mode"),tOutput("windowed makes switching apps easier. fullscreen uses the selected output resolution."),draft.fullscreen);
    mode.NewChoice("windowed","",false);mode.NewChoice("fullscreen","",true);
    Preset preset(&menu,draft);
    menu.Enter();
}
#endif
