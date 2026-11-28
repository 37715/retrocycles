// Native learning pages. GPL-2.0-or-later.
// Topics/reference: https://retrocyclesleague.com/resources?section=tutorials
#if defined(AA_LIGHT_EDITION) && !defined(DEDICATED)
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <shellapi.h>
#endif
#include "rLightSettings.h"
#include "rLightTheme.h"
#include "rScreen.h"
#include "uMenu.h"
#include "tConfiguration.h"
#include <algorithm>
#include <cctype>
#include <cmath>
#include <sstream>
#include <string>
#include <vector>
#ifdef AA_TEST_DRIVER
#include <fstream>
#include <cstdlib>
#endif

namespace {
const char* const league="https://retrocyclesleague.com/resources?section=tutorials";
const char* const modes="https://retrocyclesleague.com/modes";
struct Guide {const char* label;const char* title;const char* body;const char* note;};
const Guide guides[]={
    {"speed & control","speed & control",
     "ride parallel to a trail to gain speed. your own trail works too; a narrow gap between two trails can give a stronger boost.\n\n"
     "more speed means less time to react. hold brake to slow down, or use toggle brake. limited brakes recharge when released.",
     "speed and braking depend on the server."},
    {"turn timing","turn timing",
     "a server sets the minimum delay between turns. at higher speeds, you cover more distance during that delay. leave enough room.\n\n"
     "practise r-r-r-l or l-l-l-r to reverse alongside your trail and grind for speed. extra turn keys can help; one per direction also works.",
     "r = right, l = left; relative to your bike."},
    {"rubber","rubber & wall contact",
     "rubber can briefly slow your bike near a collision. it buys time to turn, but cannot carry you through a trail.\n\n"
     "turn away before it runs out, then let it recover. watch your meter and practise wall contact locally before using it in a match.",
     "available rubber and recovery vary by server."}
};
std::vector<std::string> wrapGuide(const char* body,float height,float width) {
    std::vector<std::string> lines;
    std::istringstream paragraphs(body);std::string paragraph;
    while(std::getline(paragraphs,paragraph)) {
        if(paragraph.empty()){lines.emplace_back();continue;}
        std::istringstream words(paragraph);std::string word,line;
        while(words>>word) {
            const auto next=line.empty()?word:line+" "+word;
            if(!line.empty() && sr_LightTextWidth(next.c_str(),height)>width) {lines.push_back(line);line=word;}
            else line=next;
        }
        if(!line.empty())lines.push_back(line);
    }
    return lines;
}
void text(float x,float y,float size,const char* value,bool muted=false,float available=.88f) {
    sr_LightFitText(value,size,available);
    rTextField::SetDefaultColor(muted?tColor(.58f,.65f,.75f,1):tColor(.88f,.91f,.97f,1));
    rTextField::SetBlendColor(tColor(1,1,1,1));
    DisplayTextAutoWidth(x,y,value,size,-1);RenderEnd(true);
}
void arrow(float x,float y,float dx,float dy) {
    const float length=std::sqrt(dx*dx+dy*dy);if(length<.0001f)return;
    dx/=length;dy/=length;
    BeginLines();glVertex2f(x,y);glVertex2f(x-dx*.025f+dy*.012f,y-dy*.025f-dx*.012f);
    glVertex2f(x,y);glVertex2f(x-dx*.025f-dy*.012f,y-dy*.025f+dx*.012f);RenderEnd(true);
}
void illustration(int topic) {
    glPushAttrib(GL_ENABLE_BIT|GL_LINE_BIT|GL_CURRENT_BIT);glDisable(GL_TEXTURE_2D);
    glLineWidth(2);glColor4f(.26f,.78f,.83f,1);
    if(topic==0) {
        BeginLines();glVertex2f(.02f,-.53f);glVertex2f(.88f,-.53f);
        glVertex2f(.02f,-.68f);glVertex2f(.88f,-.68f);RenderEnd(true);
        glColor4f(.91f,.92f,.96f,1);
        BeginLines();glVertex2f(.10f,-.605f);glVertex2f(.78f,-.605f);RenderEnd(true);arrow(.78f,-.605f,1,0);
        text(.02f,-.78f,.036f,"follow a trail; keep space to turn.",true);
    } else if(topic==1) {
        for(int side=0;side<2;++side) {
            const float x=.02f+.46f*side,y=side?-.70f:-.49f,sign=side?1.f:-1.f;
            const float points[][2]={{x,y},{x+.34f,y},{x+.34f,y+sign*.19f},
                {x+.19f,y+sign*.19f},{x+.19f,y+sign*.045f},{x+.03f,y+sign*.045f}};
            glDisable(GL_TEXTURE_2D);glColor4f(.26f,.78f,.83f,1);BeginLineStrip();for(const auto& p:points)glVertex2f(p[0],p[1]);RenderEnd(true);
            arrow(points[5][0],points[5][1],-1,0);
            for(int n=1;n<=4;++n)text(points[n][0]+.006f,points[n][1]+(n==1?.025f:-sign*.027f),.027f,std::to_string(n).c_str());
            text(x,-.79f,.037f,side?"l-l-l-r":"r-r-r-l",true,.40f);
        }
    } else {
        BeginLines();glVertex2f(.70f,-.48f);glVertex2f(.70f,-.72f);RenderEnd(true);
        glColor4f(.91f,.92f,.96f,1);BeginLineStrip();glVertex2f(.04f,-.64f);glVertex2f(.62f,-.64f);glVertex2f(.62f,-.49f);RenderEnd(true);
        arrow(.62f,-.49f,0,1);
        aaLightRect(.05f,-.74f,.45f,-.73f,.14f,.18f,.22f);
        aaLightRect(.05f,-.74f,.32f,-.73f,.27f,.80f,.50f);
        text(.02f,-.81f,.036f,"turn away while rubber remains.",true);
    }
    glPopAttrib();
}
bool openLink(const char* url) {
    // Only the two fixed destinations exposed by this menu can be opened.
    if(std::string(url)!=league && std::string(url)!=modes)return false;
#ifdef AA_TEST_DRIVER
    std::ofstream("help-links-checks.txt",std::ios::app)<<url<<'\n';return true;
#elif defined(_WIN32)
    return reinterpret_cast<INT_PTR>(ShellExecuteA(nullptr,"open",url,nullptr,nullptr,SW_SHOWNORMAL))>32;
#else
    return false;
#endif
}
struct HelpMenu: uMenu {
    int topic=0;
    std::string error;
    HelpMenu():uMenu(tOutput("how to play"),false) {SetPlainBackground();SetCenter(-.87f);SetTop(.61f);}
    void Draw() {
        const auto& guide=guides[topic];
        const float height=sr_ClassicMenuTextHeight()*.80f;
        text(.02f,.51f,sr_ClassicMenuTextHeight(),guide.title);
        float y=.39f;
        for(const auto& line:wrapGuide(guide.body,height,.87f)) {text(.02f,y,height,line.c_str());y-=height*1.30f;}
        text(.02f,-.39f,.034f,guide.note,true);
        illustration(topic);
        float errorY=-.32f;
        for(const auto& line:wrapGuide(error.c_str(),.033f,.80f)) {
            text(-.87f,errorY,.033f,line.c_str(),true,.80f);errorY-=.052f;
        }
    }
};
class HelpAction:public uMenuItemAction {
    HelpMenu& owner;int action;
public:
    HelpAction(HelpMenu& menu,int kind,const char* label,const char* help):
        uMenuItemAction(&menu,tOutput(label),tOutput(help)),owner(menu),action(kind) {}
    void RenderBackground() override {uMenuItemAction::RenderBackground();owner.Draw();}
    void Render(REAL x,REAL y,REAL alpha=1,bool selected=false) override {
        uMenuItemAction::Render(x,y,alpha,selected);
        if(action>=4 && pointerValid) {
            const float height=sr_ClassicMenuTextHeight()*.42f;
            const float iconWidth=height*sr_screenHeight/sr_screenWidth;
            const float iconX=pointerRight+.014f+iconWidth*.5f;
            sr_LightIcon(sr_ExternalLink,iconX,y,height,
                selected?.98f:.68f,selected?.44f:.74f,selected?.44f:.83f,alpha);
            PointerBounds(pointerLeft,pointerBottom,iconX+iconWidth*.5f+.006f,pointerTop);
        }
    }
    void Enter() override {
        owner.error.clear();
        if(action<3)owner.topic=action;
        else if(!openLink(action==4?modes:league))owner.error="could not open your browser. visit retrocyclesleague.com/resources.";
    }
};
class HelpBack:public uMenuItemExit {
    HelpMenu& owner;
public:
    explicit HelpBack(HelpMenu& menu):uMenuItemExit(&menu,tOutput("back"),tOutput("return to the main menu.")),owner(menu) {}
    void RenderBackground() override {uMenuItemExit::RenderBackground();owner.Draw();}
};
}
void sr_ClassicHelpMenu() {
    HelpMenu menu;
    HelpBack back(menu);
    HelpAction source(menu,5,"league tutorials","open the full tutorials in your web browser.");
    HelpAction gameModes(menu,4,"game modes","open the league's game mode guides in your web browser.");
    menu.SetGroupGapBefore(gameModes.GetID(),.04f);
    HelpAction rubber(menu,2,guides[2].label,"learn how to use rubber and recover from wall contact.");
    HelpAction timing(menu,1,guides[1].label,"learn turn delay and the two triple-turn sequences.");
    HelpAction speed(menu,0,guides[0].label,"learn wall acceleration and braking.");
    menu.Enter();
}
#ifdef AA_TEST_DRIVER
void aaTestClassicHelp() {
    const auto config=tConfItemBase::GetConfItemMap().at(tString("RETROCYCLES_MENU_FONT_SIZE"));
    std::ostringstream before;config->WriteVal(before);bool ok=true;
    for(int size:{0,1}) {
        std::istringstream input(std::to_string(size));config->ReadVal(input);
        const float height=sr_ClassicMenuTextHeight()*.80f;
        for(const auto& guide:guides) {
            const auto lines=wrapGuide(guide.body,height,.87f);
            ok=ok && .39f-height*1.30f*(lines.size()-1)>-.34f;
            for(const auto& line:lines)ok=ok && sr_LightTextWidth(line.c_str(),height)<=.87f;
            for(const char* string:{guide.label,guide.title,guide.body,guide.note})
                for(const char* c=string;*c;++c)ok=ok && !std::isupper(static_cast<unsigned char>(*c));
        }
    }
    std::istringstream restore(before.str());config->ReadVal(restore);
    ok=ok && !openLink("file:///unexpected") && openLink(league) && openLink(modes);
    std::ofstream("help-checks.txt")<<(ok?"PASS":"FAIL")<<": lowercase guide content fits above diagrams at both font sizes; fixed source links and no arbitrary launch targets.\n";
    if(!ok)std::exit(114);
}
#endif
#endif
