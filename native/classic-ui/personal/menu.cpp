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
#include <iomanip>
#include <numeric>

namespace {
using namespace rclPersonal;
const char* modes[]={"tst","sumobar","fortress"};
const char* labels[]={"team sumo","sumobar","fortress"};
// Keep detail pages at a readable desktop measure instead of enlarging every
// control with the window. The original home menu uses its own coordinates.
float contentScaleX() {return std::min(1.f,1200.f/(.87f*sr_screenWidth));}
float contentScaleY() {return std::min(1.f,840.f/sr_screenHeight);}
float contentX(float x) {return x*contentScaleX();}
float contentY(float y) {return y*contentScaleY();}
float pixelHeight(float pixels) {return 2.f*pixels/sr_screenHeight;}
float textHeight(float requested) {
    // DirectWrite uses 80% of the engine's line height. Use a small, explicit
    // type hierarchy, including the existing small/normal preference.
    const float pixels=requested>=.075f?26.f:requested>=.050f?18.f:requested>=.042f?14.f:requested>=.035f?13.f:11.f;
    const float responsive=std::max(.85f,std::min(1.f,sr_screenHeight/840.f));
    const float scale=responsive*(sr_ClassicMenuTextHeight()<.06f?.9f:1.f);
    return pixelHeight(std::max(11.f,pixels*scale))/.8f;
}
std::string interfaceLabel(std::string value) {
    // Rank names and units are interface copy; never apply this to identities,
    // server names, tournament names or request parameters.
    for(char& c:value)if(c>='A'&&c<='Z')c+=('a'-'A');
    return value;
}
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
void rankBadge(const std::string& tier,float x,float y,float pixels=32.f) {
    x=contentX(x);y=contentY(y);const float height=pixelHeight(pixels);
    const auto found=rankArt().find(tier);if(found==rankArt().end()||!found->second->pixels.GetSurface())return;
    const float width=height*sr_screenHeight/sr_screenWidth;
    // Match the website's correction for transparent padding in the rank PNGs.
    const float offset=tier=="master"?11.5f:tier=="grandmaster"?-1.5f:tier=="legend"?0.f:-15.f;
    y-=offset/256.f*height;
    glPushAttrib(GL_ENABLE_BIT|GL_CURRENT_BIT|GL_COLOR_BUFFER_BIT);
    glEnable(GL_BLEND);glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);glColor4f(1,1,1,1);
    found->second->texture.Select(true);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);BeginQuads();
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
std::string inputUtf8(const char* input) {
    std::string value=input;
#ifdef _WIN32
    const int count=MultiByteToWideChar(28591,0,value.data(),int(value.size()),nullptr,0);
    if(count>0) {
        std::wstring wide(count,0);MultiByteToWideChar(28591,0,value.data(),int(value.size()),&wide[0],count);
        const int bytes=WideCharToMultiByte(CP_UTF8,0,wide.data(),count,nullptr,0,nullptr,nullptr);
        if(bytes>0) {value.resize(bytes);WideCharToMultiByte(CP_UTF8,0,wide.data(),count,&value[0],bytes,nullptr,nullptr);}
    }
#endif
    return value;
}
void text(float x,float y,float height,std::string value,float width=1.1f,bool muted=false,bool accent=false) {
    value=display(value);sr_LightFitText(value.c_str(),height,width);
    rTextField::SetDefaultColor(accent?sr_ClassicAccent():muted?tColor(.56f,.62f,.68f,1):tColor(.9f,.93f,.96f,1));
    rTextField::SetBlendColor(tColor(1,1,1,1));DisplayTextAutoWidth(x,y,value.c_str(),height,-1);RenderEnd(true);
}
tColor tierColor(const std::string& tier) {
    const std::map<std::string,tColor> colors={{"bronze",tColor(.80f,.50f,.20f)},{"silver",tColor(.75f,.78f,.83f)},
      {"gold",tColor(1,.84f,.12f)},{"platinum",tColor(0,.83f,1)},{"diamond",tColor(.72f,.95f,1)},
      {"amethyst",tColor(.60f,.40f,.80f)},{"master",tColor(1,.24f,.43f)},{"grandmaster",tColor(.91f,1,.28f)},{"legend",tColor(1,.58f,0)}};
    const auto found=colors.find(tier);return found==colors.end()?tColor(.52f,.59f,.64f):found->second;
}
const tColor green(.31f,.91f,.61f),red(1,.33f,.44f),muted(.52f,.59f,.65f),white(.91f,.94f,.96f);
void ink(float x,float y,float height,std::string value,float width,const tColor& c=white) {
    height=textHeight(height);x=contentX(x);y=contentY(y);width*=contentScaleX();
    value=display(value);sr_LightFitText(value.c_str(),height,width);rTextField::SetDefaultColor(c);
    rTextField::SetBlendColor(tColor(1,1,1,1));DisplayTextAutoWidth(x,y,value.c_str(),height,-1);RenderEnd(true);
}
void fill(float l,float b,float r,float t,const tColor& c,float alpha=1) {aaLightRect(contentX(l),contentY(b),contentX(r),contentY(t),c.r_,c.g_,c.b_,alpha);}
void panel(float l,float b,float r,float t,bool focused=false) {
    const float px=2.f/(sr_screenWidth*contentScaleX()),py=2.f/(sr_screenHeight*contentScaleY());
    fill(l,b,r,t,focused?sr_ClassicAccent():tColor(.22f,.25f,.28f),focused?.55f:.30f);
    fill(l+px,b+py,r-px,t-py,tColor(.055f,.064f,.073f));
}
std::string fmt(const std::string& raw,int decimals=0,const std::string& suffix="") {
    if(raw.empty())return "--";
    std::ostringstream out;out<<std::fixed<<std::setprecision(decimals)<<number(raw)<<suffix;return out.str();
}
std::string signedValue(double value,int decimals=0) {return (value>0?"+":"")+fmt(std::to_string(value),decimals);}
tColor deltaColor(double value) {return value>0?green:value<0?red:muted;}
void flag(const std::string& code,float x,float y,float pixels=14.f) {
    x=contentX(x);y=contentY(y);const float height=pixelHeight(pixels);
    if(code.empty()||code.size()>8||!std::all_of(code.begin(),code.end(),[](char c){return (c>='A'&&c<='Z')||c=='-';}))return;
    auto& images=rankArt();const std::string key="flag-"+code;
    if(!images.count(key))images[key]=std::unique_ptr<RankArt>(new RankArt(("personal-ranks/flags/"+code+".png").c_str()));
    const auto& art=images[key];if(!art->pixels.GetSurface())return;
    const float width=height*1.5f*sr_screenHeight/sr_screenWidth;
    glPushAttrib(GL_ENABLE_BIT|GL_CURRENT_BIT|GL_COLOR_BUFFER_BIT);glEnable(GL_BLEND);glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);glColor4f(1,1,1,1);
    art->texture.Select(true);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR_MIPMAP_LINEAR);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
    BeginQuads();glTexCoord2f(0,0);glVertex2f(x,y+height/2);glTexCoord2f(1,0);glVertex2f(x+width,y+height/2);
    glTexCoord2f(1,1);glVertex2f(x+width,y-height/2);glTexCoord2f(0,1);glVertex2f(x,y-height/2);RenderEnd(true);glPopAttrib();
}
void medal(const std::string& series,float x,float y,float pixels) {
    x=contentX(x);y=contentY(y);const float height=pixelHeight(pixels);
    const std::vector<std::string> allowed={"sbt","tst","wst","ladle","shovel","dalryo","ctf","dft","underdog","fort4all","custom"};
    const std::string name=std::find(allowed.begin(),allowed.end(),series)==allowed.end()?"custom":series;
    auto& images=rankArt();const std::string key="medal-"+name;
    if(!images.count(key))images[key]=std::unique_ptr<RankArt>(new RankArt(("personal-ranks/medals/"+name+".png").c_str()));
    // The medal canvas is 128:144, so compensate before the square rank helper.
    const float width=height*(128.f/144.f)*sr_screenHeight/sr_screenWidth;
    glPushAttrib(GL_ENABLE_BIT|GL_CURRENT_BIT|GL_COLOR_BUFFER_BIT);glEnable(GL_BLEND);glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);glColor4f(1,1,1,1);
    images[key]->texture.Select(true);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR_MIPMAP_LINEAR);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
    BeginQuads();glTexCoord2f(0,0);glVertex2f(x-width/2,y+height/2);glTexCoord2f(1,0);glVertex2f(x+width/2,y+height/2);
    glTexCoord2f(1,1);glVertex2f(x+width/2,y-height/2);glTexCoord2f(0,1);glVertex2f(x-width/2,y-height/2);RenderEnd(true);glPopAttrib();
}
void formBars(const std::vector<double>& values,float x,float y,float width,float height) {
    if(values.empty()) {ink(x,y,.033f,width<.2f?"--":"no recorded form",width,muted);return;}
    double max=1;for(double value:values)max=std::max(max,std::abs(value));
    const float step=width/values.size();
    fill(x,y,x+width,y+2.f/sr_screenHeight,muted,.3f);
    for(size_t i=0;i<values.size();++i) {
        const float end=y+float(values[i]/max)*height*.45f;
        fill(x+i*step+step*.16f,std::min(y,end),x+(i+1)*step-step*.16f,std::max(y+2.f/sr_screenHeight,end),deltaColor(values[i]),.85f);
    }
}
void distribution(const Stats& stats,float x,float y,float width,float height=.016f) {
    auto values=stats.places;
    if(values.empty()&&!stats.wins.empty()&&!stats.losses.empty())values={number(stats.wins),number(stats.losses)};
    const double total=std::accumulate(values.begin(),values.end(),0.0);
    fill(x,y,x+width,y+height,muted,.18f);if(total<=0)return;
    const tColor colors[]={green,tColor(1,.81f,.30f),tColor(1,.55f,.23f),red};
    float cursor=x;
    for(size_t i=0;i<values.size();++i) {
        const float next=cursor+width*values[i]/total;
        if(next>cursor)fill(cursor,y,next,y+height,values.size()==2?(i==0?green:red):colors[std::min(size_t(3),i)]);
        cursor=next;
    }
}
// Exact website Nav artwork, prefiltered from its SVG. Snap to device pixels;
// independent x/y conversion keeps the icon square at every aspect ratio.
void accountIcon(float x,float y,bool selected) {
    static RankArt icon("personal-ranks/account.png");
    const float size=std::round(std::max(20.f,std::min(30.f,sr_screenHeight/36.f)));
    const float left=std::round((x+1)*sr_screenWidth/2-size/2);
    const float top=std::round((1-y)*sr_screenHeight/2-size/2);
    const float l=2*left/sr_screenWidth-1,r=2*(left+size)/sr_screenWidth-1;
    const float t=1-2*top/sr_screenHeight,b=1-2*(top+size)/sr_screenHeight;
    glPushAttrib(GL_ENABLE_BIT|GL_CURRENT_BIT|GL_COLOR_BUFFER_BIT);
    glEnable(GL_BLEND);glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
    const auto c=selected?sr_ClassicAccent():tColor(.72f,.76f,.79f,1);
    glColor4f(c.r_,c.g_,c.b_,1);icon.texture.Select(true);
    // The texture loader builds mipmaps; use them when shrinking the SVG mask.
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
    BeginQuads();glTexCoord2f(0,0);glVertex2f(l,t);glTexCoord2f(1,0);glVertex2f(r,t);
    glTexCoord2f(1,1);glVertex2f(r,b);glTexCoord2f(0,1);glVertex2f(l,b);RenderEnd(true);glPopAttrib();
}
enum Page {Profile,History,Leaderboard,Performance,Honours};
void openPage(Page page,int mode=0,const std::string& slug={});
class ActionRow:public uMenuItemAction {
    std::function<void()> action;
public:
    ActionRow(uMenu& menu,const char* label,std::function<void()> fn,const char* help=""):uMenuItemAction(&menu,tOutput(label),tOutput(help)),action(std::move(fn)) {}
    void Enter() override {action();}
};
class DataMenu:public uMenu {
public:
    explicit DataMenu(const char* title):uMenu(tOutput(title),false) {SetPlainBackground();}
    void OnRender() override {service().tick();}
};
void chooseMode(Page page,const std::string& slug={}) {
    DataMenu menu(page==History?"match history":"leaderboards");
    uMenuItemExit back(&menu,tOutput("back"));
    ActionRow fort(menu,labels[2],[page,slug]{openPage(page,2,slug);});
    ActionRow sumo(menu,labels[1],[page,slug]{openPage(page,1,slug);});
    ActionRow tst(menu,labels[0],[page,slug]{openPage(page,0,slug);});
    menu.Enter();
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
    const Page page;const std::string slug;int selectedMode=0,historyPage=0,boardPage=0,focus=0;
    std::string search;
    std::vector<Button> buttons;
    Service& data=service();
    Snapshot& profile() {return slug.empty()?data.profile:data.publicProfile;}
    bool available() {return slug.empty()?data.connected:data.publicSlug==slug&&!data.playerLoading;}
    bool hit(float l,float b,float r,float t,std::function<void()> action) {
        const bool focused=int(buttons.size())==focus;
        buttons.push_back({l,b,r,t,std::move(action)});return focused;
    }
    void button(float x,float y,float width,const std::string& label,std::function<void()> action,bool primary=false) {
        const float halfHeight=30.f/(sr_screenHeight*contentScaleY());
        const float inset=20.f/(sr_screenWidth*contentScaleX());
        const float labelWidth=sr_LightTextWidth(display(label).c_str(),textHeight(.039f))/contentScaleX();
        width=std::min(width,labelWidth+2*inset);
        const bool focused=hit(x,y-halfHeight,x+width,y+halfHeight,std::move(action));
        // Quiet text controls; only focus or the sign-in action needs a surface.
        if(focused||primary)panel(x,y-halfHeight,x+width,y+halfHeight,focused);
        ink(x+inset,y,.039f,label,width-2*inset,focused||primary?sr_ClassicAccent():muted);
    }
    void heading(const std::string& title,const std::string& sub) {
        ink(-.87f,.84f,.085f,title,1.48f);
        ink(-.87f,.73f,.038f,sub,1.70f,muted);
        fill(-.87f,.67f,.87f,.67f+2.f/sr_screenHeight,muted,.25f);
    }
    void section(float x,float y,const std::string& title,float width) {
        ink(x,y,.034f,title,width,muted);fill(x,y-.04f,x+width,y-.04f+2.f/sr_screenHeight,muted,.18f);
    }
    Stats stats(int mode) {const auto found=profile().stats.find(modes[mode]);return found==profile().stats.end()?Stats():found->second;}
    Rating rating(int mode) {const auto found=profile().ratings.find(modes[mode]);return found==profile().ratings.end()?Rating():found->second;}
    std::vector<Match> matches() {
        std::vector<Match> result;for(const auto& match:profile().matches)if(match.mode==modes[selectedMode])result.push_back(match);return result;
    }
    void metric(float x,float y,float width,const std::string& label,const std::string& value,const tColor& color=white) {
        ink(x,y,.033f,label,width,muted);ink(x,y-.07f,.060f,value,width,color);
    }
    void signInPanel() {
        heading("my profile","rcl account");
        panel(-.65f,-.35f,.65f,.48f);
        accountIcon(0,contentY(.34f),true);
        const bool loading=data.profileLoading;
        ink(-.55f,.19f,.063f,loading?"loading your profile":data.connecting?"connect your account":"sign in with rcl",1.10f);
        ink(-.55f,.07f,.040f,data.connecting?"approve the matching code in your browser":"ranks, performance, match history and honours",1.10f,muted);
        if(data.connecting) {
            ink(-.55f,-.07f,.100f,data.code.empty()?"opening...":data.code,1.10f,sr_ClassicAccent());
            button(-.55f,-.25f,.36f,"cancel",[this]{data.cancel();});
        } else if(!loading)button(-.55f,-.16f,.53f,"continue in browser",[this]{data.signIn();},true);
        if(!data.message.empty())ink(-.65f,-.47f,.039f,data.message,1.30f,muted);
    }
    void rankCards() {
        for(int i=0;i<3;++i) {
            const float x=-.87f+i*.59f,w=.56f;const auto r=rating(i);const auto s=stats(i);const auto c=tierColor(r.tier);
            const bool focused=hit(x,.12f,x+w,.60f,[this,i]{openPage(Performance,i,slug);});
            panel(x,.12f,x+w,.60f,focused);
            ink(x+.03f,.54f,.038f,labels[i],w-.10f,muted);
            ink(x+w-.055f,.54f,.031f,">",.025f,focused?sr_ClassicAccent():muted);
            rankBadge(r.tier,x+w-.075f,.40f,40.f);
            ink(x+.03f,.43f,.042f,r.state=="ready"?interfaceLabel(r.label):"unavailable",w-.16f,c);
            ink(x+.03f,.32f,.075f,fmt(r.rating),w*.25f);
            ink(x+w*.30f,.32f,.031f,"rp"+(r.position.empty()?std::string():"  /  #"+r.position),w*.48f,muted);
            distribution(s,x+.03f,.245f,w-.06f,.010f);
            ink(x+.03f,.19f,.031f,fmt(r.matches)+" matches",w*.49f,muted);
            ink(x+w*.54f,.19f,.031f,fmt(s.winRate,1,"%")+" wins",w*.43f,muted);
        }
    }
    void overview() {
        heading(profile().name,"player profile  /  "+(profile().year?std::to_string(profile().year):"current")+" season");
        flag(profile().flag,.79f,.84f,18.f);
        rankCards();
        section(-.87f,-.01f,"recent results / team sumo",1.08f);
        std::vector<Match> rows;for(const auto& match:profile().matches)if(match.mode=="tst")rows.push_back(match);
        for(int i=0;i<std::min(3,int(rows.size()));++i)matchCard(rows[i],-.14f-i*.14f,-.87f,1.08f,true);
        if(rows.empty())ink(-.84f,-.14f,.040f,profile().history["tst"]=="unavailable"?"results temporarily unavailable":"no recorded team sumo matches",1.02f,muted);
        section(.28f,-.01f,"tournament honours",.59f);
        ink(.30f,-.14f,.075f,profile().honoursState=="ready"?std::to_string(profile().honourCount):"--",.50f,tierColor("gold"));
        if(!profile().honours.empty()) {
            medal(profile().honours.front().series,.80f,-.14f,36.f);
            ink(.30f,-.25f,.040f,profile().honours.front().title,.53f);
            ink(.30f,-.32f,.032f,profile().honours.front().date,.53f,muted);
        } else ink(.30f,-.25f,.034f,profile().honoursState=="ready"?"no recorded titles":"honours unavailable",.53f,muted);
        button(.28f,-.43f,.59f,"view honours  >",[this]{openPage(Honours,0,slug);});
        button(-.87f,-.66f,.30f,"match history",[this]{chooseMode(History,slug);});
        button(-.52f,-.66f,.30f,"leaderboards",[]{chooseMode(Leaderboard);});
        button(-.17f,-.66f,.34f,"website profile",[this]{if(!openProfileWebsite(profile().slug))data.message="could not open your browser.";});
        if(slug.empty())button(.60f,-.66f,.27f,"sign out",[this]{data.signOut();});
    }
    void matchCard(const Match& match,float y,float x,float width,bool compact=false) {
        const bool won=match.place=="1";
        const tColor outcome=match.place.empty()?muted:won?green:match.place=="2"?tColor(1,.81f,.30f):match.place=="3"?tColor(1,.55f,.23f):red;
        panel(x,y-.054f,x+width,y+.054f);fill(x,y-.054f,x+.006f,y+.054f,outcome,.8f);
        ink(x+.027f,y+.017f,.039f,match.place.empty()?"pending":won?"win":"#"+match.place,width*.18f,outcome);
        ink(x+width*.19f,y+.017f,.034f,match.date.substr(0,10),width*.30f,white);
        ink(x+width*.53f,y+.017f,.034f,match.score.empty()?"-- pts":fmt(match.score)+" pts",width*.20f,muted);
        ink(x+width*.78f,y+.017f,.043f,match.delta.empty()?"-- rp":signedValue(number(match.delta))+" rp",width*.20f,match.delta.empty()?muted:deltaColor(number(match.delta)));
        ink(x+.027f,y-.027f,.029f,(match.server.empty()?labels[selectedMode]:match.server)+(compact||match.rank.empty()?"":"  /  "+interfaceLabel(match.rank)),width-.05f,muted);
    }
    void historyView() {
        heading("match history",profile().name+"  /  "+labels[selectedMode]+"  /  recent matches");
        const auto found=profile().history.find(modes[selectedMode]);
        if(found==profile().history.end()||found->second!="ready") {ink(-.84f,.43f,.045f,"match history temporarily unavailable",1.65f,muted);return;}
        const auto rows=matches();
        if(rows.empty()) {ink(-.84f,.43f,.045f,"no recorded matches for this mode",1.65f,muted);return;}
        const int limit=8,offset=historyPage*limit;
        for(int i=0;i<limit&&offset+i<int(rows.size());++i)matchCard(rows[offset+i],.54f-i*.14f,-.87f,1.74f);
        if(historyPage>0)button(-.87f,-.72f,.32f,"< previous",[this]{--historyPage;});
        if(offset+limit<int(rows.size()))button(.55f,-.72f,.32f,"next >",[this]{++historyPage;});
        ink(-.24f,-.72f,.035f,std::to_string(rows.size())+" recent matches / page "+std::to_string(historyPage+1),.76f,muted);
    }
    void performance() {
        const auto r=rating(selectedMode);const auto s=stats(selectedMode);const auto c=tierColor(r.tier);
        heading(labels[selectedMode],profile().name+"  /  season performance");
        panel(-.87f,.25f,-.30f,.60f);rankBadge(r.tier,-.76f,.44f,44.f);
        ink(-.65f,.52f,.042f,interfaceLabel(r.label),.26f,c);ink(-.65f,.40f,.075f,fmt(r.rating),.25f);
        ink(-.65f,.30f,.031f,"rp / "+(r.position.empty()?"unranked":"#"+r.position),.26f,muted);
        metric(-.24f,.53f,.34f,"matches",fmt(r.matches));metric(.14f,.53f,.34f,"win rate",fmt(s.winRate,1,"%"),green);
        metric(.52f,.53f,.34f,"kill / death",fmt(s.kd,2),s.kd.empty()?muted:number(s.kd)>=1?green:red);
        ink(-.24f,.29f,.033f,"last played  "+(s.last.empty()?"--":s.last.substr(0,10)),1.08f,muted);
        section(-.87f,.15f,"recent rank-point changes",1.05f);
        formBars(s.form,-.83f,-.045f,.97f,.23f);
        const double change=std::accumulate(s.form.begin(),s.form.end(),0.0);
        ink(-.83f,-.20f,.036f,s.form.empty()?"no recorded rating changes":signedValue(change)+" rp across "+std::to_string(s.form.size())+" recorded changes",1.01f,s.form.empty()?muted:deltaColor(change));
        section(.26f,.15f,"results distribution",.61f);
        distribution(s,.28f,.015f,.57f,.035f);
        if(s.places.size()>=4) {
            const tColor colors[]={green,tColor(1,.81f,.30f),tColor(1,.55f,.23f),red};
            for(int i=0;i<4;++i) {
                const float x=.28f+(i%2)*.29f,y=-.06f-(i/2)*.065f;
                const double value=i==3?std::accumulate(s.places.begin()+3,s.places.end(),0.0):s.places[i];
                ink(x,y,.033f,std::string(i==0?"1st  ":i==1?"2nd  ":i==2?"3rd  ":"4th+  ")+fmt(std::to_string(value)),.27f,colors[i]);
            }
        } else ink(.28f,-.07f,.037f,fmt(s.wins)+" wins  /  "+fmt(s.losses)+" losses",.57f);
        ink(.28f,-.21f,.031f,"net points / match  "+fmt(s.net,1),.57f,muted);
        section(-.87f,-.30f,"recent matches",1.74f);
        const auto rows=matches();
        for(int i=0;i<std::min(2,int(rows.size()));++i)matchCard(rows[i],-.42f-i*.13f,-.87f,1.74f);
        if(rows.empty())ink(-.84f,-.43f,.041f,profile().history[modes[selectedMode]]=="ready"?"no recorded matches":"history temporarily unavailable",1.65f,muted);
        button(-.87f,-.73f,.49f,"match history  >",[this]{openPage(History,selectedMode,slug);});
        button(-.33f,-.73f,.49f,"leaderboard  >",[this]{openPage(Leaderboard,selectedMode);});
        if(!s.peak.empty())ink(.23f,-.70f,.032f,"peak  "+s.peak,.63f,c);
        else if(!s.career.empty())ink(.23f,-.70f,.032f,fmt(s.career)+" career matches",.63f,muted);
    }
    void honoursView() {
        heading("tournament honours",profile().name+"  /  "+(profile().honoursState=="ready"?std::to_string(profile().honourCount)+" recorded titles"+(profile().honourCount>int(profile().honours.size())?" / latest "+std::to_string(profile().honours.size()):""):"honours unavailable"));
        if(profile().honours.empty()) {ink(-.84f,.44f,.045f,profile().honoursState=="ready"?"no recorded tournament titles":"honours temporarily unavailable",1.65f,muted);return;}
        const int limit=6,offset=historyPage*limit;
        for(int i=0;i<limit&&offset+i<int(profile().honours.size());++i) {
            const auto& award=profile().honours[offset+i];const float y=.52f-i*.19f;
            panel(-.87f,y-.075f,.87f,y+.075f);
            medal(award.series,-.79f,y,32.f);
            ink(-.70f,y+.025f,.042f,award.title,1.06f);
            ink(-.70f,y-.033f,.032f,award.team.empty()?"tournament winner":award.team,1.06f,muted);
            ink(.48f,y,.036f,award.date,.35f,muted);
        }
        if(historyPage>0)button(-.87f,-.73f,.32f,"< previous",[this]{--historyPage;});
        if(offset+limit<int(profile().honours.size()))button(.55f,-.73f,.32f,"next >",[this]{++historyPage;});
        ink(-.28f,-.73f,.033f,"page "+std::to_string(historyPage+1)+" / "+std::to_string((profile().honours.size()+5)/6),.56f,muted);
    }
    void findPlayer() {
        DataMenu menu("find player");tString value(display(search).c_str());
        ActionRow back(menu,"cancel",[&]{menu.Exit();});
        ActionRow apply(menu,"search",[&]{search=inputUtf8(value);boardPage=0;data.requestBoard(modes[selectedMode],0,search);menu.Exit();});
        uMenuItemString field(&menu,tOutput("player name"),tOutput("search the public leaderboard"),value,80);
        menu.Enter();
    }
    void boardView() {
        heading(labels[selectedMode],"leaderboard  /  "+(data.leaderboard.year?std::to_string(data.leaderboard.year):"current")+" season  /  ranked players");
        button(-.87f,.56f,.36f,"find player",[this]{findPlayer();});
        if(!search.empty())button(-.47f,.56f,.45f,"clear: "+search,[this]{search.clear();boardPage=0;data.requestBoard(modes[selectedMode],0);});
        ink(.20f,.56f,.034f,std::to_string(data.leaderboard.total)+" players  /  select a row to view profile",.67f,muted);
        if(data.boardLoading || data.leaderboard.mode!=modes[selectedMode] || data.leaderboard.page!=boardPage) {
            ink(-.84f,.32f,.045f,data.boardError.empty()?"loading leaderboard...":data.boardError,1.65f,muted);return;
        }
        ink(-.85f,.425f,.030f,"rank",.17f,muted);ink(-.60f,.425f,.030f,"player",.40f,muted);
        ink(-.04f,.425f,.030f,"rp",.14f,muted);ink(.14f,.425f,.030f,"k/d",.14f,muted);
        ink(.32f,.425f,.030f,"wins",.18f,muted);ink(.54f,.425f,.030f,"games",.15f,muted);ink(.73f,.425f,.030f,"form",.13f,muted);
        for(size_t i=0;i<data.leaderboard.players.size();++i) {
            const auto player=data.leaderboard.players[i];const float y=.335f-float(i)*.105f;
            const auto& s=player.stats;const auto c=tierColor(s.tier);
            const bool own=data.connected&&player.slug==data.profile.slug;
            const bool focused=hit(-.87f,y-.048f,.87f,y+.048f,[this,player]{openPage(Profile,selectedMode,player.slug);});
            // As on the hub, colour is reserved for rank artwork and data;
            // reserve an outline for the row that actually has input focus.
            if(focused)panel(-.87f,y-.048f,.87f,y+.048f,true);
            else fill(-.87f,y-.048f,.87f,y+.048f,tColor(.055f,.064f,.073f),i%2?.65f:1.f);
            fill(-.87f,y-.048f,-.867f,y+.048f,c,.55f);
            ink(-.845f,y,.044f,player.position,.10f,!player.position.empty()&&number(player.position)<=3?tierColor(number(player.position)==1?"gold":number(player.position)==2?"silver":"bronze"):muted);
            rankBadge(s.tier,-.73f,y,24.f);
            flag(s.flag,-.655f,y+.019f,12.f);
            const float nameX=s.flag.empty()?-.655f:-.59f;
            ink(nameX,y+.017f,.042f,player.name,.53f-(nameX+.655f),own?sr_ClassicAccent():white);
            ink(nameX,y-.025f,.028f,interfaceLabel(player.rank)+(own?" / you":""),.50f,muted);
            ink(-.04f,y,.042f,fmt(player.rating,0),.15f,white);
            ink(.14f,y,.038f,fmt(s.kd,2),.15f,s.kd.empty()?muted:number(s.kd)>=1?green:red);
            ink(.32f,y+.012f,.038f,fmt(s.winRate,1,"%"),.18f);
            distribution(s,.32f,y-.030f,.16f,.010f);
            ink(.54f,y,.039f,fmt(player.matches),.15f,white);
            formBars(s.form,.73f,y,.12f,.068f);
        }
        if(data.leaderboard.players.empty())ink(-.84f,.22f,.043f,search.empty()?"no ranked players":"no players match this search",1.65f,muted);
        if(boardPage>0)button(-.87f,-.73f,.32f,"< previous",[this]{--boardPage;data.requestBoard(modes[selectedMode],boardPage,search);});
        if((boardPage+1)*10<data.leaderboard.total)button(.55f,-.73f,.32f,"next >",[this]{++boardPage;data.requestBoard(modes[selectedMode],boardPage,search);});
        ink(-.25f,-.73f,.034f,"page "+std::to_string(boardPage+1)+" / "+std::to_string(std::max(1,(data.leaderboard.total+9)/10)),.50f,muted);
        if(!data.boardError.empty())ink(-.42f,-.82f,.030f,data.boardError,.85f,muted);
    }
    void draw() {
        buttons.clear();
        if(page==Leaderboard)boardView();
        else if(!available()) {
            if(slug.empty())signInPanel();
            else {heading("player profile",slug);ink(-.84f,.36f,.044f,data.playerLoading?"loading player profile...":data.playerError,1.65f,muted);}
        } else if(page==Profile)overview();
        else if(page==History)historyView();
        else if(page==Performance)performance();
        else honoursView();
        fill(-.87f,-.82f,.87f,-.82f+2.f/sr_screenHeight,muted,.20f);
        button(-.87f,-.91f,.29f,"< back",[this]{if(data.connecting)data.cancel();Exit();});
        if(!data.connecting)button(.58f,-.91f,.29f,"refresh",[this]{
            if(page==Leaderboard)data.requestBoard(modes[selectedMode],boardPage,search);
            else if(!slug.empty())data.requestPlayer(slug);else data.refresh();
        });
        const std::string status=page==Leaderboard?"enter / view player":data.profileLoading&&slug.empty()?"updating profile...":"esc / back";
        ink(-.40f,-.91f,.030f,status,.85f,muted);
        if(available()&&!data.message.empty()&&slug.empty())ink(-.42f,-.81f,.028f,data.message,.84f,muted);
        focus=std::max(0,std::min(int(buttons.size())-1,focus));
    }
    void activate() {if(focus>=0&&focus<int(buttons.size())) {auto action=buttons[focus].activate;action();}}
    void OnRender() override {data.tick();}
    void HandleEvent(SDL_Event event) override {
        if(event.type==SDL_MOUSEMOTION||event.type==SDL_MOUSEBUTTONDOWN) {
            if(event.type==SDL_MOUSEBUTTONDOWN&&event.button.button!=SDL_BUTTON_LEFT)return;
            int px=event.type==SDL_MOUSEMOTION?event.motion.x:event.button.x;
            int py=event.type==SDL_MOUSEMOTION?event.motion.y:event.button.y;
#ifdef _WIN32
            if(event.type==SDL_MOUSEBUTTONDOWN) {
                SDL_SysWMinfo info={};SDL_VERSION(&info.version);POINT point;
                if(SDL_GetWMInfo(&info)>0&&GetCursorPos(&point)&&ScreenToClient(info.window,&point)) {px=point.x;py=point.y;}
            }
#endif
            const float x=(2.f*px/sr_screenWidth-1)/contentScaleX(),y=(1-2.f*py/sr_screenHeight)/contentScaleY();
            for(size_t i=0;i<buttons.size();++i) {const auto& b=buttons[i];if(x>=b.left&&x<=b.right&&y>=b.bottom&&y<=b.top) {
                focus=int(i);
                if(event.type==SDL_MOUSEBUTTONDOWN) {SDL_Event enter={};enter.type=SDL_KEYDOWN;enter.key.keysym.sym=SDLK_RETURN;uMenu::HandleEvent(enter);}
                return;
            }}return;
        }
        if(event.type!=SDL_KEYDOWN)return;
        const auto key=event.key.keysym.sym;
        if(key==SDLK_ESCAPE) {if(data.connecting)data.cancel();uMenu::HandleEvent(event);return;}
        if(key==SDLK_TAB) {if(!buttons.empty())focus=(focus+int(buttons.size())+((event.key.keysym.mod&KMOD_SHIFT)?-1:1))%int(buttons.size());return;}
        if(key==SDLK_UP||key==SDLK_DOWN||key==SDLK_LEFT||key==SDLK_RIGHT) {
            if(buttons.empty())return;
            const auto& current=buttons[focus];const float x=(current.left+current.right)/2,y=(current.bottom+current.top)/2;
            float best=std::numeric_limits<float>::max();int next=focus;
            for(size_t i=0;i<buttons.size();++i)if(int(i)!=focus) {
                const auto& b=buttons[i];const float dx=(b.left+b.right)/2-x,dy=(b.bottom+b.top)/2-y;
                const bool vertical=key==SDLK_UP||key==SDLK_DOWN;
                const float along=vertical?(key==SDLK_UP?dy:-dy):(key==SDLK_RIGHT?dx:-dx);
                const float across=vertical?dx:dy;const float cost=along*along+across*across*4;
                if(along>.01f&&cost<best) {best=cost;next=int(i);}
            }focus=next;return;
        }
        if(key==SDLK_RETURN||key==SDLK_KP_ENTER||key==SDLK_SPACE)uMenu::HandleEvent(event);
    }
public:
#ifdef AA_TEST_DRIVER
    void VerifyLayout() {
        const int previous=focus;
        for(size_t i=0;i<buttons.size();++i) {
            const auto& b=buttons[i];
            const float l=contentX(b.left),r=contentX(b.right),top=contentY(b.top),bottom=contentY(b.bottom);
            if(l<-1||r>1||bottom<-1||top>1||(r-l)*sr_screenWidth/2<24||(top-bottom)*sr_screenHeight/2<24)
                throw std::runtime_error("personal control is outside the viewport or too small");
            for(size_t j=0;j<i;++j) {
                const auto& other=buttons[j];
                if(std::min(b.right,other.right)>std::max(b.left,other.left)&&std::min(b.top,other.top)>std::max(b.bottom,other.bottom))
                    throw std::runtime_error("personal controls overlap");
            }
            SDL_Event motion={};motion.type=SDL_MOUSEMOTION;
            motion.motion.x=Uint16(std::round((1+(l+r)/2)*sr_screenWidth/2));
            motion.motion.y=Uint16(std::round((1-(top+bottom)/2)*sr_screenHeight/2));
            HandleEvent(motion);
            if(focus!=int(i))throw std::runtime_error("personal pointer focus does not match rendered control");
        }
        focus=previous;
    }
#endif
    PersonalMenu(Page target,int mode,const std::string& player):uMenu(tOutput("personal"),false),page(target),slug(player),selectedMode(mode) {
        SetCustomChrome();SetPlainBackground();
        if(page==Leaderboard)data.requestBoard(modes[selectedMode],0);
        else if(!slug.empty()&&data.publicSlug!=slug)data.requestPlayer(slug);
    }
};

