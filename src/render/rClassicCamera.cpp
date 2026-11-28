// Presentation controls for the stock camera. GPL-2.0-or-later.
#if defined(AA_LIGHT_EDITION) && !defined(DEDICATED)
#include "rLightSettings.h"
#include "rClassicPresets.h"
#include "ePlayer.h"
#include "tConfiguration.h"
#include "uLightSlider.h"

#include <limits>
#include <locale>
#include <stdexcept>

#ifdef AA_TEST_DRIVER
#include "../tron/gCamera.h"
#include "tDirectories.h"
#include <cstdlib>
#include <fstream>
#endif

namespace {
using CameraValues = std::map<std::string,std::string>;

class StockCameraSetting {
    tConfItemBase& item;
public:
    const char* const name;
    explicit StockCameraSetting(const char* key)
        : item(*tConfItemBase::GetConfItemMap().at(tString(key))), name(key) {}

    std::string Text() const {
        std::ostringstream stream;
        stream.imbue(std::locale::classic());
        stream << std::setprecision(std::numeric_limits<float>::max_digits10);
        item.WriteVal(stream);
        return stream.str();
    }

    float Get() const {
        std::istringstream stream(Text());
        stream.imbue(std::locale::classic());
        float value=0;
        stream >> value;
        return value;
    }

    void Set(float value) const {
        if(value==Get())return;
        std::ostringstream text;
        text.imbue(std::locale::classic());
        text << std::setprecision(std::numeric_limits<float>::max_digits10) << value;
        std::istringstream stream(text.str());
        stream.imbue(std::locale::classic());
        struct QuietChange {
            bool previous=tConfItemBase::printChange;
            QuietChange(){tConfItemBase::printChange=false;}
            ~QuietChange(){tConfItemBase::printChange=previous;}
        } quiet;
        item.ReadVal(stream);
    }
};

class FovSlider : public uLightSlider {
public:
    FovSlider(uMenu* menu,ePlayer& player)
        : uLightSlider(menu,"field of view","change how much of the arena fits on screen.",30,160,1,0,
            [&player](){return static_cast<float>(player.startFOV);},
            [&player](float value){
                const int degrees=static_cast<int>(value);
                if(player.startFOV!=degrees) {
                    player.startFOV=degrees;
                    sr_ClassicApplyLiveCamera(0);
                }
            }) {}
};

class AxesToggle : public uMenuItemToggle {
    const StockCameraSetting& setting;
public:
    AxesToggle(uMenu* menu,bool& enabled,const StockCameraSetting& stock)
        :uMenuItemToggle(menu,tOutput("axes indicator"),tOutput("show the arena direction indicator."),enabled),setting(stock) {}
    void LeftRight(int direction) override {
        uMenuItemToggle::LeftRight(direction);
        setting.Set(*target?1.f:0.f);
    }
};

class PresetsEntry : public uMenuItemAction {
    std::function<CameraValues()> snapshot;
    CameraValues& saved;
public:
    PresetsEntry(uMenu* menu,std::function<CameraValues()> read,CameraValues& lastSaved)
        : uMenuItemAction(menu,tOutput("camera presets"),tOutput("preview and apply a camera setup.")),
          snapshot(std::move(read)),saved(lastSaved) {}

    void Enter() override {
        const auto before=snapshot();
        sr_ClassicCameraPresets();
        for(const auto& entry:snapshot())
            if(entry.second!=before.at(entry.first))saved.at(entry.first)=entry.second;
    }
};
}

