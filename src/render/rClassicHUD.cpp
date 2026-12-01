// Original HUD preferences in the modern menus. GPL-2.0-or-later.
#if defined(AA_LIGHT_EDITION) && !defined(DEDICATED)
#include "rLightSettings.h"
#include "rScreen.h"
#include "../tron/gHud.h"
#include "tConfiguration.h"
#include "tDirectories.h"
#include "uMenu.h"
#include <sstream>
#ifdef AA_TEST_DRIVER
#include <fstream>
#include <iterator>
#include <cstdlib>
#endif

bool sr_classicShowMenuHint=true;
bool sr_classicShowRubberValue=false,sr_classicShowBrakeValue=false;
static tConfItem<bool> rubberValue("RETROCYCLES_RUBBER_VALUE",sr_classicShowRubberValue);
static tConfItem<bool> brakeValue("RETROCYCLES_BRAKE_VALUE",sr_classicShowBrakeValue);
static tConfItem<bool> menuHint("RETROCYCLES_MENU_HINT",sr_classicShowMenuHint);
namespace {
using Values=std::map<std::string,std::string>;
const char* keys[]={"SHOW_HUD","SHOW_SPEED","SHOW_BRAKE","SHOW_RUBBER",
    "RETROCYCLES_RUBBER_VALUE","RETROCYCLES_BRAKE_VALUE","RETROCYCLES_LEGACY_UI","RETROCYCLES_HUD_SCALE","SHOW_SCORE","SHOW_FASTEST",
    "SHOW_ALIVE","SHOW_FPS","SHOW_PING","SHOW_TIME","SHOW_TIME_24","RETROCYCLES_MENU_HINT"};
Values snapshot() {
    Values values;
    const auto& conf=tConfItemBase::GetConfItemMap();
    for(const char* key:keys) {
        std::ostringstream value;conf.at(tString(key))->WriteVal(value);values[key]=value.str();
    }
    return values;
}
// Keep every imported meter scale visible until the player explicitly changes it.
class MeterSize:public uMenuItemSelection<float> {
public:
    explicit MeterSize(uMenu* menu):uMenuItemSelection<float>(menu,tOutput("meter size"),
        tOutput("size of the modern brake and rubber meters."),sr_lightHudScale) {
        NewChoice("small","",.75f);NewChoice("normal","",1.f);
        NewChoice("large","",1.5f);NewChoice("extra large","",2.f);
        bool found=false;for(int i=0;i<choices.Len();++i)found=found || choices(i)->value==sr_lightHudScale;
        if(!found) {std::ostringstream label;label<<"custom / "<<sr_lightHudScale;NewChoice(label.str().c_str(),"",sr_lightHudScale);}
    }
};
struct Rows {
    uMenuItemExit back;
    uMenuItemToggle hint;
    uMenuItemSelection<bool> clockFormat;
    uMenuItemToggle clock,ping,fps,alive,fastest,score;
    MeterSize scale;
    uMenuItemSelection<bool> legacy;
    uMenuItemToggle rubberValue,rubber,brakeValue,brake,speed,master;
    explicit Rows(uMenu& menu):
        back(&menu,tOutput("back"),tOutput("return to camera setup.")),
        hint(&menu,tOutput("menu hint"),tOutput("show esc / menu in the top-right corner."),sr_classicShowMenuHint),
        clockFormat(&menu,tOutput("clock format"),tOutput("display the clock in 12 or 24 hour format."),show24hour),
        clock(&menu,tOutput("clock"),tOutput("show your local time in the top-right corner."),showTime),
        ping(&menu,tOutput("ping"),tOutput("show the watched rider's ping in milliseconds."),subby_ShowPing),
        fps(&menu,tOutput("frame rate"),tOutput("show rendered frames per second."),sr_FPSOut),
        alive(&menu,tOutput("friends / enemies"),tOutput("show the remaining riders on each side."),subby_ShowAlivePeople),
        fastest(&menu,tOutput("highest speed"),tOutput("show the fastest rider and speed this round."),subby_ShowSpeedFastest),
        score(&menu,tOutput("score / kills / deaths"),tOutput("show your match totals."),subby_ShowScore),
        scale(&menu),
        legacy(&menu,tOutput("meter style"),tOutput("modern bars or the original brake and rubber gauges."),sr_lightLegacyUI),
        rubberValue(&menu,tOutput("rubber value"),tOutput("show rubber remaining / server maximum beside the meter."),sr_classicShowRubberValue),
        rubber(&menu,tOutput("rubber"),tOutput("show remaining rubber."),subby_ShowRubberMeter),
        brakeValue(&menu,tOutput("brake value"),tOutput("show brake remaining / maximum beside the meter."),sr_classicShowBrakeValue),
        brake(&menu,tOutput("brake"),tOutput("show the brake reservoir."),subby_ShowBrakeMeter),
        speed(&menu,tOutput("speed"),tOutput("show the watched rider's speed."),subby_ShowSpeedMeter),
        master(&menu,tOutput("show hud"),tOutput("show or hide all HUD elements; individual choices are retained."),subby_ShowHUD) {
        clockFormat.NewChoice("12 hour","",false);clockFormat.NewChoice("24 hour","",true);
        legacy.NewChoice("modern","",false);legacy.NewChoice("legacy","",true);
        menu.SetGroupGapBefore(score.GetID(),.04f);
        menu.SetGroupGapBefore(fps.GetID(),.04f);
        menu.SetGroupGapBefore(clock.GetID(),.04f);
    }
};
}
void sr_ClassicHUDMenu() {
    const Values before=snapshot();
    uMenu menu(tOutput("hud settings"),false);menu.SetPlainBackground();
    menu.SetCenter(-.64f);menu.SetTop(.74f);menu.SetBot(-.76f);menu.SetRowSpacing(.078f);
    Rows rows(menu);menu.Enter();
    Values changed;for(const auto& value:snapshot())if(value.second!=before.at(value.first))changed.insert(value);
    std::string error;
    if(!changed.empty() && !sr_ClassicApplyPreferences(changed,error))
        uMenu::Message(tOutput("could not save hud settings"),tOutput(error.c_str()));
    sr_ClassicSaveImportedOverrides();
}
#ifdef AA_TEST_DRIVER
void aaTestClassicHUDSettings() {
    const Values before=snapshot();
    bool ok=true;
    std::ofstream report("hud-settings-checks.txt");
    const auto check=[&](bool passed,const std::string& stage) {
        report<<(passed?"PASS":"FAIL")<<": "<<stage<<std::endl;ok=passed && ok;
    };
    uMenu menu(tOutput("hud settings test"),false);Rows rows(menu);
    check(menu.NumItems()==17,"HUD menu has sixteen controls including separate brake/rubber values and back");
    // Exercise the same Enter path used by mouse activation and keyboard input.
    for(int index=1;index<menu.NumItems();++index) {
        const Values previous=snapshot();menu.Item(index)->Enter();
        check(snapshot()!=previous,"activate HUD row "+std::to_string(index));
    }
    const Values edited=snapshot();
    std::string error;
    const bool applied=sr_ClassicApplyPreferences(edited,error);
    check(applied,"save edited HUD values"+(error.empty()?std::string():": "+error));
    const tString savedPath=tDirectories::Var().GetReadPath("autoexec.cfg");
    std::ifstream file(static_cast<const char*>(savedPath),std::ios::binary);
    const std::string saved((std::istreambuf_iterator<char>(file)),std::istreambuf_iterator<char>());
    // Windows cannot atomically replace a profile while this reader is open.
    file.close();
    Values persisted;
    std::istringstream lines(saved);std::string line;
    while(std::getline(lines,line)) {
        if(!line.empty() && line.back()=='\r')line.pop_back();
        std::istringstream words(line);std::string key,value;
        if(words>>key && edited.count(key)) {std::getline(words>>std::ws,value);persisted[key]=value;}
    }
    check(persisted==edited,"managed autoexec contains exactly the edited HUD values");
    const auto& conf=tConfItemBase::GetConfItemMap();
    for(const auto& value:before) {
        std::istringstream old(value.second);conf.at(tString(value.first.c_str()))->ReadVal(old);
    }
    check(snapshot()==before,"restore original registered values before reload");
    for(const auto& value:persisted) {
        std::istringstream input(value.second);conf.at(tString(value.first.c_str()))->ReadVal(input);
    }
    check(snapshot()==edited,"reload persisted HUD values through registered config readers");
    const bool restored=sr_ClassicApplyPreferences(before,error);
    check(restored,"restore original profile"+(error.empty()?std::string():": "+error));
    sr_ClassicSaveImportedOverrides();
    report<<(ok?"PASS":"FAIL")
        <<": all HUD menu controls activate, persist through managed overrides, and reload existing configuration fields."<<std::endl;
    if(!ok)std::exit(111);
}
#endif
#endif
