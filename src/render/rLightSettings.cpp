// Menu presentation and preferences. GPL-2.0-or-later.
#if defined(AA_LIGHT_EDITION) && !defined(DEDICATED)
#include "rLightSettings.h"
#include "rClassicPresets.h"
#include "rScreen.h"
#include "rSysdep.h"
#include "rSDL.h"
#include "uMenu.h"
#include "tConfiguration.h"
#include <atomic>
#include <algorithm>
#include <cstring>
#include <cstdlib>
#include <functional>
#include <fstream>
#include <sstream>

float sr_lightHudScale=1.f;
bool sr_lightLegacyUI=false;
static tConfItem<float> hudScale("RETROCYCLES_HUD_SCALE",sr_lightHudScale);
static tSettingItem<float> oldHudScale("DETACHED_HUD_SCALE",sr_lightHudScale);
static tConfItem<bool> legacyUI("RETROCYCLES_LEGACY_UI",sr_lightLegacyUI);
extern void sr_ClassicImportMenu();
namespace {
int menuFontSize=1;
bool validMenuFontSize(const int& value) {return value==0 || value==1;}
tConfItem<int> menuFontSizeConfig("RETROCYCLES_MENU_FONT_SIZE",menuFontSize,validMenuFontSize);
bool muted=false;
std::atomic<bool> muteAudio(false);
class MuteConfig:public tConfItem<bool> {
    bool saved;
public:
    MuteConfig(const char* name,bool save):tConfItemBase(name),tConfItem<bool>(name,muted),saved(save){}
    void ReadVal(std::istream& in) override {tConfItem<bool>::ReadVal(in);muteAudio.store(muted,std::memory_order_relaxed);}
    bool Save() override {return saved;}
};
MuteConfig muteConfig("RETROCYCLES_MUTE",true),oldMute("DETACHED_MUTE",false),lineMute("LINE_MUTE",false);
class MuteItem:public uMenuItemToggle {
public:
    explicit MuteItem(uMenu* menu):uMenuItemToggle(menu,tOutput("mute sound"),tOutput("mute all game audio."),muted){}
    void LeftRight(int direction) override {uMenuItemToggle::LeftRight(direction);sr_RetroSetMuted(muted);sr_ClassicSaveImportedOverrides();}
};
template<class T> class Choice:public uMenuItemSelection<T> {
    std::function<std::string(const T&)> describe;
    void current() {
        for(int i=0;i<this->choices.Len();++i)if(this->choices(i)->value==*this->target){this->select=i;return;}
        if(describe){this->NewChoice(describe(*this->target).c_str(),"",*this->target);this->select=this->choices.Len()-1;}
    }
public:
    using uMenuItemSelection<T>::uMenuItemSelection;
    void KeepCurrent(std::function<std::string(const T&)> label){describe=std::move(label);}
    void LeftRight(int direction) override {current();uMenuItemSelection<T>::LeftRight(direction);}
    void Enter() override {current();this->LeftRight(this->select+1>=this->choices.Len()?1-this->choices.Len():1);}
    void Render(REAL x,REAL y,REAL alpha=1,bool selected=false) override {current();uMenuItemSelection<T>::Render(x,y,alpha,selected);}
};
class FontSizeChoice:public Choice<int> {
public:
    explicit FontSizeChoice(uMenu* menu):Choice<int>(menu,tOutput("font size"),tOutput("small or normal menu text; changes immediately."),menuFontSize) {
        this->NewChoice("small","",0);this->NewChoice("normal","",1);
    }
    void LeftRight(int direction) override {
        const int previous=menuFontSize;
        Choice<int>::LeftRight(direction);
        if(previous!=menuFontSize)sr_ClassicSaveImportedOverrides();
    }
};
struct Draft {
    bool fullscreen=currentScreensetting.fullscreen;
    rVSync sync=currentScreensetting.vSync;
    int fps=sr_maxFPS;
    rScreenSize fullscreenResolution=currentScreensetting.res;
    rScreenSize windowResolution=currentScreensetting.windowSize;
    rScreenSize resolution=fullscreen?fullscreenResolution:windowResolution;
    bool sameDisplay(const Draft& other) const {return fullscreen==other.fullscreen && sync==other.sync && fps==other.fps && fullscreenResolution==other.fullscreenResolution && windowResolution==other.windowResolution;}
    bool pending() const {
        Draft effective=*this;
        if(fullscreen)effective.fullscreenResolution=resolution;else effective.windowResolution=resolution;
        return !effective.sameDisplay(Draft());
    }
    void changedMode(bool previous) {
        if(previous)fullscreenResolution=resolution;else windowResolution=resolution;
        resolution=fullscreen?fullscreenResolution:windowResolution;
    }
    void apply() {
        const auto vsync=sync;
        bool restart=fullscreen!=currentScreensetting.fullscreen || vsync!=currentScreensetting.vSync || resolution!=(fullscreen?currentScreensetting.res:currentScreensetting.windowSize);
        currentScreensetting.fullscreen=fullscreen;currentScreensetting.vSync=vsync;
        if(fullscreen)fullscreenResolution=resolution;else windowResolution=resolution;
        currentScreensetting.res=fullscreenResolution;currentScreensetting.windowSize=windowResolution;
        sr_maxFPS=fps;
        if(restart)sr_ReinitDisplay();
        fullscreen=currentScreensetting.fullscreen;resolution=fullscreen?currentScreensetting.res:currentScreensetting.windowSize;
        sync=currentScreensetting.vSync;
        fullscreenResolution=currentScreensetting.res;windowResolution=currentScreensetting.windowSize;
    }
};
class WindowChoice:public Choice<bool> {
    Draft& draft;
public:
    WindowChoice(uMenu* menu,Draft& value):Choice<bool>(menu,tOutput("window mode"),tOutput("windowed or fullscreen."),value.fullscreen),draft(value){}
    void LeftRight(int direction) override {
        const bool previous=draft.fullscreen;
        Choice<bool>::LeftRight(direction);
        if(previous!=draft.fullscreen)draft.changedMode(previous);
    }
};
class Apply:public uMenuItemAction {
    Draft& draft;
public:
    Apply(uMenu* menu,Draft& value):uMenuItemAction(menu,tOutput("apply display changes"),tOutput("save resolution, window mode, v-sync and frame rate.")),draft(value){}
    const char* Label() const {return draft.pending()?"apply display changes":"applied";}
    void Render(REAL x,REAL y,REAL alpha,bool selected) override {DisplayTextSpecial(x,y,Label(),selected,alpha);}
    void Enter() override {if(draft.pending())draft.apply();}
};
}
float sr_ClassicMenuTextHeight(bool home,bool primary) {
    if(menuFontSize==0)return .050f;
    return home?(primary?.110f:.065f):.078f;
}
void sr_RetroSetMuted(bool value) {muted=value;muteAudio.store(value,std::memory_order_relaxed);}
bool sr_RetroMuted() {return muteAudio.load(std::memory_order_relaxed);}
void sr_RetroFilterAudio(unsigned char* stream,int length) {if(stream && length>0 && sr_RetroMuted())std::memset(stream,0,size_t(length));}
uMenuItem* sr_RetroMuteItem(uMenu* menu) {return new MuteItem(menu);}
void sr_LightDisplayMenu() {
    Draft draft;
    uMenu menu(tOutput("display"),false);menu.SetPlainBackground();menu.SetCenter(-.60f);menu.SetTop(.53f);
    uMenuItemExit back(&menu,tOutput("back"),tOutput("return to visuals."));
    Apply apply(&menu,draft);
    menu.SetGroupGapBefore(apply.GetID(),.04f);
    FontSizeChoice fontSize(&menu);
    menu.SetGroupGapBefore(fontSize.GetID(),.04f);
    Choice<int> fps(&menu,tOutput("frame rate limit"),tOutput("maximum frames per second."),draft.fps);
    fps.KeepCurrent([](const int& value){return value?std::to_string(value)+" fps":"unlimited";});
    bool present=false;
    for(int value:{60,120,144,165,240,360,0}) {fps.NewChoice(value?(std::to_string(value)+" fps").c_str():"unlimited","",value);present=present || value==draft.fps;}
    if(!present)fps.NewChoice((std::to_string(draft.fps)+" fps").c_str(),"",draft.fps);
    Choice<rVSync> sync(&menu,tOutput("v-sync"),tOutput("synchronise frames with the display."),draft.sync);
    sync.NewChoice("default","",ArmageTron_VSync_Default);sync.NewChoice("on","",ArmageTron_VSync_On);sync.NewChoice("off","",ArmageTron_VSync_Off);
    sync.KeepCurrent([](const rVSync&){return std::string("motion blur");});
    Choice<rScreenSize> resolution(&menu,tOutput("resolution"),tOutput("output size in pixels."),draft.resolution);
    resolution.KeepCurrent([](const rScreenSize& size){return size.res==ArmageTron_Desktop?std::string("desktop"):std::to_string(size.width)+" x "+std::to_string(size.height);});
    resolution.NewChoice("desktop","",rScreenSize(ArmageTron_Desktop));
    present=draft.resolution==rScreenSize(ArmageTron_Desktop);
    for(auto size:{rScreenSize(1280,720),rScreenSize(1600,900),rScreenSize(1920,1080),rScreenSize(2560,1440),rScreenSize(3840,2160)}) {
        resolution.NewChoice((std::to_string(size.width)+" x "+std::to_string(size.height)).c_str(),"",size);present=present || size==draft.resolution;
    }
    if(!present)resolution.NewChoice((std::to_string(draft.resolution.width)+" x "+std::to_string(draft.resolution.height)).c_str(),"",draft.resolution);
    WindowChoice window(&menu,draft);
    window.NewChoice("windowed","",false);window.NewChoice("fullscreen","",true);
    menu.Enter();
    sr_ClassicSaveImportedOverrides();
}
void sr_ClassicVisualsMenu() {
    uMenu menu(tOutput("visuals"),false);menu.SetPlainBackground();menu.SetCenter(-.60f);menu.SetTop(.43f);
    uMenuItemExit back(&menu,tOutput("back"),tOutput("return to settings."));
    uMenuItemFunction import(&menu,tOutput("import settings"),tOutput("copy your old game settings and textures."),sr_ClassicImportMenu);
    menu.SetGroupGapBefore(import.GetID(),.04f);
    uMenuItemFunction graphics(&menu,tOutput("graphics"),tOutput("wall, floor and bike appearance."),sr_ClassicGraphicsMenu);
    uMenuItemFunction camera(&menu,tOutput("camera setup"),tOutput("camera views, values, axes indicator and hud settings."),sr_ClassicCameraMenu);
    uMenuItemFunction display(&menu,tOutput("display"),tOutput("resolution, window mode, frame rate and font size."),sr_LightDisplayMenu);
    menu.Enter();
}
#ifdef AA_TEST_DRIVER
void aaTestRetroMute() {
    const auto previousSync=currentScreensetting.vSync;
    const auto previousWindow=currentScreensetting.windowSize;
    const auto previousFull=currentScreensetting.res;
    currentScreensetting.vSync=ArmageTron_VSync_Default;
    Draft untouched;untouched.apply();
    bool displayOk=currentScreensetting.vSync==ArmageTron_VSync_Default && currentScreensetting.windowSize==previousWindow && currentScreensetting.res==previousFull;
    const bool initialMode=untouched.fullscreen;
    untouched.fullscreen=!initialMode;untouched.changedMode(initialMode);
    displayOk=displayOk && untouched.resolution==(untouched.fullscreen?previousFull:previousWindow);
    untouched.fullscreen=initialMode;untouched.changedMode(!initialMode);
    displayOk=displayOk && untouched.resolution==(initialMode?previousFull:previousWindow);
    uMenu feedback(tOutput("display test"),false);Apply apply(&feedback,untouched);
    displayOk=displayOk && std::string(apply.Label())=="applied";
    const int originalFps=sr_maxFPS;untouched.fps=originalFps==144?165:144;
    displayOk=displayOk && std::string(apply.Label())=="apply display changes";
    apply.Enter();displayOk=displayOk && sr_maxFPS==untouched.fps && std::string(apply.Label())=="applied";
    untouched.fps=originalFps;apply.Enter();
    const auto originalResolution=untouched.resolution;untouched.resolution=rScreenSize(3840,2160);
    if(originalResolution==untouched.resolution)untouched.resolution=rScreenSize(1280,720);
    displayOk=displayOk && untouched.pending();untouched.resolution=originalResolution;
    const int previousFont=menuFontSize;
    FontSizeChoice fontSize(&feedback);
    menuFontSize=1;fontSize.LeftRight(-1);
    displayOk=displayOk && menuFontSize==0 && sr_ClassicMenuTextHeight()==.050f && !untouched.pending();
    std::ostringstream savedFont;menuFontSizeConfig.WriteVal(savedFont);
    fontSize.Enter();
    displayOk=displayOk && menuFontSize==1 && sr_ClassicMenuTextHeight()==.078f && !untouched.pending();
    std::istringstream restoredFont(savedFont.str());menuFontSizeConfig.ReadVal(restoredFont);
    displayOk=displayOk && menuFontSize==0 && menuFontSizeConfig.Save();
    std::istringstream invalidFont("2");menuFontSizeConfig.ReadVal(invalidFont);
    displayOk=displayOk && menuFontSize==0;
    menuFontSize=1;
    displayOk=displayOk && sr_ClassicMenuTextHeight(true,true)==.110f && sr_ClassicMenuTextHeight(true,false)==.065f;
    menuFontSize=previousFont;sr_ClassicSaveImportedOverrides();
    currentScreensetting.vSync=previousSync;
    std::ofstream("display-checks.txt")<<(displayOk?"PASS":"FAIL")<<": applying unchanged display settings preserves default v-sync and both mode resolutions; apply/applied follows pending and active settings; font size changes immediately, round-trips saved configuration, rejects invalid values, and restores normal home typography.\n";
    if(!displayOk)std::exit(106);
    const bool previous=sr_RetroMuted();unsigned char audio[64],original[64];
    for(int i=0;i<64;++i)audio[i]=original[i]=static_cast<unsigned char>(i+1);
    sr_RetroSetMuted(false);sr_RetroFilterAudio(audio,64);bool ok=std::memcmp(audio,original,64)==0;
    sr_RetroSetMuted(true);sr_RetroFilterAudio(audio,64);ok=ok && std::all_of(audio,audio+64,[](unsigned char b){return b==0;});
    std::istringstream on("1");muteConfig.ReadVal(on);ok=ok && sr_RetroMuted();
    std::istringstream off("0");muteConfig.ReadVal(off);ok=ok && !sr_RetroMuted();
    sr_RetroSetMuted(previous);std::ofstream("mute-checks.txt")<<(ok?"PASS":"FAIL")<<": unmuted PCM unchanged, muted PCM silent, saved preference applies immediately.\n";
    if(!ok)std::exit(105);
}
#endif
#endif
