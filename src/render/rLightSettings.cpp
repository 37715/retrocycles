// Interface size and access to original display settings. GPL-2.0-or-later.
#if defined(AA_LIGHT_EDITION) && !defined(DEDICATED)
#include "rLightSettings.h"
#include "uMenu.h"
#include "tConfiguration.h"

float sr_lightHudScale=1.f;
bool sr_lightLegacyUI=false;
static tConfItem<float> hudScale("RETROCYCLES_HUD_SCALE",sr_lightHudScale);
static tSettingItem<float> oldHudScale("DETACHED_HUD_SCALE",sr_lightHudScale);
static tConfItem<bool> legacyUI("RETROCYCLES_LEGACY_UI",sr_lightLegacyUI);

extern uMenu sg_screenMenu;
extern void sr_ClassicImportMenu();
static void originalGraphics() {sg_screenMenu.Enter();}
class LegacyToggle:public uMenuItemSelection<bool> {
public:
    LegacyToggle(uMenu* menu,bool& value):uMenuItemSelection<bool>(menu,tOutput("legacy ui"),tOutput("use the original brake and rubber gauges."),value) {
        NewChoice("off","",false);NewChoice("on","",true);
    }
    void Enter() override {LeftRight(1);}
};

void sr_LightDisplayMenu()
{
    uMenu menu(tOutput("display"),false);
    menu.SetPlainBackground();
    menu.SetCenter(-.52f);
    uMenuItemExit back(&menu,tOutput("back"),tOutput("return to settings."));
    uMenuItemSelection<float> scale(&menu,tOutput("hud meter size"),
                                    tOutput("scale the modern brake and rubber meters."),sr_lightHudScale);
    scale.NewChoice("small","",.75f);
    scale.NewChoice("normal","",1.f);
    scale.NewChoice("large","",1.5f);
    scale.NewChoice("extra large","",2.f);
    uMenuItemFunction original(&menu,tOutput("original graphics"),tOutput("original graphics, resolution and display controls."),originalGraphics);
    LegacyToggle legacy(&menu,sr_lightLegacyUI);
    uMenuItemFunction importOld(&menu,tOutput("import old settings"),
                                tOutput("import supported preferences from an old settings file."),sr_ClassicImportMenu);
    menu.Enter();
}
#endif
