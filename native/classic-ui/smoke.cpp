// Test-only native driver. Never linked into a shipped executable.
#include "rScreen.h"
#include "rSysdep.h"
#include "rRender.h"
#include "rSDL.h"
#include "rViewport.h"
#include "rLightSettings.h"
#include "rLightUI.h"
#include "rClassicAudio.h"
#include "rTexture.h"
#include "uMenu.h"
#include "eTimer.h"
#include "ePlayer.h"
#include "tString.h"
#include "tSysTime.h"
#include "personal/service.h"
void aaTestPersonalLayout(uMenu* menu);
#include <fstream>
#include <vector>
#include <cstdlib>
#include <string>
extern uMenu* aa_testMenu;
extern void aaTestBrowser15();
extern void aaTestMenuReplayTime(double);
extern void aaTestClassicTurnInput17();
extern void aaTestTeamScoreboard();
extern void aaTestServerPointer();
extern void aaTestConsoleKillPipeline();
extern bool se_LightScoresShown();
extern void aaTestClassicHUDOptions();
extern void aaTestClassicMenuLayout();
extern void aaTestMenuDetails();
extern void aaTestClassicHelp();
extern void aaTestClassicImportPreview();
extern void aaTestClassicAudio();
extern void aaTestClassicFloorChoices();
extern void aaTestClassicPreviewCache();
extern void aaTestCapturePresetGallery();
extern void aaTestClassicCameraPointer();
extern void aaTestClassicCameraPresetState(int);
extern void aaTestClassicPresets();
extern void aaTestClassicBindings();
extern void aaTestClassicImport();
extern void aaTestClassicImportReload();
extern void aaTestClassicImportDialog();
extern void aaTestClassicLiveFov();
extern void aaTestRetroMute();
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
    // Generic mouse choices, including wrap at each endpoint.
    TestMenu choices;int number=0,selection=0;REAL real=0;
    uMenuItemInt integer(&choices,tOutput("integer"),tOutput(""),number,0,2,1);
    uMenuItemReal decimal(&choices,tOutput("decimal"),tOutput(""),real,0,1,.5);
    uMenuItemSelection<int> select(&choices,tOutput("selection"),tOutput(""),selection);
    select.NewChoice("one","",0);select.NewChoice("two","",1);
    for(int index=0;index<3;++index) {
        for(int j=0;j<3;++j)choices.Item(j)->pointerValid=false;
        choices.Item(index)->PointerBounds(-.5f,-.1f,.5f,.1f);
        SDL_Event click={};click.type=SDL_MOUSEBUTTONDOWN;click.button.button=SDL_BUTTON_LEFT;
        click.button.x=sr_screenWidth/2;click.button.y=sr_screenHeight/2;
        int count=index==2?2:3;
        for(int n=0;n<count;++n){choices.HandleEvent(click);SDL_Event up=click;up.type=SDL_MOUSEBUTTONUP;choices.HandleEvent(up);
            if(n==0 && (index==2?selection!=1:index==1?real!=.5:number!=1))std::exit(97);}
    }
    if(number!=0 || real!=0 || selection!=0)std::exit(97);
    std::ofstream("boundary-checks.txt")<<"PASS: all stock viewport layouts, black clear, mouse bindings, fullscreen callback cursor, mouse choice/int/real cycling and wrap; GL="<<glGetError()<<"\n";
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
static void require(const char* title,int rows=-1) {
    if(aa_testMenu && tString(aa_testMenu->title)==title && (rows<0 || aa_testMenu->NumItems()==rows))return;
    std::ofstream("smoke-failure.txt")<<"expected menu "<<title<<" rows="<<rows
        <<" actual="<<(aa_testMenu?static_cast<const char*>(tString(aa_testMenu->title)):"none")
        <<" rows="<<(aa_testMenu?aa_testMenu->NumItems():0)<<'\n';
    std::exit(91);
}
static void activate(int index) {
    aa_testMenu->SetSelected(index);
    key(SDLK_RETURN);
}
static double galleryQueued=0;
static int galleryWaitSwaps=0;
void aaTestAfterSwap() {
    if(galleryWaitSwaps && --galleryWaitSwaps==0)
        std::ofstream("preset-input-checks.txt",std::ios::app)<<"mouse enqueue to displayed next frame: "<<(tRealSysTimeFloat()-galleryQueued)*1000<<" ms\n";
}
static void click(int index) {
    if(aa_testMenu && index>=2 && (tString(aa_testMenu->title)=="camera presets" || tString(aa_testMenu->title)=="wall presets")) {
        galleryQueued=tRealSysTimeFloat();galleryWaitSwaps=2;
    }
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
    if(now-started>45)std::exit(93);
    const char* mode=std::getenv("RETROCYCLES_SMOKE");if(!mode)return;
    if(std::string(mode)!="personal" && std::string(mode)!="hud-readouts" && std::string(mode)!="menus" && std::string(mode)!="preset-menus" && std::string(mode)!="capture-presets" && std::string(mode)!="camera-live" && std::string(mode)!="hud-menus" && std::string(mode)!="help-menus" && std::string(mode)!="font-menus" && (!uMenu::MenuActive() || !aa_testMenu || tString(aa_testMenu->title)!="retrocycles"))return;
    if(std::string(mode)=="personal") {
        if(step==0 && (!uMenu::MenuActive() || !aa_testMenu || tString(aa_testMenu->title)!="retrocycles"))return;
        aaTestPersonalLayout(aa_testMenu);
        const GLenum personalError=glGetError();
        std::ofstream("personal-gl-checks.txt",std::ios::app)<<"step="<<step<<" GL="<<personalError<<"\n";
        if(step>0 && personalError && !firstError)firstError=personalError;
        switch(step++) {
        case 0: {
            require("retrocycles",6);
            frame("personal-home");
            GLint limit=0;glGetIntegerv(GL_MAX_TEXTURE_SIZE,&limit);
            std::ofstream("personal-resolution-checks.txt")<<sr_screenWidth<<" x "<<sr_screenHeight<<"\nrenderer="<<glGetString(GL_RENDERER)<<"\nmax texture="<<limit<<"\n";
            if(const char* width=std::getenv("RETROCYCLES_SMOKE_WIDTH"))if(sr_screenWidth!=std::atoi(width))std::exit(121);
            if(const char* height=std::getenv("RETROCYCLES_SMOKE_HEIGHT"))if(sr_screenHeight!=std::atoi(height))std::exit(122);
            key(SDLK_TAB);break;
        }
        case 1:frame("personal-account-focus");key(SDLK_RETURN);break;
        case 2:require("personal",1);frame("personal-sign-in");key(SDLK_ESCAPE);break;
        case 3:require("retrocycles",6);activate(3);break;
        case 4:require("leaderboards",4);frame("personal-mode-menu");activate(3);break;
        case 5: {
            require("personal",1);auto& data=rclPersonal::service();
            data.leaderboard.mode="tst";data.leaderboard.page=0;data.leaderboard.total=42;data.leaderboard.year=2026;
            data.leaderboard.players.clear();
            const char* tiers[]={"legend","master","diamond","platinum","gold","silver","bronze"};
            const char* names[]={"test rider alpha","test rider bravo","test rider charlie","test rider delta","test rider echo","test rider foxtrot","test rider golf","test rider hotel","test rider india","test rider juliet"};
            for(int i=0;i<10;++i) {
                rclPersonal::Player row;row.position=std::to_string(i+1);row.name=names[i];row.slug="fixture-"+std::to_string(i);row.rating=std::to_string(92-i*7);row.rank=std::string(tiers[std::min(i,6)])+" II";row.matches=std::to_string(182-i*11);
                row.stats.tier=tiers[std::min(i,6)];row.stats.flag=i%2?"US":"GB";row.stats.kd=std::to_string(1.8-i*.12);row.stats.winRate=std::to_string(56-i*3);row.stats.wins="28";row.stats.losses="22";row.stats.places={28,10,7,5};row.stats.form={12,-4,0,18,-7};data.leaderboard.players.push_back(row);
            }
            data.boardLoading=false;data.boardError.clear();break;
        }
        case 6:frame("personal-leaderboard");key(SDLK_TAB);key(SDLK_RETURN);break;
        case 7: {
            require("personal",1);auto& data=rclPersonal::service();
            auto& profile=data.publicProfile;profile.name="test rider alpha";profile.slug="fixture-0";profile.flag="GB";profile.year=2026;profile.honoursState="ready";profile.honourCount=3;
            profile.honours={{"Team Sumo Tournament 40","2026-11-01","test team","tst"},{"Ladle 220","2026-10-04","test team","ladle"},{"Sumo Bar Tournament 12","2026-09-20","test team","sbt"}};
            int i=0;for(const char* mode:{"tst","sumobar","fortress"}) {
                auto& rank=profile.ratings[mode];rank.state="ready";rank.tier=i==0?"diamond":i==1?"gold":"master";rank.label=i==0?"Diamond II":i==1?"Gold I":"Master";rank.rating=std::to_string(78-i*12);rank.unit="rp";rank.position=std::to_string(12+i*9);rank.matches=std::to_string(182-i*47);
                auto& stats=profile.stats[mode];stats.tier=rank.tier;stats.kd="1.42";stats.winRate="42.6";stats.wins="78";stats.losses="105";stats.net="23.7";stats.last="2026-12-07";stats.form={12,-4,0,18,-7,14};stats.places={78,42,37,26};profile.history[mode]="ready";
                for(int j=0;j<10;++j)profile.matches.push_back({mode,"match-"+std::to_string(j),"2026-12-0"+std::to_string(7-j/2),j%3==0?"1":j%3==1?"2":"4",std::to_string(164-j*11),j%3==0?"14":j%3==1?"4":"-8","Frankfurt / RCL pickup",rank.label});
                ++i;
            }
            data.publicSlug="fixture-0";data.playerLoading=false;data.playerError.clear();break;
        }
        case 8:frame("personal-public-profile");key(SDLK_RETURN);break;
        case 9:require("personal",1);frame("personal-performance");key(SDLK_RETURN);break;
        case 10:require("personal",1);frame("personal-history");key(SDLK_ESCAPE);break;
        case 11:require("personal",1);key(SDLK_ESCAPE);break;
        case 12:require("personal",1);key(SDLK_TAB);key(SDLK_TAB);key(SDLK_TAB);key(SDLK_RETURN);break;
        case 13:require("personal",1);frame("personal-honours");key(SDLK_ESCAPE);break;
        case 14:require("personal",1);key(SDLK_ESCAPE);break;
        case 15:require("personal",1);key(SDLK_ESCAPE);break;
        case 16:require("leaderboards",4);key(SDLK_ESCAPE);break;
        case 17:require("retrocycles",6);activate(4);break;
        case 18: {
            auto& data=rclPersonal::service();data.profile=data.publicProfile;data.profile.name="test player";data.connected=true;data.profileLoading=false;break;
        }
        case 19:require("personal",1);frame("personal-profile");key(SDLK_TAB);key(SDLK_TAB);key(SDLK_TAB);key(SDLK_TAB);key(SDLK_RETURN);break;
        case 20:require("match history",4);frame("personal-history-menu");activate(3);break;
        case 21:require("personal",1);rclPersonal::service().profile.matches.clear();break;
        case 22:frame("personal-history-empty");key(SDLK_ESCAPE);break;
        case 23:require("match history",4);key(SDLK_ESCAPE);break;
        case 24:require("personal",1);key(SDLK_ESCAPE);break;
        case 25:require("retrocycles",6);
            if(firstError || glGetError()!=GL_NO_ERROR)std::exit(120);
            std::ofstream("personal-checks.txt")<<"PASS: original home, sign-in, rich leaderboard, public and own profiles, performance, honours, filled/empty history nested keyboard Back, control bounds and pointer focus; GL=0\n";
            std::exit(0);
        }
        return;
    }
    if(std::string(mode)=="replay") {
        const double times[]={6,20,35.5,38.8,.05};
        const char* names[]={"replay-06","replay-20","replay-35","replay-fade","replay-start"};
        if(step>0)frame(names[step-1]);
        if(step==5) {
            if(glGetError()!=GL_NO_ERROR)std::exit(120);
            std::ofstream("replay-checks.txt")<<"PASS: recorded match frames, ring and loop captured; GL=0\n";
            std::exit(0);
        }
        aaTestMenuReplayTime(times[step++]);return;
    }
    if(std::string(mode)=="brand") {
        // Read the actual backbuffer at the home title and loading label.
        auto lime=[](float left,float bottom,float right,float top) {
            int width=int((right-left)*sr_screenWidth), height=int((top-bottom)*sr_screenHeight);
            std::vector<unsigned char> pixels(width*height*3);
            RenderEnd(true); glReadBuffer(GL_BACK); glPixelStorei(GL_PACK_ALIGNMENT,1);
            glReadPixels(int(left*sr_screenWidth),int(bottom*sr_screenHeight),width,height,GL_RGB,GL_UNSIGNED_BYTE,pixels.data());
            unsigned count=0;
            for(size_t i=0;i<pixels.size();i+=3)
                if(pixels[i]>20 && pixels[i+1]>20 && pixels[i+2]<pixels[i]*.82f) ++count;
            return count;
        };
        static double first=0;
        if(!step) {
            if(now-started<1.5) return;
            frame("home");
            if(lime(.52f,.10f,.95f,.60f)<60 || lime(.08f,.42f,.26f,.60f)<10) std::exit(116);
            first=now; ++step; return;
        }
        if(now-first<7.6) return;
        frame("home-trail");
        if(lime(.52f,.10f,.95f,.60f)<60) std::exit(117);
        busy=true;
        sr_LightLoadingBegin("connecting");
        sr_LightPresentationFrameEnd();
        sr_LightPresentation();
        frame("connection");
        if(lime(.20f,.41f,.70f,.60f)<10 || glGetError()!=GL_NO_ERROR) std::exit(118);
        sr_LightLoadingCancel();
        if(!sr_LightLoadingCanceled()) std::exit(119);
        sr_LightLoadingEnd();
        std::ofstream("brand-checks.txt")<<"PASS: flat maze artwork, focus, connection trail, cancellation and GL state\n";
        std::exit(0);
    }
    if(std::string(mode)=="turn-input") {busy=true;aaTestClassicTurnInput17();std::exit(0);}
    if(std::string(mode)=="scoreboard") {busy=true;aaTestTeamScoreboard();frame("scoreboard-teams");std::exit(0);}
    if(std::string(mode)=="browser") {
        busy=true;aaTestServerPointer();aaTestBrowser15();frame("browser");
        std::ofstream("browser-checks.txt")<<"PASS: real menu initial/async discovery follows top; manual navigation stays selected; favorites serialize by address/port, survive omission, toggle without joining, stay first under all sorts; score controls removed; search/pointer/refresh; GL="<<glGetError()<<"\n";std::exit(0);
    }
    if(std::string(mode)=="font-reload") {
        const bool ok=sr_ClassicMenuTextHeight()==.050f;
        std::ofstream("font-reload-checks.txt")<<(ok?"PASS":"FAIL")<<": font size selected in the real menu survived a process restart.\n";std::exit(ok?0:115);
    }
    if(std::string(mode)=="hud-values") {busy=true;aaTestClassicHUDSettings();std::exit(0);}
    if(std::string(mode)=="menu-details") {busy=true;aaTestMenuDetails();std::exit(0);}
    if(std::string(mode)=="menu-layout") {busy=true;aaTestClassicMenuLayout();std::exit(0);}
    if(std::string(mode)=="audio") {busy=true;aaTestClassicAudio();std::exit(0);}
    if(std::string(mode)=="preview-cache") {busy=true;aaTestClassicPreviewCache();std::exit(0);}
    if(std::string(mode)=="presets") {busy=true;aaTestClassicPresets();std::exit(0);}
    if(std::string(mode)=="stats") {busy=true;aaTestConsoleKillPipeline();std::exit(0);}
    if(std::string(mode)=="import") {busy=true;aaTestClassicImport();std::exit(0);}
    if(std::string(mode)=="import-reload") {busy=true;aaTestClassicImportReload();std::exit(0);}
    if(std::string(mode)=="import-dialog") {busy=true;aaTestClassicImportDialog();std::exit(0);}
    if(std::string(mode)=="boundaries") {busy=true;boundaries();std::exit(0);}
    GLenum error=glGetError();if(error && !firstError) firstError=error;
    std::ofstream("flow-trace.txt",std::ios::app)<<step<<" menu="<<(aa_testMenu?static_cast<const char*>(tString(aa_testMenu->title)):"none")<<" active="<<uMenu::MenuActive()<<" time="<<se_GameTime()<<" GL="<<error<<"\n";
    if(step==0 && (!aa_testMenu || tString(aa_testMenu->title)!="retrocycles")) {frame("startup");return;}
    if(std::string(mode)=="font-menus") {
        switch(step) {
        case 0:require("retrocycles",6);if(sr_ClassicMenuTextHeight()!=.078f)std::exit(115);activate(2);break;
        case 1:require("settings",4);frame("settings-normal");activate(2);break;
        case 2:require("visuals",5);activate(4);break;
        case 3:require("display",7);frame("font-normal");click(2);break;
        case 4:require("display",7);if(sr_ClassicMenuTextHeight()!=.050f)std::exit(115);frame("font-small");activate(0);break;
        case 5:require("visuals",5);activate(3);break;
        case 6:require("camera setup",9);frame("camera-small");activate(1);break;
        case 7:require("hud settings",17);frame("hud-small");click(0);break;
        case 8:require("camera setup",9);activate(0);break;
        case 9:require("visuals",5);activate(0);break;
        case 10:require("settings",4);activate(0);break;
        case 11:require("retrocycles",6);
            if(firstError || glGetError())std::exit(99);
            std::ofstream("font-menu-checks.txt")<<"PASS: default normal font, clicked small choice changes immediately, compact rows and back routes; GL=0\n";
            activate(0);break;
        }++step;return;
    }
    if(std::string(mode)=="help-menus") {
        switch(step) {
        case 0:require("retrocycles",6);aaTestClassicHelp();frame("home-spacing");activate(1);break;
        case 1:require("how to play",6);frame("help-speed");click(4);break;
        case 2:require("how to play",6);frame("help-turning");click(3);break;
        case 3:require("how to play",6);frame("help-rubber");click(2);break;
        case 4:require("how to play",6);click(1);break;
        case 5:require("how to play",6);frame("help-links");click(0);break;
        case 6:require("retrocycles",6);activate(1);break;
        case 7:require("how to play",6);key(SDLK_ESCAPE);break;
        case 8:require("retrocycles",6);
            if(firstError || glGetError())std::exit(99);
            std::ofstream("help-menu-checks.txt")<<"PASS: three illustrated guides, no player controls, fixed web links, clickable Back and Escape return; GL=0\n";
            activate(0);break;
        }++step;return;
    }
    if(std::string(mode)=="hud-readouts") {
        switch(step) {
        case 0:require("retrocycles",6);activate(5);break;
        case 1:require("play",3);activate(1);break;
        case 2:
            se_PauseGameTimer(false,eTIMER_PAUSE_INACTIVE);
            if(uMenu::MenuActive() || se_GameTime()<=.1)return;
            aaTestClassicHUDOptions();sr_classicShowRubberValue=sr_classicShowBrakeValue=true;break;
        case 3:frame("hud-values-modern");sr_lightLegacyUI=true;break;
        case 4:frame("hud-values-legacy");sr_lightLegacyUI=false;sr_classicShowRubberValue=sr_classicShowBrakeValue=false;key(SDLK_ESCAPE);break;
        case 5:require("menu",5);activate(0);break;
        case 6:require("play",3);activate(0);break;
        case 7:require("retrocycles",6);activate(0);break;
        }++step;return;
    }
    if(std::string(mode)=="hud-menus") {
        switch(step) {
        case 0:require("retrocycles",6);activate(2);break;
        case 1:require("settings",4);activate(2);break;
        case 2:require("visuals",5);activate(3);break;
        case 3:require("camera setup",9);frame("camera-setup");click(1);break;
        case 4:require("hud settings",17);frame("hud-settings");activate(1);break;
        case 5:require("hud settings",17);frame("hud-settings-bottom");activate(1);break;
        case 6:require("hud settings",17);click(0);break;
        case 7:require("camera setup",9);click(0);break;
        case 8:require("visuals",5);activate(0);break;
        case 9:require("settings",4);activate(3);break;
        case 10:require("player & controls",5);activate(1);break;
        case 11:require("binds");frame("binds-top");aa_testMenu->SetSelected(1);break;
        case 12:require("binds");frame("binds-bottom");aa_testMenu->SetSelected(aa_testMenu->NumItems()/2);break;
        case 13:require("binds");frame("binds-middle");click(0);break;
        case 14:require("player & controls",5);activate(0);break;
        case 15:require("settings",4);activate(0);break;
        case 16:require("retrocycles",6);++step;aaTestClassicImportPreview();return;
        case 17:require("select settings",7);frame("import-selection");click(0);break;
        case 18:require("retrocycles",6);
            if(firstError || glGetError())std::exit(99);
            std::ofstream("hud-menu-checks.txt")<<"PASS: camera HUD settings, mouse toggles and pinned Back in actual binds at top/middle/bottom; import selection footer; GL=0\n";
            activate(0);break;
        }++step;return;
    }
    if(std::string(mode)=="camera-live") {
        switch(step) {
        case 0:require("retrocycles",6);activate(5);break;
        case 1:require("play",3);activate(1);break;
        case 2:se_PauseGameTimer(false,eTIMER_PAUSE_INACTIVE);if(uMenu::MenuActive() || se_GameTime()<=.1)return;aaTestClassicCameraPresetState(0);key(SDLK_ESCAPE);break;
        case 3:require("menu",5);activate(3);break;
        case 4:require("settings",4);activate(2);break;
        case 5:require("visuals",5);activate(3);break;
        case 6:require("camera setup");activate(aa_testMenu->NumItems()-1);break;
        case 7:require("camera presets",7);activate(4);break;
        case 8:require("camera presets",7);activate(1);break;
        case 9:aaTestClassicCameraPresetState(1);activate(0);break;
        case 10:require("camera setup");aaTestClassicCameraPresetState(2);activate(0);break;
        case 11:require("visuals",5);aaTestClassicCameraPresetState(3);activate(0);break;
        case 12:require("settings",4);activate(0);break;
        case 13:require("menu",5);activate(0);break;
        case 14:require("play",3);activate(0);break;
        case 15:require("retrocycles",6);activate(0);break;
        }++step;return;
    }
    if(std::string(mode)=="capture-presets") {
        if(step==0){require("retrocycles",6);activate(5);++step;}
        else if(step==1){require("play",3);activate(1);++step;}
        else {se_PauseGameTimer(false,eTIMER_PAUSE_INACTIVE);if(!uMenu::MenuActive() && se_GameTime()>.1){busy=true;aaTestCapturePresetGallery();std::exit(0);}}
        return;
    }
    if(std::string(mode)=="preset-menus") {
        switch(step) {
        case 0:require("retrocycles",6);activate(2);break;
        case 1:require("settings",4);activate(2);break;
        case 2:require("visuals",5);activate(3);break;
        case 3:require("camera setup",9);activate(8);break;
        case 4:require("camera presets",7);frame("camera-legacy");click(5);break;
        case 5:require("camera presets",7);frame("camera-balanced");click(4);break;
        case 6:require("camera presets",7);frame("camera-elevated");click(3);break;
        case 7:require("camera presets",7);frame("camera-fixed");click(2);break;
        case 8:require("camera presets",7);frame("camera-adaptive");activate(0);break;
        case 9:require("camera setup",9);activate(0);break;
        case 10:require("visuals",5);activate(2);break;
        case 11:require("graphics",4);activate(3);break;
        case 12:require("wall presets",6);frame("wall-legacy");click(4);break;
        case 13:require("wall presets",6);frame("wall-glass");click(3);break;
        case 14:require("wall presets",6);frame("wall-smooth");click(2);break;
        case 15:require("wall presets",6);frame("wall-neon");click(1);break;
        case 16:require("wall presets",6);frame("wall-current");activate(0);break;
        case 17:require("graphics",4);activate(0);break;
        case 18:require("visuals",5);activate(0);break;
        case 19:require("settings",4);activate(0);break;
        case 20:require("retrocycles",6);
            if(firstError || glGetError())std::exit(99);
            std::ofstream("preset-menu-checks.txt")<<"PASS: camera and wall previews through visuals, every choice, back routes; GL=0\n";
            std::exit(0);
        }
        ++step;return;
    }
    static int originalSound=0;
    static int originalFps=0,originalBike=0;
    switch(step) {
    case 0: require("retrocycles",6);aaTestRetroMute();frame("menu");click(2);++step;break;
    case 1: require("settings",4);frame("settings");originalSound=sr_ClassicSoundMode();click(1);++step;break;
    case 2: require("settings",4);if(sr_ClassicSoundMode()!=(originalSound+1)%3)std::exit(105);click(1);++step;break;
    case 3: require("settings",4);if(sr_ClassicSoundMode()!=(originalSound+2)%3)std::exit(105);click(1);++step;break;
    case 4: require("settings",4);if(sr_ClassicSoundMode()!=originalSound)std::exit(105);click(3);++step;break;
    case 5: require("player & controls",5);frame("player-controls");activate(3);++step;break;
    case 6: require("colours",4);frame("colours");activate(0);++step;break;
    case 7: require("player & controls",5);activate(0);++step;break;
    case 8: require("settings",4);click(2);++step;break;
    case 9: require("visuals",5);frame("visuals");click(4);++step;break;
    case 10: require("display",7);frame("display");originalFps=sr_maxFPS;activate(3);++step;break;
    case 11: require("display",7);if(sr_maxFPS!=originalFps)std::exit(96);activate(1);++step;break;
    case 12: require("display",7);if(sr_maxFPS==originalFps)std::exit(96);sr_maxFPS=originalFps;activate(0);++step;break;
    case 13: require("visuals",5);activate(3);++step;break;
    case 14: require("camera setup",9);frame("camera-setup");activate(0);++step;break;
    case 15: require("visuals",5);activate(2);++step;break;
    case 16: require("graphics",4);aaTestClassicFloorChoices();frame("graphics");originalBike=rTextureGroups::TextureMode[rTextureGroups::TEX_OBJ];activate(1);++step;break;
    case 17: require("graphics",4);if(rTextureGroups::TextureMode[rTextureGroups::TEX_OBJ]==originalBike)std::exit(109);activate(1);++step;break;
    case 18: require("graphics",4);if(rTextureGroups::TextureMode[rTextureGroups::TEX_OBJ]!=originalBike)std::exit(109);activate(0);++step;break;
    case 19: require("visuals",5);activate(1);++step;break;
    case 20: require("import settings",3);frame("import-menu");activate(0);++step;break;
    case 21: require("visuals",5);activate(0);++step;break;
    case 22: require("settings",4);activate(0);++step;break;
    case 23: require("retrocycles",6);activate(5);++step;break;
    case 24: require("play",3);frame("play");activate(1);++step;break;
    case 25:
        se_PauseGameTimer(false,eTIMER_PAUSE_INACTIVE);
        if(!uMenu::MenuActive() && se_GameTime()>.1) {
            frame("gameplay");aaTestClassicHUDOptions();aaTestClassicLiveFov();aaTestClassicCameraPointer();
            if(std::getenv("RETROCYCLES_TURN_TRACE")) key(SDLK_LEFT);
            held(SDLK_TAB,true);++step;
        }
        break;
    case 26: if(!se_LightScoresShown())std::exit(95);frame("scoreboard");held(SDLK_TAB,false);key(SDLK_ESCAPE);++step;break;
    case 27: require("menu",5);if(sg_IngameMenu!=aa_testMenu)std::exit(98);frame("pause");activate(3);++step;break;
    case 28: require("settings",4);frame("pause-settings");activate(0);++step;break;
    case 29: require("menu",5);activate(2);++step;break;
    case 30: {
        const auto player=ePlayer::PlayerConfig(0);if(!player || !player->netPlayer)std::exit(98);
        const tString title(tOutput("$team_menu_player_title",player->netPlayer->GetName()));require(title);
        frame("team-menu");key(SDLK_ESCAPE);++step;break;
    }
    case 31: require("menu",5);activate(4);++step;break;
    case 32: if(uMenu::MenuActive())std::exit(94);frame("resumed");key(SDLK_ESCAPE);++step;break;
    case 33: require("menu",5);activate(0);++step;break;
    case 34: require("play",3);activate(0);++step;break;
    case 35: require("retrocycles",6);if(firstError)std::exit(99);
        std::ofstream("menu-game-checks.txt")<<"PASS: visuals categories, display apply, camera/axes, graphics mouse toggle, import, three-state sound, player controls, HUD, typed FOV, scoreboard, pause/team/resume/leave and quit; GL="<<glGetError()<<"\n";
        activate(0);++step;break;
    }
}
