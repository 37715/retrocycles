// Personal RCL home, profile, history and leaderboards. GPL-2.0-or-later.
#if defined(AA_LIGHT_EDITION) && !defined(DEDICATED)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifdef _WIN32
#include <windows.h>
#endif
#include "service.h"
#include "uMenu.h"
#include "rLightTheme.h"
#include "rLightSettings.h"
#include "rTexture.h"
#include <SDL_syswm.h>
#include <functional>
#include <limits>

namespace {
using namespace rclPersonal;
const char* modes[]={"tst","sumobar","fortress"};
const char* labels[]={"team sumo","sumobar","fortress"};
struct RankArt {
    rSurface pixels;rSurfaceTexture texture;
    explicit RankArt(const char* path):pixels(path),texture(rTextureGroups::TEX_FONT,pixels,false,false,true) {}
};
std::map<std::string,std::unique_ptr<RankArt>>& rankArt() {
    static std::map<std::string,std::unique_ptr<RankArt>> images;
    return images;
}
void prepareRanks() {
    auto& images=rankArt();if(!images.empty())return;
    for(const char* tier:{"bronze","silver","gold","platinum","diamond","amethyst","master","grandmaster","legend"}) {
        const std::string path=std::string("personal-ranks/")+tier+".png";
        images[tier]=std::unique_ptr<RankArt>(new RankArt(path.c_str()));
    }
}
void rankBadge(const std::string& tier,float x,float y) {
    const auto found=rankArt().find(tier);if(found==rankArt().end()||!found->second->pixels.GetSurface())return;
    const float height=.16f,width=height*sr_screenHeight/sr_screenWidth;
    glPushAttrib(GL_ENABLE_BIT|GL_CURRENT_BIT|GL_COLOR_BUFFER_BIT);
    glEnable(GL_BLEND);glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);glColor4f(1,1,1,1);
    found->second->texture.Select(true);BeginQuads();
    glTexCoord2f(0,0);glVertex2f(x-width/2,y+height/2);glTexCoord2f(1,0);glVertex2f(x+width/2,y+height/2);
    glTexCoord2f(1,1);glVertex2f(x+width/2,y-height/2);glTexCoord2f(0,1);glVertex2f(x-width/2,y-height/2);RenderEnd(true);glPopAttrib();
}
std::string display(std::string value) {
    // The existing font maps one byte to one Latin-1 glyph. Keep wire identities
    // UTF-8; convert only the display copy, never request parameters.
#ifdef _WIN32
    int count=MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,value.data(),int(value.size()),nullptr,0);
    if(count>0) {
        std::wstring wide(count,0);MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,value.data(),int(value.size()),&wide[0],count);
        int bytes=WideCharToMultiByte(28591,0,wide.data(),count,nullptr,0,"?",nullptr);
        if(bytes>0) {value.resize(bytes);WideCharToMultiByte(28591,0,wide.data(),count,&value[0],bytes,"?",nullptr);}
    }