void sr_ClassicCameraMenu() {
    auto player=ePlayer::PlayerConfig(0);
    if(!player)return;
    try {
        const StockCameraSetting height("CAMERA_CUSTOM_RISE"),distance("CAMERA_CUSTOM_BACK"),
            angle("CAMERA_CUSTOM_PITCH"),turnSpeed("CAMERA_CUSTOM_TURN_SPEED"),axes("AXES_INDICATOR");
        bool showAxes=axes.Get()!=0;
        const bool savedAxes=showAxes;
        const auto snapshot=[&](){
            return CameraValues{{height.name,height.Text()},{distance.name,distance.Text()},
                {angle.name,angle.Text()},{turnSpeed.name,turnSpeed.Text()},
                {"START_FOV_1",std::to_string(player->startFOV)},
                {"START_CAM_1",std::to_string(static_cast<int>(player->startCamera))}};
        };
        auto saved=snapshot();
        uMenu menu(tOutput("camera setup"),false);
        menu.SetPlainBackground();menu.SetCenter(-.42f);
        uMenuItemExit back(&menu,tOutput("back"),tOutput("return to visuals."));
        uMenuItemFunction hud(&menu,tOutput("hud settings"),tOutput("meters, match counters, connection, clock and menu hint."),sr_ClassicHUDMenu);
        menu.SetGroupGapBefore(hud.GetID(),.04f);
        AxesToggle axesToggle(&menu,showAxes,axes);
        FovSlider fov(&menu,*player);
        uLightSlider smoothing(&menu,"turn smoothing","custom camera response in milliseconds. lower values turn faster.",10,1000,10,0,
            [&](){return 1000.f/std::max(1.f,turnSpeed.Get());},[&](float value){turnSpeed.Set(1000.f/value);});
        uLightSlider pitch(&menu,"angle","tilt of the custom camera. negative values look down.",-1.5f,.5f,.01f,2,
            [&](){return angle.Get();},[&](float value){angle.Set(value);});
        uLightSlider backDistance(&menu,"distance","base distance of the custom camera behind the bike.",5,100,.5f,1,
            [&](){return distance.Get();},[&](float value){distance.Set(value);});
        uLightSlider rise(&menu,"height","base height of the custom camera above the bike.",.5f,100,.5f,1,
            [&](){return height.Get();},[&](float value){height.Set(value);});
        PresetsEntry presets(&menu,snapshot,saved);
        menu.Enter();

        CameraValues changed;
        for(const auto& entry:snapshot())
            if(entry.second!=saved.at(entry.first))changed.insert(entry);
        std::string error;
        if(!changed.empty() && !sr_ClassicApplyPreset(changed,"",-2,error))
            uMenu::Message(tOutput("could not save camera settings"),tOutput(error.c_str()));
        if(showAxes!=savedAxes && !sr_ClassicApplyPreferences({{axes.name,showAxes?"1":"0"}},error))
            uMenu::Message(tOutput("could not save axes indicator"),tOutput(error.c_str()));
    } catch(const std::exception& error) {
        uMenu::Message(tOutput("could not open camera setup"),tOutput(error.what()));
    }
}

