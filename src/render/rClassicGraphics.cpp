// Original renderer appearance controls. GPL-2.0-or-later.
#if defined(AA_LIGHT_EDITION) && !defined(DEDICATED)
#include "rLightSettings.h"
#include "rClassicPresets.h"
#include "rScreen.h"
#include "rTexture.h"
#include "uMenu.h"
#include <functional>
namespace {
using Values=std::map<std::string,std::string>;
Values appearance() {
    return {{"FLOOR_DETAIL",std::to_string(sr_floorDetail)},
        {"TEXTURE_MODE_0",std::to_string(rTextureGroups::TextureMode[rTextureGroups::TEX_FLOOR])},
        {"TEXTURE_MODE_2",std::to_string(rTextureGroups::TextureMode[rTextureGroups::TEX_OBJ])}};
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
    int floor=sr_floorDetail<rFLOOR_TEXTURE?sr_floorDetail:(rTextureGroups::TextureMode[rTextureGroups::TEX_FLOOR]<0?4:sr_floorDetail);
    int bike=rTextureGroups::TextureMode[rTextureGroups::TEX_OBJ]>=0?1:0;
    uMenu menu(tOutput("graphics"),false);menu.SetPlainBackground();menu.SetCenter(-.60f);menu.SetTop(.43f);menu.SetRowSpacing(.12f);
    uMenuItemExit back(&menu,tOutput("back"),tOutput("return to visuals."));
    Appearance bikes(&menu,"bike finish","solid colour or the original bike texture.",bike,[&](int value){rTextureGroups::TextureMode[rTextureGroups::TEX_OBJ]=value?bikeFilter:-1;});
    bikes.NewChoice("solid","",0);bikes.NewChoice("textured","",1);
    Appearance floors(&menu,"floor style","choose a clear floor, grid, solid colour or texture.",floor,[&](int value){
        sr_floorDetail=value==4?rFLOOR_TEXTURE:value;
        if(value>=2)rTextureGroups::TextureMode[rTextureGroups::TEX_FLOOR]=value==4?-1:floorFilter;
    });
    floors.NewChoice("clear","",rFLOOR_OFF);floors.NewChoice("grid","",rFLOOR_GRID);
    floors.NewChoice("textured","",rFLOOR_TEXTURE);floors.NewChoice("layered","",rFLOOR_TWOTEXTURE);floors.NewChoice("solid","",4);
    uMenuItemFunction walls(&menu,tOutput("wall presets"),tOutput("preview and choose a wall finish."),sr_ClassicWallPresets);
    menu.Enter();
    Values changed;for(const auto& entry:appearance())if(entry.second!=before.at(entry.first))changed.insert(entry);
    std::string error;
    if(!changed.empty() && !sr_ClassicApplyPreferences(changed,error))uMenu::Message(tOutput("could not save graphics"),tOutput(error.c_str()));
}
#endif