Canvas::Canvas(PersonalMenu& menu):uMenuItem(&menu,tOutput("")),owner(menu) {}
void Canvas::RenderBackground() {uMenuItem::RenderBackground();owner.draw();}
void Canvas::Enter() {owner.activate();}
void openPage(Page page,int mode,const std::string& slug) {
    prepareRanks();PersonalMenu menu(page,mode,slug);Canvas canvas(menu);menu.Enter();
}
class HomeMenu:public uMenu {
public:
    bool accountFocused=false;
    HomeMenu():uMenu(tOutput("retrocycles"),false) {
        SetCenter(-.78f);SetTop(.19f);SetBot(-.55f);SetRowSpacing(.078f);
    }
    void OnRender() override {service().tick();}
    void account() {openPage(Profile);accountFocused=false;}
    void HandleEvent(SDL_Event event) override {
        if(event.type==SDL_MOUSEMOTION||event.type==SDL_MOUSEBUTTONDOWN) {
            int px=event.type==SDL_MOUSEMOTION?event.motion.x:event.button.x;
            int py=event.type==SDL_MOUSEMOTION?event.motion.y:event.button.y;
#ifdef _WIN32
            if(event.type==SDL_MOUSEBUTTONDOWN) {
                SDL_SysWMinfo info={};SDL_VERSION(&info.version);POINT point;
                if(SDL_GetWMInfo(&info)>0&&GetCursorPos(&point)&&ScreenToClient(info.window,&point)) {px=point.x;py=point.y;}
            }
#endif
            accountFocused=std::abs(px-sr_screenWidth*.95f)<=24 && std::abs(py-sr_screenHeight*.065f)<=24;
            if(accountFocused) {
                if(event.type==SDL_MOUSEBUTTONDOWN&&event.button.button==SDL_BUTTON_LEFT)account();
                return;
            }
        }
        if(event.type==SDL_KEYDOWN) {
            const auto key=event.key.keysym.sym;
            if(key==SDLK_TAB) {accountFocused=!accountFocused;return;}
            if(accountFocused&&(key==SDLK_RETURN||key==SDLK_KP_ENTER||key==SDLK_SPACE)) {account();return;}
            if(accountFocused&&key==SDLK_ESCAPE) {accountFocused=false;return;}
            accountFocused=false;
        }
        uMenu::HandleEvent(event);
    }
    void overlay() {
        accountIcon(.90f,.87f,accountFocused);
        if(accountFocused)text(.45f,.87f,.037f,service().connected?"my profile":"sign in",.38f,true);
    }
};
class HomeRow:public ActionRow {
    HomeMenu& home;
public:
    HomeRow(HomeMenu& menu,const char* label,std::function<void()> fn,const char* help=""):ActionRow(menu,label,std::move(fn),help),home(menu) {}
    void RenderBackground() override {uMenuItem::RenderBackground();home.overlay();}
};
}
#ifdef AA_TEST_DRIVER
void aaTestPersonalLayout(uMenu* menu) {
    if(auto* personal=dynamic_cast<PersonalMenu*>(menu))personal->VerifyLayout();
}
#endif
void sr_ClassicPersonalHome(void(*play)(),void(*settings)(),void(*help)()) {
    HomeMenu menu;
    HomeRow quit(menu,"quit",[&menu]{menu.Exit();},"close retrocycles.");
    HomeRow guide(menu,"how to play",help,"read the rules and default controls.");
    HomeRow setup(menu,"settings",settings,"change player, display and audio settings.");
    HomeRow board(menu,"leaderboards",[]{chooseMode(Leaderboard);},"public rankings by game mode.");
    HomeRow profile(menu,"my profile",[]{openPage(Profile);},"your ranks and recent matches.");
    HomeRow start(menu,"play",play,"choose online or practice.");
    menu.SetGroupGapBefore(quit.GetID(),.04f);
    menu.Enter();
}
#endif