#ifdef AA_TEST_DRIVER
extern void aaTestRestoreMenuActive(bool active);
extern uMenu* aa_testMenu;
// Staged by the native driver through the actual nested menus in a live match.
// 0: seed a non-custom camera; 1: after applying elevated; 2: back in setup;
// 3: after setup exits. Each stage checks the real registered/live values.
void aaTestClassicCameraPresetState(int stage) {
    auto player=ePlayer::PlayerConfig(0);
    auto camera=player?dynamic_cast<gCamera*>(static_cast<eCamera*>(player->cam)):nullptr;
    const auto require=[&](bool condition,const char* description) {
        std::ofstream("camera-preset-live-checks.txt",std::ios::app)
            <<(condition?"PASS":"FAIL")<<" stage "<<stage<<": "<<description<<'\n';
        if(!condition)std::exit(110);
    };
    require(camera!=nullptr,"live local camera exists");
    const StockCameraSetting height("CAMERA_CUSTOM_RISE"),distance("CAMERA_CUSTOM_BACK"),
        angle("CAMERA_CUSTOM_PITCH"),turnSpeed("CAMERA_CUSTOM_TURN_SPEED");
    const auto closeEnough=[](float a,float b){return std::abs(a-b)<.001f;};
    if(stage==0) {
        // Reproduce applying a custom preset while a different camera is active.
        for(int i=0;i<CAMERA_COUNT && camera->PresentationMode()==CAMERA_CUSTOM;++i)camera->SwitchView();
        require(camera->PresentationMode()!=CAMERA_CUSTOM,"starts in a different active camera mode");
        player->startCamera=CAMERA_SMART;player->startFOV=113;
        sr_ClassicApplyLiveCamera(0);
        height.Set(11);distance.Set(13);angle.Set(-.3f);turnSpeed.Set(2);
        return;
    }
    require(player->startCamera==CAMERA_CUSTOM && camera->PresentationMode()==CAMERA_CUSTOM,
        "preset selects saved and live custom camera");
    if(stage==1 || stage==2) {
        require(player->startFOV==50 && camera->FieldOfView()==50,"preset FOV reaches live projection");
        require(closeEnough(height.Get(),34) && closeEnough(distance.Get(),44) && closeEnough(angle.Get(),-.7f),
            "preset height, distance and pitch replace prior settings");
    }
    if(stage==1) {
        require(closeEnough(camera->PresentationPitch(),-.7f),"stock camera uses preset pitch immediately while paused");
    }
    if(stage==2) {
        require(aa_testMenu && tString(aa_testMenu->title)=="camera setup","returned to existing camera setup");
        FovSlider* fov=nullptr;
        for(int i=0;i<aa_testMenu->NumItems();++i)
            if(auto candidate=dynamic_cast<FovSlider*>(aa_testMenu->Item(i)))fov=candidate;
        require(fov!=nullptr,"original FOV slider remains available");
        fov->LeftRight(1);
        require(player->startFOV==51 && camera->FieldOfView()==51,"slider steps from applied FOV without stale draft");
        // Other slider callbacks likewise read the newly applied registered values.
        aa_testMenu->Item(fov->GetID()+1)->LeftRight(1);
        aa_testMenu->Item(fov->GetID()+2)->LeftRight(1);
        aa_testMenu->Item(fov->GetID()+3)->LeftRight(1);
        aa_testMenu->Item(fov->GetID()+4)->LeftRight(1);
        require(closeEnough(height.Get(),34.5f) && closeEnough(distance.Get(),44.5f) && closeEnough(angle.Get(),-.69f) &&
            closeEnough(turnSpeed.Get(),1000.f/260.f),"all sliders edit the applied preset values");
    }
    if(stage==3) {
        require(player->startFOV==51 && camera->FieldOfView()==51,"leaving setup retains edited live FOV");
        std::ifstream file(static_cast<const char*>(tDirectories::Var().GetReadPath("autoexec.cfg")),std::ios::binary);
        const std::string saved((std::istreambuf_iterator<char>(file)),std::istreambuf_iterator<char>());
        require(saved.find("START_FOV_1 51")!=std::string::npos && saved.find("START_CAM_1 1")!=std::string::npos,
            "preset mode and subsequent FOV edit persist together");
    }
}
void aaTestClassicCameraPointer() {
    const bool previousMenu=uMenu::MenuActive();
    auto player=ePlayer::PlayerConfig(0);
    auto camera=player?dynamic_cast<gCamera*>(static_cast<eCamera*>(player->cam)):nullptr;
    if(!camera)std::exit(107);
    const int oldStart=player->startFOV;
    const REAL oldLive=camera->FieldOfView();
    player->startFOV=30;
    sr_ClassicApplyLiveCamera(0);

    struct TestMenu : uMenu {
        TestMenu():uMenu(tOutput("camera slider test"),false){SetCenter(-.42f);SetPlainBackground();}
        using uMenu::HandleEvent;
        bool Exited() const {return exitFlag;}
    } menu;
    FovSlider fov(&menu,*player);
    menu.SetSelected(0);
    fov.Render(-.42f,0,1,true);

    SDL_Event pointer={};
    pointer.type=SDL_MOUSEBUTTONDOWN;
    pointer.button.button=SDL_BUTTON_LEFT;
    const REAL selectedX=fov.pointerLeft+.76f*(fov.pointerRight-fov.pointerLeft);
    pointer.button.x=Uint16((1+selectedX)*sr_screenWidth*.5f);
    pointer.button.y=Uint16(sr_screenHeight/2);
    menu.HandleEvent(pointer);
    const bool clicked=fov.CapturesPointer() && player->startFOV>30 && player->startFOV<160 &&
        camera->FieldOfView()==player->startFOV;

    SDL_Event drag={};
    drag.type=SDL_MOUSEMOTION;
    drag.motion.x=Uint16(sr_screenWidth-1);
    drag.motion.y=pointer.button.y;
    menu.HandleEvent(drag);
    const bool dragged=fov.CapturesPointer() && player->startFOV==160 && camera->FieldOfView()==160;
    pointer.type=SDL_MOUSEBUTTONUP;
    pointer.button.x=drag.motion.x;
    menu.HandleEvent(pointer);

    SDL_Event arrow={};
    arrow.type=SDL_KEYDOWN;
    arrow.key.keysym.sym=SDLK_LEFT;
    menu.HandleEvent(arrow);
    const bool stepped=!fov.CapturesPointer() && player->startFOV==159 && camera->FieldOfView()==159;

    const auto key=[&](SDLKey symbol,Uint16 unicode=0,int modifiers=KMOD_NONE) {
        SDL_Event event={};event.type=SDL_KEYDOWN;
        event.key.keysym.sym=symbol;event.key.keysym.unicode=unicode;event.key.keysym.mod=static_cast<SDLMod>(modifiers);
        menu.HandleEvent(event);
        event.type=SDL_KEYUP;menu.HandleEvent(event);
    };
    const auto text=[&](const char* value) {
        key(SDLK_a,0,KMOD_CTRL);key(SDLK_BACKSPACE);
        while(*value) {key(static_cast<SDLKey>(*value),static_cast<Uint16>(*value));++value;}
    };
    key(SDLK_RETURN);text("94");key(SDLK_RETURN);
    const bool typed=player->startFOV==94 && camera->FieldOfView()==94 && !fov.CapturesPointer();
    key(SDLK_RETURN);text("120");key(SDLK_ESCAPE);
    bool cancelled=player->startFOV==94 && !menu.Exited() && !fov.CapturesPointer();
    key(SDLK_RETURN);SDL_Event heldEscape={};heldEscape.type=SDL_KEYDOWN;heldEscape.key.keysym.sym=SDLK_ESCAPE;
    menu.HandleEvent(heldEscape);menu.HandleEvent(heldEscape);
    cancelled=cancelled && !menu.Exited() && !fov.CapturesPointer();
    heldEscape.type=SDL_KEYUP;menu.HandleEvent(heldEscape);
    bool rejected=true;
    for(const char* bad:{"29","161","nan","inf","1e999","94abc",""}) {
        key(SDLK_RETURN);text(bad);key(SDLK_RETURN);
        rejected=rejected && player->startFOV==94 && camera->FieldOfView()==94 && fov.CapturesPointer();
        key(SDLK_ESCAPE);
        rejected=rejected && !menu.Exited() && !fov.CapturesPointer();
    }
    // The numeric area is part of the row hit target, separate from the drag track.
    pointer.type=SDL_MOUSEBUTTONDOWN;
    pointer.button.x=Uint16((1+fov.pointerRight-.07f*rTextField::AspectWidthMultiplier())*sr_screenWidth*.5f);
    pointer.button.y=Uint16(sr_screenHeight/2);
    menu.HandleEvent(pointer);
    pointer.type=SDL_MOUSEBUTTONUP;menu.HandleEvent(pointer);
    text("108");key(SDLK_RETURN);
    const bool pointerTyped=player->startFOV==108 && camera->FieldOfView()==108 && !fov.CapturesPointer();
    // Every key is consumed while typing; movement controls never reach the input queue.
    fov.Enter();SDL_Event driving={};driving.type=SDL_KEYDOWN;driving.key.keysym.sym=SDLK_LEFT;
    const bool downConsumed=fov.Event(driving);driving.type=SDL_KEYUP;
    const bool upConsumed=fov.Event(driving);key(SDLK_ESCAPE);
    const bool isolated=downConsumed && upConsumed && player->startFOV==108 && !menu.Exited();
    const StockCameraSetting axes("AXES_INDICATOR");
    const float oldAxes=axes.Get();bool showAxes=oldAxes!=0;
    AxesToggle axesToggle(&menu,showAxes,axes);axesToggle.Enter();
    const bool axesApplied=(axes.Get()!=0)==showAxes && showAxes!=(oldAxes!=0);
    axes.Set(oldAxes);
    aaTestRestoreMenuActive(previousMenu);
    player->startFOV=oldStart;
    camera->SetFieldOfView(oldLive);
    const bool passed=clicked && dragged && stepped && typed && cancelled && rejected && pointerTyped && isolated && axesApplied;
    std::ofstream("camera-pointer-checks.txt")<<(passed?"PASS":"FAIL")
        <<": FOV pointer click="<<clicked<<" drag="<<dragged<<" release and one-degree step="<<stepped
        <<" typed="<<typed<<" cancel="<<cancelled<<" invalid="<<rejected<<" numeric click="<<pointerTyped
        <<" driving isolation="<<isolated<<" axes immediate="<<axesApplied<<'\n';
    if(!passed)std::exit(107);
}
#endif
#endif
