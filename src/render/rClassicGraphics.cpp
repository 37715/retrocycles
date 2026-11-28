// Original renderer appearance controls. GPL-2.0-or-later.
#if defined(AA_LIGHT_EDITION) && !defined(DEDICATED)
#include "rLightSettings.h"
#include "rClassicPresets.h"
#include "rScreen.h"
#include "rTexture.h"
#include "uMenu.h"
#include <functional>
#ifdef AA_TEST_DRIVER
#include <fstream>
#include <cstdlib>
#endif
namespace {
using Values=std::map<std::string,std::string>;
Values appearance() {
    return {{"FLOOR_DETAIL",std::to_string(sr_floorDetail)},
        {"TEXTURE_MODE_0",std::to_string(rTextureGroups::TextureMode[rTextureGroups::TEX_FLOOR])},
        {"TEXTURE_MODE_2",std::to_string(rTextureGroups::TextureMode[rTextureGroups::TEX_OBJ])}};
}
void applyFloor(int choice,int filter) {
    sr_floorDetail=choice?rFLOOR_TEXTURE:rFLOOR_OFF;
    if(choice)rTextureGroups::TextureMode[rTextureGroups::TEX_FLOOR]=filter;
}
class Appearance:public uMenuItemSelection<int> {
    std::function<void(int)> change;
public:
    Appearance(uMenu* menu,const char* label,const char* help,int& value,std::function<void(int)> update)
        :uMenuItemSelection<int>(menu,tOutput(label),tOutput(help),value),change(std::move(update)){}
    void LeftRight(int direction) override {
        uMenuItemSelection<int>::LeftRight(direction);change(*target);
        rITexture::UnloadAll();
    }
};
}
void sr_ClassicGraphicsMenu() {
    const auto before=appearance();
    const int floorFilter=rTextureGroups::TextureMode[rTextureGroups::TEX_FLOOR]>0?rTextureGroups::TextureMode[rTextureGroups::TEX_FLOOR]:GL_LINEAR_MIPMAP_LINEAR;
    const int bikeFilter=rTextureGroups::TextureMode[rTextureGroups::TEX_OBJ]>0?rTextureGroups::TextureMode[rTextureGroups::TEX_OBJ]:GL_LINEAR_MIPMAP_LINEAR;
    int floor=sr_floorDetail==rFLOOR_OFF?0:1;
    int bike=rTextureGroups::TextureMode[rTextureGroups::TEX_OBJ]>=0?1:0;
    uMenu menu(tOutput("graphics"),false);menu.SetPlainBackground();menu.SetCenter(-.60f);menu.SetTop(.43f);menu.SetRowSpacing(.078f);
    uMenuItemExit back(&menu,tOutput("back"),tOutput("return to visuals."));
    Appearance bikes(&menu,"bike finish","solid colour or the original bike texture.",bike,[&](int value){rTextureGroups::TextureMode[rTextureGroups::TEX_OBJ]=value?bikeFilter:-1;});
    bikes.NewChoice("solid","",0);bikes.NewChoice("textured","",1);
    Appearance floors(&menu,"floor style","clear black floor or the original textured grid.",floor,[&](int value){applyFloor(value,floorFilter);});
    floors.NewChoice("clear","",0);floors.NewChoice("textured","",1);
    uMenuItemFunction walls(&menu,tOutput("wall presets"),tOutput("preview and choose a wall finish."),sr_ClassicWallPresets);
    menu.Enter();
    Values changed;for(const auto& entry:appearance())if(entry.second!=before.at(entry.first))changed.insert(entry);
    std::string error;
    if(!changed.empty() && !sr_ClassicApplyPreferences(changed,error))uMenu::Message(tOutput("could not save graphics"),tOutput(error.c_str()));
}
#ifdef AA_TEST_DRIVER
void aaTestClassicFloorChoices() {
    const int oldDetail=sr_floorDetail,oldFilter=rTextureGroups::TextureMode[rTextureGroups::TEX_FLOOR];
    bool ok=true;
    for(int detail=0;detail<=3;++detail)for(int filter:{-1,GL_NEAREST,GL_LINEAR_MIPMAP_LINEAR}) {
        sr_floorDetail=detail;rTextureGroups::TextureMode[rTextureGroups::TEX_FLOOR]=filter;
        const int restored=filter>0?filter:GL_LINEAR_MIPMAP_LINEAR;
        applyFloor(0,restored);ok=ok && sr_floorDetail==rFLOOR_OFF;
        applyFloor(1,restored);ok=ok && sr_floorDetail==rFLOOR_TEXTURE && rTextureGroups::TextureMode[rTextureGroups::TEX_FLOOR]==restored;
    }
    sr_floorDetail=oldDetail;rTextureGroups::TextureMode[rTextureGroups::TEX_FLOOR]=oldFilter;
    std::ofstream("floor-choice-checks.txt")<<(ok?"PASS":"FAIL")<<": clear disables floor; textured restores original textured grid and filtering from every imported mode.\n";
    if(!ok)std::exit(112);
}
#endif
#endif