#endif
    for(size_t at=0;(at=value.find("0x",at))!=std::string::npos;) {
        if(at+8<=value.size()&&std::all_of(value.begin()+at+2,value.begin()+at+8,[](char c){return hex(c)>=0;}))value.erase(at,8);
        else at+=2;
    }
    return value;
}
void text(float x,float y,float height,std::string value,float width=1.1f,bool muted=false,bool accent=false) {
    value=display(value);sr_LightFitText(value.c_str(),height,width);
    rTextField::SetDefaultColor(accent?sr_ClassicAccent():muted?tColor(.56f,.62f,.68f,1):tColor(.9f,.93f,.96f,1));
    rTextField::SetBlendColor(tColor(1,1,1,1));DisplayTextAutoWidth(x,y,value.c_str(),height,-1);RenderEnd(true);
}
void card(float left,float bottom,float right,float top,bool active=false) {
    aaLightRect(left,bottom,right,top,.055f,.068f,.073f,.96f);
    aaLightRect(left,top-.003f,right,top,active?.65f:.18f,active?.75f:.22f,active?.12f:.24f,.8f);
}
void accountIcon(float x,float y,bool selected) {
    glDisable(GL_TEXTURE_2D);const auto color=selected?sr_ClassicAccent():tColor(.65f,.71f,.76f,1);
    glColor4f(color.r_,color.g_,color.b_,1);glLineWidth(1.5f);
    const float aspect=float(sr_screenHeight)/sr_screenWidth;
    BeginLineLoop();for(int i=0;i<24;++i) {float a=float(i)*6.2831853f/24;glVertex2f(x+std::cos(a)*.021f*aspect,y+.013f+std::sin(a)*.021f);}RenderEnd(true);
    BeginLineStrip();for(int i=0;i<=16;++i) {float a=float(i)*3.14159265f/16;glVertex2f(x+std::cos(a)*.042f*aspect,y-.038f+std::sin(a)*.027f);}RenderEnd(true);
}
struct Button {float left,bottom,right,top;std::function<void()> activate;};
class PersonalMenu;
class Canvas:public uMenuItem {
    PersonalMenu& owner;
public:
    Canvas(PersonalMenu& menu);
    void RenderBackground() override;
    void Enter() override;
};
class PersonalMenu:public uMenu {
    friend class Canvas;
    enum Page {Home,Profile,History,Leaderboard};
    Page page=Home;int selectedMode=0,historyPage=0,boardPage=0,focus=1;
    std::vector<Button> buttons;
    void (*play)();void (*settings)();void (*help)();
    Service& data=service();
    void navigate(Page next) {
        page=next;focus=0;historyPage=0;buttons.clear();
        SetPlainBackground(page!=Home);
        if(next==Leaderboard)data.requestBoard(modes[selectedMode],boardPage);
    }
    void modeChanged(int value) {selectedMode=value;historyPage=0;boardPage=0;buttons.clear();if(page==Leaderboard)data.requestBoard(modes[value],0);}
    void button(float x,float y,float width,const std::string& label,std::function<void()> action,bool active=false,float height=.09f) {
        const bool focused=int(buttons.size())==focus;
        if(focused||active)aaLightRect(x-.012f,y-height*.5f,x+width,y+height*.5f,.12f,.15f,.09f,.95f);
        if(focused)aaLightRect(x-.012f,y-height*.5f,x-.007f,y+height*.5f,.89f,1.f,.22f);
        text(x+.012f,y,.05f,label,width-.035f,false,focused||active);
        buttons.push_back({x-.012f,y-height*.5f,x+width,y+height*.5f,std::move(action)});
    }
    void tabs() {
        for(int i=0;i<3;++i)button(-.20f+i*.39f,.49f,.35f,labels[i],[this,i]{modeChanged(i);},selectedMode==i,.075f);
    }
    void ratings() {
        const bool narrow=sr_screenWidth<900;
        const int count=narrow?1:3;
        for(int slot=0;slot<count;++slot) {
            const int i=narrow?selectedMode:slot;
            const float x=-.22f+slot*.39f,width=narrow?1.15f:.365f;
            card(x,.08f,x+width,.37f,selectedMode==i);
            text(x+.025f,.31f,.037f,labels[i],width-.12f,true);
            const auto found=data.profile.ratings.find(modes[i]);
            if(found==data.profile.ratings.end()||found->second.state!="ready") {
                text(x+.025f,.22f,.05f,data.profileLoading?"loading...":"unavailable",width-.05f);continue;
            }
            const auto& rank=found->second;
            rankBadge(rank.tier,x+width-.055f,.31f);
            text(x+.025f,.22f,.055f,rank.label,width-.05f,false,true);
            text(x+.025f,.13f,.036f,(rank.rating.empty()?"no rating":rank.rating+" "+rank.unit)+
                (rank.position.empty()?"":"  #"+rank.position),width-.05f,true);
        }
    }
    void signInPanel() {
        card(-.22f,-.33f,.94f,.37f);
        text(-.17f,.26f,.07f,data.connecting?"connect your RCL account":"your competitive profile");
        text(-.17f,.14f,.047f,data.connecting?"continue sign-in in your browser":"your ranks, results and match history",1.02f,true);
        if(data.connecting) {
            text(-.17f,-.01f,.095f,data.code.empty()?"opening...":data.code,1.0f,false,true);
            text(-.17f,-.11f,.037f,"check that the browser shows this same code",1.02f,true);
            button(-.17f,-.24f,.36f,"cancel",[this]{data.cancel();});
        } else button(-.17f,-.05f,.55f,"sign in with RCL",[this]{data.signIn();});
        if(!data.message.empty())text(-.17f,-.43f,.04f,data.message,1.05f,true);
    }
    std::vector<Match> matches() {
        std::vector<Match> result;
        for(const auto& match:data.profile.matches)if(match.mode==modes[selectedMode])result.push_back(match);
        return result;
    }
    void matchCard(const Match& match,float y,bool compact) {
        card(-.22f,y-.065f,.94f,y+.065f);
        const std::string placement=match.place.empty()?"result pending":match.place=="1"?"win":"placed #"+match.place;
        text(-.19f,y+.017f,.043f,placement,.28f,false,match.place=="1");
        text(.12f,y+.017f,.036f,match.date.substr(0,10),.31f,true);
        const bool gain=!match.delta.empty()&&number(match.delta)>0;
        text(.51f,y+.017f,.047f,match.delta.empty()?"rating pending":(gain?"+":"")+match.delta+" rp",.38f,false,gain);
        text(-.19f,y-.035f,.030f,(match.server.empty()?labels[selectedMode]:match.server)+
            (match.score.empty()?"":"  /  "+match.score+" points")+(compact||match.rank.empty()?"":"  /  "+match.rank),1.07f,true);
    }
    void history(float top,int limit) {
        const auto found=data.profile.history.find(modes[selectedMode]);
        if(found==data.profile.history.end()||found->second!="ready") {
            text(-.19f,top-.08f,.045f,found!=data.profile.history.end()&&found->second=="unsupported"?
                "fortress history is not available here yet":"match history temporarily unavailable",1.08f,true);return;
        }
        auto rows=matches();
        if(rows.empty()) {text(-.19f,top-.08f,.047f,"no recorded matches for this mode",1.08f,true);return;}
        const int offset=page==History?historyPage*limit:0;
        for(int i=0;i<limit && offset+i<int(rows.size());++i)matchCard(rows[offset+i],top-.09f-i*.15f,page==Home);
        if(page==History) {
            if(historyPage>0)button(-.20f,-.67f,.28f,"previous",[this]{--historyPage;});
            if(offset+limit<int(rows.size()))button(.61f,-.67f,.30f,"next",[this]{++historyPage;});
            text(.15f,-.67f,.035f,"recent matches / page "+std::to_string(historyPage+1),.42f,true);
        }
    }
    void boardView() {
        if(data.boardLoading || data.leaderboard.mode!=modes[selectedMode] || data.leaderboard.page!=boardPage) {
            text(-.19f,.27f,.045f,data.boardError.empty()?"loading leaderboard...":data.boardError,1.08f,true);return;
        }
        if(!data.boardError.empty())text(-.19f,.38f,.032f,data.boardError,1.08f,true);
        text(-.19f,.34f,.035f,"rank     player",.64f,true);text(.47f,.34f,.035f,"rating",.20f,true);
        text(.72f,.34f,.035f,std::to_string(data.leaderboard.year),.20f,true);
        for(size_t i=0;i<data.leaderboard.players.size();++i) {
            const auto& player=data.leaderboard.players[i];const float y=.24f-float(i)*.079f;
            const bool own=data.connected && player.slug==data.profile.slug;
            if(own)aaLightRect(-.22f,y-.035f,.94f,y+.04f,.13f,.17f,.07f,.95f);
            else if(i%2==0)aaLightRect(-.22f,y-.035f,.94f,y+.04f,.06f,.073f,.08f,.92f);
            text(-.19f,y,.040f,player.position,.12f,true,own);
            text(-.03f,y,.042f,player.name,.45f,false,own);
            text(.47f,y,.038f,player.rating,.20f,false,own);
            text(.70f,y,.031f,player.rank,.22f,true);
        }
        if(data.leaderboard.players.empty())text(-.19f,.20f,.047f,"no ranked players for this mode",1.08f,true);
        if(boardPage>0)button(-.20f,-.67f,.28f,"previous",[this]{--boardPage;data.requestBoard(modes[selectedMode],boardPage);});
        if((boardPage+1)*10<data.leaderboard.total)button(.61f,-.67f,.30f,"next",[this]{++boardPage;data.requestBoard(modes[selectedMode],boardPage);});
        text(.15f,-.67f,.035f,"page "+std::to_string(boardPage+1)+" / "+std::to_string(std::max(1,(data.leaderboard.total+9)/10)),.40f,true);
    }
    void draw() {
        buttons.clear();
        text(-.88f,.80f,.10f,"retrocycles",.72f);text(-.88f,.70f,.04f,"competitive",.70f,true);
        const bool accountFocus=focus==0;
        accountIcon(.56f,.81f,accountFocus);
        button(.60f,.81f,.32f,data.connected?data.profile.name:data.connecting?"connecting":"sign in",[this]{
            navigate(Profile);if(!data.connected&&!data.connecting)data.signIn();
        });
        button(-.88f,.42f,.48f,"play",[this]{play();},false,.12f);
        button(-.88f,.25f,.48f,"home",[this]{navigate(Home);},page==Home);
        button(-.88f,.13f,.48f,"my profile",[this]{navigate(Profile);},page==Profile);
        button(-.88f,.01f,.48f,"match history",[this]{navigate(History);},page==History);
        button(-.88f,-.11f,.48f,"leaderboards",[this]{navigate(Leaderboard);},page==Leaderboard);
        button(-.88f,-.34f,.48f,"settings",[this]{settings();});
        button(-.88f,-.46f,.48f,"how to play",[this]{help();});
        button(-.88f,-.68f,.48f,"quit",[this]{Exit();});
        const char* heading=page==Home?"your season":page==Profile?"my profile":page==History?"match history":"leaderboards";
        text(-.22f,.64f,.075f,page==Profile && data.connected?data.profile.name:heading,1.15f);
        if(page==Leaderboard || data.connected)tabs();
        if(page==Leaderboard)boardView();
        else if(!data.connected)signInPanel();
        else if(page==History)history(.38f,6);
        else {
            ratings();
            if(page==Home) {
                button(-.20f,-.03f,.70f,"recent matches",[this]{navigate(History);});
                history(-.08f,3);
            } else {
                text(-.19f,-.04f,.037f,"ranks and history use your linked RCL identities",1.08f,true);
                const auto found=data.profile.ratings.find(modes[selectedMode]);
                if(found!=data.profile.ratings.end() && !found->second.matches.empty())text(-.19f,-.15f,.05f,found->second.matches+" recorded matches",1.08f);
                button(-.20f,-.29f,.53f,"match history",[this]{navigate(History);});
                button(.39f,-.29f,.53f,"leaderboards",[this]{navigate(Leaderboard);});
                button(-.20f,-.43f,.53f,"website profile",[this]{if(!openProfileWebsite(data.profile.slug))data.message="could not open your browser.";});
                button(.39f,-.43f,.53f,"sign out",[this]{data.signOut();});
            }
        }
        if(data.connected||page==Leaderboard)button(.62f,-.84f,.30f,"refresh",[this]{data.refresh();if(page==Leaderboard)data.requestBoard(modes[selectedMode],boardPage);});
        if(!data.message.empty() && data.connected)text(-.22f,-.84f,.032f,data.message,.80f,true);
        else if(data.profileLoading)text(-.22f,-.84f,.032f,"updating your profile...",.80f,true);
        focus=std::max(0,std::min(int(buttons.size())-1,focus));
    }
    void activate() {if(focus>=0 && focus<int(buttons.size())) {auto action=buttons[focus].activate;action();}}
    void OnRender() override {data.tick();}
    void HandleEvent(SDL_Event event) override {
        if(event.type==SDL_MOUSEMOTION || event.type==SDL_MOUSEBUTTONDOWN) {
            if(event.type==SDL_MOUSEBUTTONDOWN && event.button.button!=SDL_BUTTON_LEFT)return;
            int px=event.type==SDL_MOUSEMOTION?event.motion.x:event.button.x;
            int py=event.type==SDL_MOUSEMOTION?event.motion.y:event.button.y;
#ifdef _WIN32
            // Native click coordinates avoid SDL 1.2's cached-position click path.
            if(event.type==SDL_MOUSEBUTTONDOWN) {
                SDL_SysWMinfo info={};SDL_VERSION(&info.version);POINT point;
                if(SDL_GetWMInfo(&info)>0 && GetCursorPos(&point) && ScreenToClient(info.window,&point)) {px=point.x;py=point.y;}
            }
#endif
            const float x=2.f*px/sr_screenWidth-1,y=1-2.f*py/sr_screenHeight;
            for(size_t i=0;i<buttons.size();++i) {const auto& b=buttons[i];if(x>=b.left&&x<=b.right&&y>=b.bottom&&y<=b.top) {
                focus=int(i);
                if(event.type==SDL_MOUSEBUTTONDOWN) {SDL_Event enter={};enter.type=SDL_KEYDOWN;enter.key.keysym.sym=SDLK_RETURN;uMenu::HandleEvent(enter);}
                return;
            }}return;
        }
        if(event.type!=SDL_KEYDOWN)return;
        const auto key=event.key.keysym.sym;
        if(key==SDLK_ESCAPE) {if(data.connecting)data.cancel();else if(page!=Home)navigate(Home);else uMenu::HandleEvent(event);return;}
        if(key==SDLK_TAB) {if(!buttons.empty())focus=(focus+int(buttons.size())+((event.key.keysym.mod&KMOD_SHIFT)?-1:1))%int(buttons.size());return;}
        if(key==SDLK_UP||key==SDLK_DOWN||key==SDLK_LEFT||key==SDLK_RIGHT) {
            if(buttons.empty())return;
            const auto& current=buttons[focus];const float x=(current.left+current.right)/2,y=(current.bottom+current.top)/2;
            float best=std::numeric_limits<float>::max();int next=focus;
            for(size_t i=0;i<buttons.size();++i)if(int(i)!=focus) {
                const auto& b=buttons[i];const float dx=(b.left+b.right)/2-x,dy=(b.bottom+b.top)/2-y;
                const bool vertical=key==SDLK_UP||key==SDLK_DOWN;
                const float along=vertical?(key==SDLK_UP?dy:-dy):(key==SDLK_RIGHT?dx:-dx);
                const float across=vertical?dx:dy;
                const float cost=along*along+across*across*4;
                if(along>.01f&&cost<best) {best=cost;next=int(i);}
            }focus=next;return;
        }
        if(key==SDLK_RETURN||key==SDLK_KP_ENTER||key==SDLK_SPACE)uMenu::HandleEvent(event);
    }
public:
    PersonalMenu(void(*p)(),void(*s)(),void(*h)()):uMenu(tOutput("retrocycles"),false),play(p),settings(s),help(h) {SetCustomChrome();}
};
Canvas::Canvas(PersonalMenu& menu):uMenuItem(&menu,tOutput("")),owner(menu) {}
void Canvas::RenderBackground() {uMenuItem::RenderBackground();owner.draw();}
void Canvas::Enter() {owner.activate();}
}
void sr_ClassicPersonalHome(void(*play)(),void(*settings)(),void(*help)()) {
    prepareRanks();PersonalMenu menu(play,settings,help);Canvas canvas(menu);menu.Enter();
}
#endif
