// Test-only native driver. Never linked into a shipped executable.
#include "rScreen.h"
#include "rSysdep.h"
#include "rRender.h"
#include "rSDL.h"
#include "rViewport.h"
#include "uMenu.h"
#include "eTimer.h"
#include "ePlayer.h"
#include "tString.h"
#include "tSysTime.h"
#include <fstream>
#include <vector>
#include <cstdlib>
#include <string>
extern uMenu* aa_testMenu;
extern void aaTestBrowser15();
extern void aaTestServerPointer();
extern void aaTestConsoleKillPipeline();
extern bool se_LightScoresShown();
extern void aaTestClassicHUDOptions();
extern void aaTestClassicBindings();
extern void aaTestClassicImport();
extern void aaTestClassicImportReload();
extern void aaTestClassicImportDialog();
extern uMenu* sg_IngameMenu;
static void cursorCheck() {if(SDL_ShowCursor(SDL_QUERY)!=SDL_DISABLE)std::exit(97);}
static void boundaries() {
    int original=rViewportConfiguration::next_conf_num;
    for(int i=0;i<rViewportConfiguration::s_viewportNumConfigurations;++i) {
        rViewportConfiguration::next_conf_num=i;rViewportConfiguration::UpdateConf();
        if(rViewportConfiguration::CurrentViewportConfiguration()!=rViewportConfiguration::s_viewportConfigurations[i])std::exit(97);
    }
    rViewportConfiguration::next_conf_num=original;rViewportConfiguration::UpdateConf();
    rSysDep::ClearGL();GLfloat color[4];glGetFloatv(GL_COLOR_CLEAR_VALUE,color);
    if(color[0]!=0 || color[1]!=0 || color[2]!=0 || color[3]!=1)std::exit(97);
    aaTestClassicBindings();
    struct TestMenu: uMenu {TestMenu():uMenu(tOutput("cursor test"),false){} using uMenu::HandleEvent;};
    TestMenu menu;uMenuItemFunction item(&menu,tOutput("activate"),tOutput(""),cursorCheck);menu.SetSelected(0);
    bool fullscreen=currentScreensetting.fullscreen;int cursor=SDL_ShowCursor(SDL_QUERY);
    currentScreensetting.fullscreen=true;SDL_ShowCursor(SDL_ENABLE);
    SDL_Event e={};e.type=SDL_KEYDOWN;e.key.keysym.sym=SDLK_RETURN;e.key.keysym.unicode=13;e.key.state=SDL_PRESSED;menu.HandleEvent(e);
    if(SDL_ShowCursor(SDL_QUERY)!=SDL_ENABLE)std::exit(97);
    currentScreensetting.fullscreen=fullscreen;SDL_ShowCursor(cursor);
    std::ofstream("boundary-checks.txt")<<"PASS: all stock viewport layouts, black clear, mouse bindings, fullscreen callback cursor and restoration; GL="<<glGetError()<<"\n";
}
static void frame(const char* name) {
    RenderEnd(true);std::vector<unsigned char> p(sr_screenWidth*sr_screenHeight*3);
    glReadBuffer(GL_BACK);glPixelStorei(GL_PACK_ALIGNMENT,1);glReadPixels(0,0,sr_screenWidth,sr_screenHeight,GL_RGB,GL_UNSIGNED_BYTE,p.data());
    std::ofstream out(std::string(name)+".ppm",std::ios::binary);out<<"P6\n"<<sr_screenWidth<<" "<<sr_screenHeight<<"\n255\n";
    for(int y=sr_screenHeight-1;y>=0;--y)out.write(reinterpret_cast<char*>(p.data()+y*sr_screenWidth*3),sr_screenWidth*3);
}
static void held(SDLKey code,bool down) {SDL_Event e={};e.type=down?SDL_KEYDOWN:SDL_KEYUP;e.key.keysym.sym=code;e.key.state=down?SDL_PRESSED:SDL_RELEASED;e.key.keysym.unicode=Uint16(code);SDL_PushEvent(&e);}
static void key(SDLKey code) {
    SDL_Event e={};e.type=SDL_KEYDOWN;e.key.keysym.sym=code;e.key.state=SDL_PRESSED;if(code<=SDLK_z)e.key.keysym.unicode=Uint16(code);SDL_PushEvent(&e);e.type=SDL_KEYUP;e.key.state=SDL_RELEASED;SDL_PushEvent(&e);
}
static void require(const char* title) {if(!aa_testMenu || tString(aa_testMenu->title)!=title){std::ofstream("smoke-failure.txt")<<"expected menu "<<title<<" actual="<<(aa_testMenu?static_cast<const char*>(tString(aa_testMenu->title)):"none");std::exit(91);}}
static void click(int index) {
    auto item=aa_testMenu->Item(index);if(!item->pointerValid) std::exit(92);
    SDL_Event e={};e.type=SDL_MOUSEBUTTONDOWN;e.button.button=SDL_BUTTON_LEFT;
    e.button.x=Uint16((item->pointerLeft+item->pointerRight+2)*sr_screenWidth/4);
    e.button.y=Uint16((2-item->pointerBottom-item->pointerTop)*sr_screenHeight/4);
    SDL_PushEvent(&e);e.type=SDL_MOUSEBUTTONUP;SDL_PushEvent(&e);
}
void aaTestPresentationFrame() {
    static double started=tRealSysTimeFloat(),last=started;
    static int step=0;static bool busy=false;static GLenum firstError=GL_NO_ERROR;
    if(busy)return;double now=tRealSysTimeFloat();if(now-last<.8)return;last=now;
    if(now-started>35)std::exit(93);
    const char* mode=std::getenv("RETROCYCLES_SMOKE");if(!mode)return;
    if(std::string(mode)!="menus" && (!uMenu::MenuActive() || !aa_testMenu || tString(aa_testMenu->title)!="retrocycles"))return;
    if(std::string(mode)=="browser") {
        busy=true;aaTestServerPointer();aaTestBrowser15();frame("browser");
        std::ofstream("browser-checks.txt")<<"PASS: native search, sorting resets scroll, pointer, filtering and refresh fixtures; GL="<<glGetError()<<"\n";std::exit(0);
    }
    if(std::string(mode)=="stats") {busy=true;aaTestConsoleKillPipeline();std::exit(0);}
    if(std::string(mode)=="import") {busy=true;aaTestClassicImport();std::exit(0);}
    if(std::string(mode)=="import-reload") {busy=true;aaTestClassicImportReload();std::exit(0);}
    if(std::string(mode)=="import-dialog") {busy=true;aaTestClassicImportDialog();std::exit(0);}
    if(std::string(mode)=="boundaries") {busy=true;boundaries();std::exit(0);}
    GLenum error=glGetError();if(error && !firstError) firstError=error;
    std::ofstream("flow-trace.txt",std::ios::app)<<step<<" menu="<<(aa_testMenu?static_cast<const char*>(tString(aa_testMenu->title)):"none")<<" active="<<uMenu::MenuActive()<<" time="<<se_GameTime()<<" GL="<<error<<"\n";
    if(step==0 && (!aa_testMenu || tString(aa_testMenu->title)!="retrocycles")) {frame("startup");return;}
    switch(step) {
    case 0: require("retrocycles");frame("menu");click(2);++step;break;
    case 1: require("settings");frame("settings");click(3);++step;break;
    case 2: {
        static int importStep=0;
        if(importStep==0){require("display");frame("display");aa_testMenu->SetSelected(4);key(SDLK_RETURN);++importStep;}
        else if(importStep==1){require("import old settings");frame("import-menu");key(SDLK_ESCAPE);++importStep;}
        else {require("display");aa_testMenu->SetSelected(2);key(SDLK_RETURN);++step;}
        break;
    }
    case 3: frame("original-graphics");key(SDLK_ESCAPE);++step;break;
    case 4: require("display");key(SDLK_ESCAPE);++step;break;
    case 5: require("settings");key(SDLK_ESCAPE);++step;break;
    case 6: require("retrocycles");aa_testMenu->SetSelected(3);key(SDLK_RETURN);++step;break;
    case 7: require("play");frame("play");aa_testMenu->SetSelected(1);key(SDLK_RETURN);++step;break;
    case 8:
        // Hidden automated windows can lose OS focus. Clear only that pause
        // source in the test driver; production retains stock focus behavior.
        se_PauseGameTimer(false,eTIMER_PAUSE_INACTIVE);
        if(!uMenu::MenuActive() && se_GameTime()>1) {frame("gameplay");aaTestClassicHUDOptions();held(SDLK_TAB,true);++step;}
        break;
    case 9: if(!se_LightScoresShown())std::exit(95);frame("scoreboard");held(SDLK_TAB,false);key(SDLK_ESCAPE);++step;break;
    case 10: require("take a breath");if(sg_IngameMenu!=aa_testMenu)std::exit(98);frame("pause");aa_testMenu->SetSelected(0);key(SDLK_RETURN);++step;break;
    case 11: if(!aa_testMenu || sg_IngameMenu!=aa_testMenu)std::exit(98);frame("match-options");key(SDLK_ESCAPE);++step;break;
    case 12: require("take a breath");if(sg_IngameMenu!=aa_testMenu)std::exit(98);key(SDLK_ESCAPE);++step;break;
    case 13:
        if(uMenu::MenuActive())std::exit(94);frame("resumed");
        if(std::getenv("RETROCYCLES_SMOKE_QUIT_IN_GAME")) {
            if(firstError)std::exit(99);
            std::ofstream("quit-in-game-checks.txt")<<"PASS: in-game quick-exit requested after menu and HUD checks; GL=0\n";
            uMenu::quickexit=uMenu::QuickExit_Total;step=17;break;
        }
        key(SDLK_ESCAPE);++step;break;
    case 14: require("take a breath");aa_testMenu->SetSelected(1);key(SDLK_RETURN);++step;break;
    case 15: require("play");key(SDLK_ESCAPE);++step;break;
    case 16: require("retrocycles");
        if(firstError)std::exit(99);
        std::ofstream("menu-game-checks.txt")<<"PASS: pointer settings/display, stock graphics menu, play/practice, original game with HUD, scoreboard, pause/match-options/resume, leave match and normal quit; GL="<<glGetError()<<"\n";
        aa_testMenu->SetSelected(0);key(SDLK_RETURN);++step;break;
    }
}
