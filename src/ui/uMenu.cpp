/*

*************************************************************************

ArmageTron -- Just another Tron Lightcycle Game in 3D.
Copyright (C) 2000  Manuel Moos (manuel@moosnet.de)
Copyright (C) 2004  Armagetron Advanced Team (http://sourceforge.net/projects/armagetronad/)

**************************************************************************

This program is free software; you can redistribute it and/or
modify it under the terms of the GNU General Public License
as published by the Free Software Foundation; either version 2
of the License, or (at your option) any later version.

This program is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with this program; if not, write to the Free Software
Foundation, Inc., 59 Temple Place - Suite 330, Boston, MA  02111-1307, USA.

***************************************************************************

*/

#include "tSysTime.h"
#include "uMenu.h"
#include "rSysdep.h"
#include "rScreen.h"
#include "rViewport.h"
#include "tString.h"
#include "math.h"
#include "uInputQueue.h"
#include "rConsole.h"
#include "uInput.h"
#include "tDirectories.h"
//#include "tRecording.h"
#include "tToDo.h"
#include "tException.h"

#ifndef DEDICATED
#include "rRender.h"
#include "rSDL.h"
#endif

#include <vector>
#include <memory>
#include <algorithm>
#ifdef AA_TEST_DRIVER
#include <fstream>
#include <set>
#include <sstream>
#include "tConfiguration.h"
#endif
#include "rLightTheme.h"
#include "rLightFont.h"
#include "rLightUI.h"
#if defined(AA_LIGHT_EDITION) && !defined(DEDICATED)
#include "eSound.h"
#include "rClassicAudio.h"
#include "rLightSettings.h"
static void lightMenuSound(bool activate) {sr_ClassicMenuSound(activate);}

#endif

FUNCPTR  uMenu::idle(NULL);

bool uMenu::wrap=true;
uMenu::QuickExit uMenu::quickexit=uMenu::QuickExit_Off;
bool uMenu::exitToMain=false;

// *****************************************************

#ifdef SLOPPYLOCALE
uMenu::uMenu(const char *t="",bool exit_item)
        :exitFlag(0),spaceBelow(.4),title(t){
    if (exit_item) new uMenuItemExit(this);
#if defined(AA_LIGHT_EDITION) && !defined(DEDICATED)
    center=-.55f;
#else
    center=0;
#endif
    menuTop=.7;
    menuBot=-.7;
    yOffset=0;
    selected = 10000000;
}
#endif

uMenu::uMenu(const tOutput &t,bool exit_item)
        :exitFlag(0),spaceBelow(.4),title(t){
    if (exit_item) new uMenuItemExit(this);
#if defined(AA_LIGHT_EDITION) && !defined(DEDICATED)
    center=-.55f;
#else
    center=0;
#endif
    menuTop=.7;
    menuBot=-.7;
    yOffset=0;
    selected = 100000000;
}

uMenu::~uMenu(){
    for (int i=items.Len()-1;i>=0;i--)
        delete items[i];
}

void uMenu::ReverseItems(){
    tList<uMenuItem> dummy;
    dummy.Swap( items );

    for (int i=dummy.Len()-1; i>=0; i--){
        uMenuItem *x = dummy[i];
        dummy.Remove(x, x->idnum);
        items.Add  (x, x->idnum);
    }
}

//static REAL text_height=rCHEIGHT_NORMAL;
//static REAL text_width=rCWIDTH_NORMAL;

static REAL MenuTextHeight() {
#if defined(AA_LIGHT_EDITION) && !defined(DEDICATED)
    // Resolve every frame so the display preference updates the current menu.
    return sr_ClassicMenuTextHeight();
#else
    return .11;
#endif
}
#ifndef DEDICATED
#ifdef AA_LIGHT_EDITION
static REAL text_width=.050;
#else
static REAL text_width=.05;
#endif
#endif

#ifndef DEDICATED
static REAL titlefac=1.2;
#endif
int menuentries=0;

REAL uMenu::YPos(int num){
#if defined(AA_LIGHT_EDITION) && !defined(DEDICATED)
    return num==FooterIndex()?FooterY():ContentTop()-RowOffset(num)+yOffset-menuTop;
#else
    return yOffset-MenuTextHeight()*(menuentries-num);
#endif
}

#if defined(AA_LIGHT_EDITION) && !defined(DEDICATED)
void uMenu::SetFooter(int index) {
    footerItem=index>=0 && index<items.Len()?items[index]:nullptr;
}
void uMenu::SetGroupGapBefore(int index,REAL gap) {
    if(index>=0 && index<items.Len())items[index]->groupGapBefore=std::max(0.f,std::min(.25f,gap));
}
int uMenu::FooterIndex() const {
    for(int i=0;i<items.Len();++i)if(items(i)==footerItem)return i;
    return -1;
}
REAL uMenu::RowOffset(int index) const {
    REAL offset=0;bool first=true;
    for(int i=items.Len()-1;i>=0;--i)if(items(i)!=footerItem) {
        if(!first) {
            // The home page's first row has a larger type size; preserve a real
            // gap below it without spreading out the remaining compact rows.
            const bool afterPlay=!plainBackground && tString(title)=="retrocycles" && i==items.Len()-2;
            offset+=afterPlay?std::max(rowSpacing,sr_ClassicMenuTextHeight(true,true)):rowSpacing;
        }
        offset+=items(i)->groupGapBefore;
        if(i==index)return offset;
        first=false;
    }
    return offset;
}
REAL uMenu::ContentHeight() const {return RowOffset(-1);}
REAL uMenu::FooterY() const {
    if(items.Len()==1)return ContentTop();
    return std::max(menuBot+.055f,ContentTop()-ContentHeight()-rowSpacing-.04f);
}
REAL uMenu::ContentBottom() const {
    return FooterIndex()>=0?FooterY()+rowSpacing+.04f:menuBot+.04f;
}
void uMenu::UpdateLightLayout() {
    const REAL bottom=std::min(ContentTop(),ContentBottom());
    const REAL maximum=std::max(0.f,ContentHeight()-(ContentTop()-bottom));
    yOffset=menuTop+std::max(0.f,std::min(maximum,yOffset-menuTop));
    if(selected>=0 && selected<items.Len() && selected!=FooterIndex()) {
        const REAL y=YPos(selected);
        if(y<bottom)yOffset+=bottom-y;
        if(y>ContentTop())yOffset+=ContentTop()-y;
        yOffset=menuTop+std::max(0.f,std::min(maximum,yOffset-menuTop));
    }
}
void uMenu::MoveSelection(int direction,int count) {
    if(items.Len()==0)return;
    std::vector<int> order;
    for(int i=items.Len()-1;i>=0;--i)if(items[i]!=footerItem)order.push_back(i);
    if(FooterIndex()>=0)order.push_back(FooterIndex());
    auto found=std::find(order.begin(),order.end(),selected);
    int position=found==order.end()?0:static_cast<int>(found-order.begin());
    position-=direction*count;
    if(wrap)position=(position%static_cast<int>(order.size())+order.size())%order.size();
    else position=std::max(0,std::min(static_cast<int>(order.size())-1,position));
    selected=order[position];
    items[selected]->DisplayHelp(false,0,0);
}
void uMenu::RenderLightItems() {
    for(int i=0;i<items.Len();++i)items[i]->pointerValid=false;
    drawingItems=true;
    const REAL bottom=ContentBottom(),top=ContentTop();
    const int footer=FooterIndex();
    const auto render=[&](int index) {
        const REAL y=YPos(index);
        if(index!=footer && (y<bottom-.0001f || y>top+.0001f))return;
        auto item=items[index];
        item->Render(center,y,1,index==selected);
        if(index!=footer && item->pointerValid) {
            item->pointerBottom=std::max(item->pointerBottom,bottom-.035f);
            item->pointerTop=std::min(item->pointerTop,top+.035f);
            if(item->pointerBottom>item->pointerTop)item->pointerValid=false;
        }
    };
    if(selected>=0 && selected<items.Len() && selected!=footer)render(selected);
    for(int i=items.Len()-1;i>=0;--i)if(i!=selected && i!=footer)render(i);
    if(footer>=0)render(footer);
    drawingItems=false;
}
#endif


static inline void arrow(REAL x,REAL y,REAL dy,REAL size){
#ifndef DEDICATED
    if (sr_glOut){
        BeginLineLoop();
        Vertex(x,y+2*dy*size);
        Vertex(x+size,y);
        Vertex(x+.3*size,y);
        Vertex(x+.3*size,y-2*dy*size);
        Vertex(x-.3*size,y-2*dy*size);
        Vertex(x-.3*size,y);
        Vertex(x-size,y);
        RenderEnd();
    }
#endif
}

static bool s_globalRepeat = false;

#ifndef DEDICATED
static bool disphelp=false;
static REAL lastkey;
#endif

// inhibit console newline display while in a menu, it causes flickering
static bool su_inMenu = false;
#if defined(AA_LIGHT_EDITION) && !defined(DEDICATED)
static uMenu* su_currentMenu=0;
static const char* const su_productName = "retrocycles";
bool uMenu::BackgroundHasArtwork() {return !su_currentMenu || (!su_currentMenu->plainBackground && (tString(su_currentMenu->title)==su_productName || tString(su_currentMenu->title)=="play"));}
#endif
#ifdef AA_TEST_DRIVER
uMenu* aa_testMenu=0;
void aaTestRestoreMenuActive(bool active){su_inMenu=active;}
#endif
bool uMenu::MenuActive()
{
    return su_inMenu;
}
#if defined(AA_TEST_DRIVER) && defined(AA_LIGHT_EDITION) && !defined(DEDICATED)
void aaTestMenuDetails() {
    struct Row: uMenuItemAction {
        Row(uMenu* m,const char* label):uMenuItemAction(m,tOutput(label),tOutput("")){} void Enter() override {}
    };
    struct Menu: uMenu {
        Menu(const char* label):uMenu(tOutput(label),false) {SetTop(.61f);SetCenter(-.8f);}
        float offset(int i) const {return RowOffset(i);}
        std::vector<unsigned char> capture(uMenuItem& row,bool clip) {
            glDisable(GL_SCISSOR_TEST);glClearColor(0,0,0,1);glClear(GL_COLOR_BUFFER_BIT);
            drawingItems=clip;row.Render(0,ContentBottom(),1,false);drawingItems=false;RenderEnd(true);
            std::vector<unsigned char> result(sr_screenWidth*sr_screenHeight*3);
            glReadBuffer(GL_BACK);glPixelStorei(GL_PACK_ALIGNMENT,1);
            glReadPixels(0,0,sr_screenWidth,sr_screenHeight,GL_RGB,GL_UNSIGNED_BYTE,result.data());return result;
        }
    };
    auto config=tConfItemBase::GetConfItemMap().at(tString("RETROCYCLES_MENU_FONT_SIZE"));
    std::ostringstream before;config->WriteVal(before);bool ok=true;std::ofstream report("menu-details-checks.txt");
    for(int size:{0,1}) {
        std::istringstream value(std::to_string(size));config->ReadVal(value);
        Menu help("how to play");help.SetPlainBackground();uMenuItemExit back(&help,tOutput("back"));Row link(&help,"league tutorials gypqj");
        auto reference=help.capture(link,false);auto clipped=help.capture(link,true);
        bool intact=reference==clipped;ok=ok && intact;
        report<<(intact?"PASS":"FAIL")<<": bottom-row descenders match unclipped text, font="<<size<<"\n";
        Menu home("retrocycles");Row quit(&home,"quit"),how(&home,"how to play"),settings(&home,"settings"),play(&home,"play");
        bool gap=home.offset(settings.GetID())-home.offset(play.GetID())>=sr_ClassicMenuTextHeight(true,true);
        ok=ok && gap;report<<(gap?"PASS":"FAIL")<<": play row leaves space for its larger font, font="<<size<<"\n";
    }
    std::istringstream restore(before.str());config->ReadVal(restore);report.close();if(!ok)std::exit(117);
}
void aaTestClassicMenuLayout() {
    struct FixtureRow: uMenuItemAction {
        bool capture=false;
        int captured=0;
        explicit FixtureRow(uMenu* menu):uMenuItemAction(menu,tOutput("long list action"),tOutput("layout fixture")) {}
        void Enter() override {}
        bool CapturesPointer() const override {return capture;}
        bool Event(SDL_Event&) override {if(capture){++captured;return true;}return false;}
    };
    struct FixtureMenu: uMenu {
        int phase=0;
        REAL footerY=0,middleOffset=0;
        bool complete=false;
        FixtureMenu():uMenu(tOutput("long list layout test"),false) {SetPlainBackground();}
        int Footer() const {return FooterIndex();}
        void CheckCompact() {
            SetSelected(NumItems()-1);UpdateLightLayout();
            Check(std::abs(YPos(1)-YPos(0)-rowSpacing-.04f)<.001f,"short menu back uses one modest group gap");
        }
        void Check(bool value,const char* issue) {
            std::ofstream("menu-layout-checks.txt",std::ios::app)<<(value?"PASS: ":"FAIL: ")<<issue<<'\n';
            if(!value)std::exit(113);
        }
        void CheckFooter() {
            const auto back=Item(0);
            Check(back->pointerValid,"back remains visible at every list position");
            const REAL y=(back->pointerTop+back->pointerBottom)*.5f;
            if(phase==2)footerY=y;
            else Check(std::abs(y-footerY)<.001f,"back stays pinned while the list scrolls");
            for(int i=1;i<NumItems();++i)if(Item(i)->pointerValid) {
                Check(Item(i)->pointerBottom>back->pointerTop+.025f,"visible row text and hitboxes stay clear of footer");
                if(i+1<NumItems() && Item(i+1)->pointerValid)
                    Check(Item(i+1)->pointerBottom>Item(i)->pointerTop+.008f,"adjacent compact rows have separate glyph hitboxes at the selected font size");
            }
        }
        void OnRender() override {
            switch(phase++) {
            case 0: break;
            case 1:
                CheckFooter();
                Check(std::abs(YPos(70)-YPos(69)-rowSpacing-.04f)<.001f,"group gap stays attached through item reversal");
                SetSelected(35);break;
            case 2: {
                CheckFooter();middleOffset=yOffset;
                auto row=static_cast<FixtureRow*>(Item(selected));row->capture=true;
                SDL_Event wheel={};wheel.type=SDL_MOUSEBUTTONDOWN;wheel.button.button=SDL_BUTTON_WHEELDOWN;
                HandleEvent(wheel);
                Check(selected==35 && row->captured==1,"active input capture receives wheel before list navigation");
                row->capture=false;HandleEvent(wheel);
                Check(selected==32,"wheel advances through long-list rows");
                wheel.type=SDL_MOUSEBUTTONUP;
                wheel.button.x=Uint16((row->pointerLeft+row->pointerRight+2)*sr_screenWidth/4);
                wheel.button.y=Uint16((2-row->pointerBottom-row->pointerTop)*sr_screenHeight/4);
                HandleEvent(wheel);Check(selected==32,"wheel release cannot restore stale hovered focus");
                SetSelected(0);break;
            }
            case 3: {
                CheckFooter();
                Check(std::abs(yOffset-middleOffset)<.001f,"focusing back leaves the scrolled list in place");
                SetSelected(1);break;
            }
            case 4: {
                CheckFooter();
                SDL_Event key={};key.type=SDL_KEYDOWN;key.key.keysym.sym=SDLK_DOWN;HandleEvent(key);
                Check(selected==0,"keyboard reaches footer from the last content row");
                SetSelected(35);break;
            }
            case 5: {
                CheckFooter();
                SDL_Event click={};click.type=SDL_MOUSEBUTTONDOWN;click.button.button=SDL_BUTTON_LEFT;
                click.button.x=Uint16((Item(0)->pointerLeft+Item(0)->pointerRight+2)*sr_screenWidth/4);
                click.button.y=Uint16((2-Item(0)->pointerBottom-Item(0)->pointerTop)*sr_screenHeight/4);
                HandleEvent(click);Check(exitFlag,"footer click exits directly from the middle of a long list");
                complete=true;break;
            }
            default:Check(false,"fixture completes without a menu loop");
            }
        }
    };
    // A render callback has no config-command access context. Exercise the
    // registered preference directly, as the display and help fixtures do.
    auto fontConfig=tConfItemBase::GetConfItemMap().at(tString("RETROCYCLES_MENU_FONT_SIZE"));
    std::ostringstream previousFont;fontConfig->WriteVal(previousFont);
    for(int fontSize:{0,1}) {
        std::istringstream config(std::to_string(fontSize));
        fontConfig->ReadVal(config);
        FixtureMenu menu;
        menu.Check(sr_ClassicMenuTextHeight()==(fontSize?.078f:.050f),"layout fixture applies requested font size");
        std::vector<std::unique_ptr<FixtureRow>> rows;
        for(int i=0;i<70;++i)rows.emplace_back(new FixtureRow(&menu));
        uMenuItemExit back(&menu,tOutput("back"),tOutput("return to fixture caller"));
        menu.SetGroupGapBefore(rows[1]->GetID());
        menu.ReverseItems(); // Same construction/reversal as the combined binds menu.
        menu.Check(menu.Footer()==back.GetID(),"footer identity survives item reversal");
        menu.SetSelected(menu.NumItems()-1);menu.Enter();
        menu.Check(menu.complete,"long-list top, middle, bottom and footer interaction completed");
        FixtureMenu small;
        uMenuItemExit smallBack(&small,tOutput("back"));FixtureRow first(&small),second(&small);
        small.CheckCompact();
        FixtureMenu other;
        uMenuItemExit resume(&other,tOutput("resume"));
        other.Check(other.Footer()==-1,"resume is not automatically pinned as back");
    }
    std::istringstream restore(previousFont.str());
    fontConfig->ReadVal(restore);
}
#endif
static rNoAutoDisplayAtNewlineCallback su_noNewline( uMenu::MenuActive );
// static rSmallConsoleCallback su_smallConsole( su_InMenu );

void uMenu::OnEnter(){
#if defined(AA_LIGHT_EDITION) && !defined(DEDICATED)
    struct MenuScope {
        uMenu* previous;
        explicit MenuScope(uMenu* menu):previous(su_currentMenu) {su_currentMenu=menu;menu->presentationStart=tRealSysTimeFloat();menu->lastFocus=-1;}
        ~MenuScope() {su_currentMenu=previous;if(previous) previous->presentationStart=tRealSysTimeFloat();}
    } menuScope(this);
    struct PointerScope {
        bool inMenu; int cursor;
        PointerScope():inMenu(su_inMenu),cursor(SDL_ShowCursor(SDL_QUERY)) {
            SDL_ShowCursor(SDL_ENABLE);
        }
        ~PointerScope() {su_inMenu=inMenu; SDL_ShowCursor(cursor);}
    } pointerScope;
#endif
#ifdef AA_TEST_DRIVER
    struct TestMenuScope {
        uMenu* previous;
        TestMenuScope(uMenu* current):previous(aa_testMenu) {aa_testMenu=current;}
        ~TestMenuScope() {aa_testMenu=previous;}
    } testMenuScope(this);
#endif
#ifndef DEDICATED
    bool localRepeat = false;
    float nextrepeat = 0.0f;
    static const float repeatdelay = 0.2f;
    static const float repeatrateStart  = 0.2f;
    static const float repeatrateMin  = 0.05f;
    static float repeatrate  = repeatrateStart;
    SDL_Event tEventRepeat;
#else
    return;
#endif

    // delete stuck keys, maybe a menu item catches key release events.
    su_ClearKeys();

    uCallbackMenuEnter::MenuEnter();
    su_inMenu = true;

    if (items.Len()<=0)
        return;

    exitFlag=0;
    yOffset=menuTop;
    REAL lastt=0;
    REAL ts=0;
    bool snapScroll = false;

#ifndef DEDICATED
    lastkey=tSysTimeFloat();
    static const REAL timeout=.5;
#endif

    while (!exitFlag && !quickexit && !exitToMain){
        st_DoToDo();
        tAdvanceFrame();

        ts=tSysTimeFloat()-lastt;
        lastt=tSysTimeFloat();
        if (ts>.2) ts=.2;

        if(snapScroll)
        {
            if(ts * 30 < 1)
                snapScroll = false;
        }
        else
        {
            if(ts * 15 > 1)
                snapScroll = true;
        }
        auto scrollBy = [this, snapScroll, ts](REAL delta)
        {
            if(snapScroll || fabsf(delta) < 1E-6)
            {
                yOffset += delta;
            }
            else
            {
                // almost standard exponential decay; the proximity factor makes it
                // approach the target position like t -> t^2 for negative t
                REAL proximity = std::min(1.0f, 10.0f * sqrtf(fabsf(delta)));
                REAL speed = std::min(1.0f, ts * 6 / proximity);
                yOffset += speed * delta;
            }
        };

        menuentries=items.Len();

        // clamp cursor
        if (selected < 0 )
            selected = 0;
        if ( selected >= items.Len())
            selected = items.Len()-1;

#ifndef DEDICATED
        {
            SDL_Event tEvent;
            uInputProcessGuard inputProcessGuard;
#ifdef AA_LIGHT_EDITION
            REAL eventTime;
            while (!exitFlag && !quickexit && !exitToMain && su_GetSDLInput(tEvent,eventTime,WantsTextInput()))
#else
            while (!exitFlag && !quickexit && !exitToMain && su_GetSDLInput(tEvent))
#endif
            {
                REAL entertime = tSysTimeFloat();

                switch (tEvent.type)
                {
                case SDL_KEYDOWN:
                    if ( tEvent.key.keysym.sym == SDLK_UNKNOWN )
                    {
                        // don't repeat unknown syms. They come from multi-key compositions and
                        // don't send keyup events when released.
                        break;
                    }
                    localRepeat = s_globalRepeat = true;
                    memcpy( &tEventRepeat, &tEvent, sizeof( SDL_Event ) );
                    nextrepeat = tSysTimeFloat() + repeatdelay;
                    break;
                case SDL_KEYUP:
                    localRepeat = s_globalRepeat = false;
                    repeatrate = repeatrateStart;
                    break;
                }

                this->HandleEvent( tEvent );

                // quit shortcut
                if ( quickexit )
                    break;

                if ( tSysTimeFloat() - entertime > 1 )
                {
                    localRepeat = s_globalRepeat = false;
                }
            }

            if ( localRepeat && s_globalRepeat && tSysTimeFloat() > nextrepeat )
            {
                this->HandleEvent( tEventRepeat );
                nextrepeat = tSysTimeFloat() + repeatrate;
                repeatrate *= .71;
                if ( repeatrate < repeatrateMin )
                    repeatrate = repeatrateMin;
            }
        }

        // we're about to render, last chance to make changes to the menu
        OnRender();

        // clamp cursor
        if (selected < 0 )
            selected = 0;
        if ( selected >= items.Len())
            selected = items.Len()-1;
#endif
        // quit shortcut
        if ( quickexit )
            break;


        menuBot=-1+spaceBelow;

        const REAL border=.3;
        const REAL smallborder=.1;

        menuentries=items.Len();

        REAL ysel=YPos(selected);

#if defined(AA_LIGHT_EDITION) && !defined(DEDICATED)
        UpdateLightLayout();
#else
        {
            REAL scrollUp = menuBot+border-ysel;
            if(scrollUp > 0)
                scrollBy(scrollUp);
        }
        {
            REAL scrollDown = menuTop-border-ysel;
            if(scrollDown < 0)
                scrollBy(scrollDown);
        }

        if (ysel<menuBot)
            yOffset+=(menuBot-ysel);

        if (ysel>menuTop-smallborder)
            yOffset+=(menuTop-smallborder-ysel);

        if (YPos(0)>menuBot+smallborder)
            yOffset+=menuBot+smallborder-YPos(0);

        if (YPos(menuentries-1)<menuTop-smallborder)
            yOffset+=menuTop-smallborder-YPos(menuentries-1);
#endif

#ifndef DEDICATED
        sr_ResetRenderState(true);
        items[selected]->RenderBackground();

        if (selected >= items.Len()) selected = items.Len()-1;
        if (items.Len() <= 0)
            return;

        if (sr_glOut && !exitFlag && !quickexit){
#ifdef AA_LIGHT_EDITION
            SDL_ShowCursor(SDL_ENABLE);
            for(int i=0;i<items.Len();++i) items[i]->pointerValid=false;
#endif
#if defined(AA_LIGHT_EDITION)
            if(!lightCustomChrome && !plainBackground && GetTop()>-.5f) {
                const double now=tRealSysTimeFloat();
                const float target=YPos(selected);
                if(lastFocus<0 || !sr_LightMenuMotion()) focusY=target;
                else focusY+=(target-focusY)*(1-std::exp(-float(std::max(0.,std::min(.1,now-focusTime)))*20));
                lastFocus=selected;focusTime=now;
                const tColor accent=sr_ClassicAccent();
                aaLightRect(center-.030f,focusY-.017f,center-.026f,focusY+.017f,accent.r_,accent.g_,accent.b_);
                aaLightRect(center-.030f,focusY-.017f,center-.016f,focusY-.017f+3.f/sr_screenHeight,accent.r_,accent.g_,accent.b_);
            }
#endif
#ifdef AA_LIGHT_EDITION
            RenderLightItems();
#else
            items[selected]->Render(center,YPos(selected),1,true);

            for (int i=items.Len()-1;i>=0;i--)
                if (i!=selected){
                    REAL y=YPos(i);
                    REAL alpha=1;
                    const REAL b=.1;
                    if (y<menuBot+b)
                        alpha=(y-menuBot)/b;
                    if (y>menuTop-b)
                        alpha=(menuTop-y)/b;
                    if (y>menuBot && y<menuTop)
                    {
                        rTextField::SetDefaultColor( tColor(1,1,1,1) );
                        rTextField::SetBlendColor( tColor(1,1,1,1) );
                        items[i]->Render(center,y,alpha,false);
                    }
                }
#endif

            rTextField::SetDefaultColor( tColor(1,1,1,1) );
            rTextField::SetBlendColor( tColor(1,1,1,1) );

#ifdef AA_LIGHT_EDITION
            rTextField::SetDefaultColor(tColor(.88f,.91f,.97f,1));
            rTextField::SetBlendColor(tColor(1,1,1,1));
            if(!lightCustomChrome) {
                const tString menuTitle(sr_LightLower(tString(title)).c_str());
                const bool home=menuTitle==su_productName;
                const float entrance=sr_LightMenuMotion()?std::exp(-float(tRealSysTimeFloat()-presentationStart)*9):0;
                const float titleX = center + .025f * entrance;
                if (home) {
                    constexpr char qualifier[] = "competitive";
                    constexpr float qualifierHeight = .058f;
                    constexpr float gap = .028f;
                    constexpr float titleY = .48f;
                    const float qualifierWidth = sr_LightTextWidth(qualifier, qualifierHeight);
                    const float available = std::min(1.34f, .9f - titleX) - qualifierWidth - gap;
                    float titleHeight = .215f;
                    sr_LightFitText(menuTitle, titleHeight, available);
                    const float qualifierX = titleX + sr_LightTextWidth(menuTitle, titleHeight) + gap;
                    const float qualifierY = titleY - .24f * (titleHeight - qualifierHeight);
                    ::DisplayTextAutoWidth(titleX, titleY, menuTitle, titleHeight, -1);
                    rTextField::SetDefaultColor(tColor(.65f,.72f,.83f,1));
                    ::DisplayTextAutoWidth(qualifierX, qualifierY, qualifier, qualifierHeight, -1);
                    rTextField::SetDefaultColor(tColor(.88f,.91f,.97f,1));
                } else {
                    ::DisplayTextAutoWidth(titleX, menuTop + MenuTextHeight() * titlefac, menuTitle, MenuTextHeight() * titlefac, -1);
                }
            }

#else
            Color(.6,.6,1,1);
            ::DisplayText(0,menuTop+MenuTextHeight()*titlefac,text_width*titlefac*rTextField::AspectWidthMultiplier(),MenuTextHeight()*titlefac,title,0);
#endif

            glDisable(GL_TEXTURE_2D);
            //glDisable(GL_TEXTURE);
#ifdef AA_LIGHT_EDITION
            if(!lightCustomChrome) {
                glPushAttrib(GL_ENABLE_BIT|GL_CURRENT_BIT|GL_LINE_BIT|GL_COLOR_BUFFER_BIT);
                glEnable(GL_BLEND);glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);glLineWidth(1.5f);
                Color(.40f,.49f,.57f,.8f);
                auto chevron=[](REAL y,REAL direction) {
                    const REAL dx=16.f/sr_screenWidth,dy=8.f/sr_screenHeight;
                    BeginLineStrip();glVertex2f(.88f-dx,y-direction*dy);
                    glVertex2f(.88f,y+direction*dy);glVertex2f(.88f+dx,y-direction*dy);RenderEnd(true);
                };
                if(ContentTop()-ContentHeight()+yOffset-menuTop<ContentBottom()-.001f)chevron(ContentBottom(),-1);
                if(yOffset>menuTop+.001f)chevron(ContentTop(),1);
                glPopAttrib();
            }
#else
            Color(1,.2,.2,.5);
            if (YPos(0)<menuBot+smallborder && (int(tSysTimeFloat()))%2)
                arrow(.9,menuBot+.1,-1,.05);
            if (YPos(menuentries-1)>menuTop && (int(tSysTimeFloat())+1)%2)
                arrow(.9,menuTop,1,.05);
#endif

            REAL helpAlpha = tSysTimeFloat()-lastkey-timeout;
            if( helpAlpha > 1 )
            {
                helpAlpha = 1;
            }
            
            disphelp = helpAlpha > 0;
#ifdef AA_LIGHT_EDITION
            if(!lightCustomChrome)
#endif
            if ( items[selected]->DisplayHelp( disphelp, menuBot, helpAlpha ) )
            {
                if (sr_alphaBlend)
                    glColor4f(1,.8,.8, helpAlpha );
                else
                    Color(helpAlpha,
                          .8*helpAlpha,
                          .8*helpAlpha);

#ifdef AA_LIGHT_EDITION
                const bool homeHelp=tString(title)==su_productName;
                rTextField c(homeHelp?center:-.95f,homeHelp?-.80f:menuBot-.04f,rCWIDTH_NORMAL*rTextField::AspectWidthMultiplier(),.043f);
#else
                rTextField c(-.95f,menuBot-.04f,rCWIDTH_NORMAL*rTextField::AspectWidthMultiplier());
#endif
                c.SetWidth(static_cast<int>((1.9f-items[selected]->SpaceRight())/c.GetCWidth()));
                c << items[selected]->Help();
            }
        }
        else
#endif
            if ( !sr_glOut )
            {
                tDelay( 10000 );
            }

#ifndef DEDICATED
        rSysDep::SwapGL();
        rSysDep::ClearGL();
#endif
    }

    s_globalRepeat = false;

    uCallbackMenuLeave::MenuLeave();
    su_inMenu = false;
}

void uMenu::HandleEvent( SDL_Event event )
{
#ifndef DEDICATED
#ifdef AA_LIGHT_EDITION
    if(items.Len()==0)return;
    selected=std::max(0,std::min(items.Len()-1,selected));
    if (event.type==SDL_MOUSEMOTION || event.type==SDL_MOUSEBUTTONDOWN || event.type==SDL_MOUSEBUTTONUP) {
        if(items.Len()==0) return;
        if(selected>=0 && selected<items.Len() && items[selected]->CapturesPointer()) { items[selected]->Event(event);return; }
        if((event.type==SDL_MOUSEBUTTONDOWN || event.type==SDL_MOUSEBUTTONUP) &&
           (event.button.button==SDL_BUTTON_WHEELUP || event.button.button==SDL_BUTTON_WHEELDOWN)) {
            if(event.type==SDL_MOUSEBUTTONUP)return;
            const int direction=event.button.button==SDL_BUTTON_WHEELUP?1:-1;
            // Wheel navigation never wraps into a different end of the list.
            const bool previousWrap=wrap;wrap=false;MoveSelection(direction,3);wrap=previousWrap;
            lastkey=tSysTimeFloat();return;
        }
        const int px=event.type==SDL_MOUSEMOTION ? event.motion.x : event.button.x;
        const int py=event.type==SDL_MOUSEMOTION ? event.motion.y : event.button.y;
        const float x=2.f*px/sr_screenWidth-1, y=1-2.f*py/sr_screenHeight;
        int hit=-1;
        for(int i=0;i<items.Len();++i) {
            const uMenuItem* item=items[i];
            if(item->pointerValid && x>=item->pointerLeft && x<=item->pointerRight &&
               y>=item->pointerBottom && y<=item->pointerTop) {hit=i;break;}
        }
        if(hit>=0) { if(selected!=hit) lightMenuSound(false);selected=hit;lastkey=tSysTimeFloat(); }
        if (event.type==SDL_MOUSEBUTTONDOWN && event.button.button==SDL_BUTTON_LEFT && hit>=0) {
            if(items[hit]->Event(event)) return; // Sliders begin a drag at the actual pointer position.
            // Use the keyboard activation path, including its exception and repeat handling.
            SDL_Event activate={};activate.type=SDL_KEYDOWN;activate.key.keysym.sym=SDLK_RETURN;
            HandleEvent(activate);
        }
        return; // Menu pointer events never enter the driving input queue.
    }
#endif
    if (!items[selected]->Event(event))
    {
        switch (event.type){
        case SDL_KEYDOWN:
        {
            if (!disphelp)
                lastkey=tSysTimeFloat();
            switch (event.key.keysym.sym){

            case(SDLK_ESCAPE):
                s_globalRepeat = false;
                lastkey=tSysTimeFloat();
                Exit();
                break;

            case(SDLK_UP):
#ifdef AA_LIGHT_EDITION
                lightMenuSound(false);
                MoveSelection(1);
#else
                selected++;
                if(selected>=items.Len())selected=wrap?0:items.Len()-1;
#endif
                lastkey=tSysTimeFloat();
                items[selected]->DisplayHelp(false, 0, 0.0f);
                break;

            case(SDLK_DOWN):
#ifdef AA_LIGHT_EDITION
                lightMenuSound(false);
                MoveSelection(-1);
#else
                selected--;
                if(selected<0)selected=wrap?items.Len()-1:0;
#endif
                lastkey=tSysTimeFloat();
                items[selected]->DisplayHelp(false, 0, 0.0f);
                break;

#ifdef AA_LIGHT_EDITION
            case SDLK_PAGEUP:
            case SDLK_PAGEDOWN: {
                const bool previousWrap=wrap;wrap=false;
                MoveSelection(event.key.keysym.sym==SDLK_PAGEUP?1:-1,
                    std::max(1,static_cast<int>((ContentTop()-ContentBottom())/rowSpacing)-1));
                wrap=previousWrap;lastkey=tSysTimeFloat();break;
            }
            case SDLK_HOME:
                selected=items.Len()-1;
                if(selected==FooterIndex() && selected>0)--selected;
                lastkey=tSysTimeFloat();break;
            case SDLK_END:
                selected=FooterIndex()>=0?FooterIndex():0;
                lastkey=tSysTimeFloat();break;
#endif

            case(SDLK_LEFT):
                items[selected]->LeftRight(-1);
                break;
            case(SDLK_RIGHT):
                items[selected]->LeftRight(1);
                break;

            case(SDLK_SPACE):
                        case(SDLK_KP_ENTER):
                            case(SDLK_RETURN):
#ifdef AA_LIGHT_EDITION
                lightMenuSound(true);
#endif
                                    s_globalRepeat = false;
                try
        {
                    su_inMenu = false;
#ifdef AA_LIGHT_EDITION
                    // Game callbacks use stock fullscreen cursor visibility; nested menus restore their own pointer.
                    struct ActivationCursor {
                        int previous;
                        ActivationCursor():previous(SDL_ShowCursor(SDL_QUERY)) {SDL_ShowCursor(currentScreensetting.fullscreen?SDL_DISABLE:SDL_ENABLE);}
                        ~ActivationCursor() {SDL_ShowCursor(previous);}
                    } activationCursor;
#endif
                    items[selected]->Enter();
                }
                catch (tException const & e)
                {
                    uMenu::SetIdle(NULL);

                    // inform user of generic errors
                    tConsole::Message( e.GetName(), e.GetDescription(), 20 );
                }
#ifdef _MSC_VER
#pragma warning ( disable : 4286 )
                // GRR. Visual C++ dones not handle generic exceptions with the above general statement.
                // A specialized version is needed. The best part: it warns about the code below being redundant.
                catch ( tGenericException const & e )
                {
                    try
                    {
                        tConsole::Message( e.GetName(), e.GetDescription(), 20 );
                    }
                    catch (...)
                    {
                    }
                }
#endif

                su_inMenu = true;

                s_globalRepeat = false;
                lastkey=tSysTimeFloat();
                break;

            default:
                // let the input subsystem handle events for later processing
                su_HandleEvent( event, true );
                break;
            }
        }
        break;
        default:
            // let the input subsystem handle events for later processing
            su_HandleEvent( event, true );
            break;
        }
    }

    su_inMenu = true;
#endif
}

#ifndef DEDICATED
static bool s_idleBackground = false;
#endif

// paints a nice background
void uMenu::GenericBackground(REAL top){
#ifndef DEDICATED
    if (idle)
    {
        s_idleBackground = true;

        try
        {
            // throw tGenericException("test"); // (test exception throw to see if error handling works right)
            (*idle)();

            // render the console so it appears behind the menu
            if( sr_con.autoDisplayAtSwap )
            {
                sr_con.Render();
            }

            // fade everything rendered so far to black
            if( sr_alphaBlend )
            {
                sr_ResetRenderState(true);

                double time = tSysTimeFloat();
                static double lastTime = time - 100;
                static REAL alpha = 0.0f;
                double timePassed = time - lastTime;
                if( time - lastTime > 1.0 )
                {
                    alpha = 0.0f;
                }
                else
                {
                    alpha += timePassed;
                    static const REAL limit = .5;

                    if( alpha > limit )
                    {
                        alpha = limit;
                    }
                }
                lastTime = time;

                RenderEnd();
#ifdef AA_LIGHT_EDITION
                if(top>.9f) sr_LightPauseBackdrop();
#else
                glColor4f(0, 0, 0, alpha);
                glRectf(-1,-1,1,top);
#endif
            }
        }
        catch ( ... )
        {
            s_idleBackground = false;

            // the idle background function is broken. Disable it and rethrow.
            idle = 0;
            throw;
        }
        s_idleBackground = false;
    }
    else if (sr_glOut){
#ifdef AA_LIGHT_EDITION
        aaLightMenuArt(BackgroundHasArtwork());
#else
        uCallbackMenuBackground::MenuBackground();
#endif
    }
    else
        tDelay(100000);
#endif
    sr_ResetRenderState(true);
}

// marks the menu for exit
void uMenu::OnExit(){
    exitFlag=1;
}

//! called every frame before the menu is rendered
void uMenu::OnRender()
{
}

// *****************************************************

// *******************************************************************************************
// *
// *   SetColor
// *
// *******************************************************************************************
//!
//!        @param  selected    flag indicating whether the menu item is currently selected
//!        @param  alpha       transparency to use
//!
// *******************************************************************************************

void uMenuItem::SetColor( bool selected, REAL alpha )
{
#if defined(AA_LIGHT_EDITION) && !defined(DEDICATED)
    rTextField::SetDefaultColor(selected ? sr_ClassicAccent(alpha) : tColor(.88f,.91f,.97f,alpha));
    rTextField::SetBlendColor(tColor(1,1,1,1));
    return;
#endif
    //   rTextField::SetBlendColor( tColor(.8+.2*sin(time),.3-.1*sin(time),.3-.1*sin(time),alpha) );
    rTextField::SetDefaultColor( tColor(1,1,1,alpha) );

    if (selected)
    {
        REAL time=tSysTimeFloat()*10;
        REAL intensity = 1+.3*sin(time);
        rTextField::SetDefaultColor( tColor(.8,.3,.3,alpha) );
        rTextField::SetBlendColor( tColor(intensity,intensity,intensity,alpha) );
    }
}

void uMenuItem::DisplayText(REAL x,REAL y,const char *text,
                            bool selected,REAL alpha,
                            int center,int c,int cp, rTextField::ColorMode colorMode, bool preserveCase ){
#ifndef DEDICATED
    if (sr_glOut){
        SetColor( selected, alpha );

        REAL tw = text_width;
        REAL th = MenuTextHeight();
#ifdef AA_LIGHT_EDITION
        if(menu && menu->GetTop()<-.5f) th=.054f; // Compact inline chat composer.
#endif
        
        //aspect ratio correction
        tw *= (REAL(sr_screenHeight)/sr_screenWidth)*(4.0/3.0);

        
#if 0
        // the function that is called takes care of that
        REAL availw = 1.9f;
        if (center < 0) availw = (.9f-x);
        if (center > 0) availw = (x + .9f);

        int len = strlen(text);
        if (len * tw > availw)
        {
            th *= availw/(len * tw);
            tw  = availw/len;
        }
#endif

#ifdef AA_LIGHT_EDITION
        const bool value=center<0;
        const bool paired=center!=0;
        const float column=menu && menu->GetTop()<-.5f ? .14f : .70f*rTextField::AspectWidthMultiplier();
        if(menu) x=menu->center+(value ? column : 0);
        if(menu && !menu->plainBackground && menu->GetTop()>-.5f) {
            const bool home=tString(menu->title)==su_productName;
            th=sr_ClassicMenuTextHeight(home,std::string(text)=="play");
            const double age=std::max(0.,tRealSysTimeFloat()-menu->presentationStart);
            const float remaining=sr_LightMenuMotion()?std::exp(-float(age)*9):0;
            x+=.025f*remaining;
            SetColor(selected,alpha*(1-.75f*remaining));
        }
        center=-1;
        const std::string label=preserveCase?std::string(text):sr_LightLower(text);
        text=label.c_str();
#ifdef AA_TEST_DRIVER
        if(menu && (!paired || !value)) {
            static std::set<std::string> seen;
            const std::string row=sr_LightLower(tString(menu->title))+" | "+std::to_string(GetID())+" | "+label;
            if(seen.insert(row).second) std::ofstream("menu-labels.txt",std::ios::app)<<row<<"\n";
        }
#endif
        const REAL available=paired && !value ? column-.04f : .9f-x;
        sr_LightFitText(text,th,available,colorMode==rTextField::COLOR_USE);
        const REAL width=sr_LightTextWidth(text,th,colorMode==rTextField::COLOR_USE);
        const REAL left=x-(center+1)*width*.5f;
        PointerBounds(left-.010f,y-th*.36f-.003f,left+width+.010f,y+th*.36f+.003f);
#endif
#ifdef AA_LIGHT_EDITION
        const bool clip=menu && menu->drawingItems && menu->footerItem!=this;
        if(clip) {
            RenderEnd(true);
            GLint previous[4];glGetIntegerv(GL_SCISSOR_BOX,previous);
            const bool wasClipped=glIsEnabled(GL_SCISSOR_TEST)!=0;
            glPushAttrib(GL_SCISSOR_BIT|GL_ENABLE_BIT);
            int clipLeft=0,clipRight=sr_screenWidth;
            // Native glyph descenders can extend beyond the old fixed margin
            // at normal font size. Keep the complete first/last line visible.
            const float inkMargin=std::max(.035f,th*.65f)+2.f/sr_screenHeight;
            int clipBottom=std::max(0,static_cast<int>(std::ceil((menu->ContentBottom()-inkMargin+1)*sr_screenHeight*.5f)));
            int clipTop=std::min(sr_screenHeight,static_cast<int>(std::floor((menu->ContentTop()+inkMargin+1)*sr_screenHeight*.5f)));
            if(wasClipped) {
                clipLeft=std::max(clipLeft,previous[0]);clipRight=std::min(clipRight,previous[0]+previous[2]);
                clipBottom=std::max(clipBottom,previous[1]);clipTop=std::min(clipTop,previous[1]+previous[3]);
            }
            glEnable(GL_SCISSOR_TEST);
            glScissor(clipLeft,clipBottom,std::max(0,clipRight-clipLeft),std::max(0,clipTop-clipBottom));
        }
#endif
        ::DisplayText(x,y,tw,th,text,center,c,cp, colorMode );
#ifdef AA_LIGHT_EDITION
        if(clip) {RenderEnd(true);glPopAttrib();}
#endif
    }
#endif
}

void uMenuItem::DisplayTextSpecial(REAL x,REAL y,const char *text,
                                   bool selected,
                                   REAL alpha,int center){
    /*
     if(selected)
       glColor3f(.9,.3,.3);
     else
       glColor3f(.7,.7,1);

     ::DisplayText(x,y,text_width,MenuTextHeight(),text,center);
     */

    DisplayText(x,y,text,selected,alpha,center);
}

// *************************************

const tOutput& uMenuItemExit::ExitText()
{
#if defined(AA_LIGHT_EDITION) && !defined(DEDICATED)
    static tOutput exitText("back");
#else
    static tOutput exitText("$menuitem_exit_text");
#endif

    return exitText;
}

const tOutput& uMenuItemExit::ExitHelp()
{
    static tOutput exitHelp("$menuitem_exit_help");

    return exitHelp;
}

// *************************************

void uMenuItemToggle::NewChoice(uSelectItem<bool> *){}
void uMenuItemToggle::NewChoice(const char *,bool ){}

#ifdef SLOPPYLOCALE
uMenuItemToggle::uMenuItemToggle(uMenu *m,
                                 const char *tit,
                                 const char *help,
                                 bool &targ)
        :uMenuItemSelection<bool>(m,tit,help,targ){
    uMenuItemSelection<bool>::NewChoice("$menuitem_toggle_on","",true);
    uMenuItemSelection<bool>::NewChoice("$menuitem_toggle_off","",false);
}
#endif

uMenuItemToggle::uMenuItemToggle(uMenu *m,
                                 const tOutput& tit,
                                 const tOutput& help,
                                 bool &targ)
        :uMenuItemSelection<bool>(m,tit,help,targ){
    uMenuItemSelection<bool>::NewChoice("$menuitem_toggle_on","",true);
    uMenuItemSelection<bool>::NewChoice("$menuitem_toggle_off","",false);
}

uMenuItemToggle::~uMenuItemToggle(){}

void uMenuItemToggle::LeftRight(int){
    select=1-select;
    *target=!(*target);
}

void uMenuItemToggle::Enter(){
    LeftRight(0);
}
// *****************************************
//               Integer Choose
// *****************************************

#ifdef SLOPPYLOCALE
uMenuItemInt::uMenuItemInt
(uMenu *m,const char *tit,const char *help,int &targ,
 int mi,int ma,int step)
        :uMenuItem(m,help),title(tit),target(targ),Min(mi),Max(ma),
        Step(step){
    if (target<Min) target=Min;
    if (target>Max) target=Max;
}
#endif

uMenuItemInt::uMenuItemInt
(uMenu *m,const tOutput &tit,const tOutput &help,int &targ,
 int mi,int ma,int step)
        :uMenuItem(m,help),title(tit),target(targ),Min(mi),Max(ma),
        Step(step){
    if (target<Min) target=Min;
    if (target>Max) target=Max;
}


void uMenuItemInt::LeftRight(int dir){
    target+=dir*Step;
    if (target<Min) target=Min;
    if (target>Max) target=Max;
}

void uMenuItemInt::Render(REAL x,REAL y,REAL alpha,
                          bool selected){
    DisplayText(x-.02,y,title,selected,alpha,1);

    tString s;
    s << target;
    DisplayText(x+.02,y,s,selected,alpha,-1);
}

// *****************************************
//               Float Choose
// *****************************************

#ifdef SLOPPYLOCALE
uMenuItemReal::uMenuItemReal
(uMenu *m,const char *tit,const char *help,REAL &targ,
 REAL mi,REAL ma,REAL step)
        :uMenuItem(m,help),title(tit),target(targ),Min(mi),Max(ma),
        Step(step){
    if (target<Min) target=Min;
    if (target>Max) target=Max;
}
#endif

uMenuItemReal::uMenuItemReal
(uMenu *m,const tOutput &tit,const tOutput &help,REAL &targ,
 REAL mi,REAL ma,REAL step)
        :uMenuItem(m,help),title(tit),target(targ),Min(mi),Max(ma),
        Step(step){
    if (target<Min) target=Min;
    if (target>Max) target=Max;
}


void uMenuItemReal::LeftRight(int dir){
    target+=dir*Step;
    if (target<Min) target=Min;
    if (target>Max) target=Max;
}

void uMenuItemReal::Render(REAL x,REAL y,REAL alpha,
                          bool selected){
    DisplayText(x-.02,y,title,selected,alpha,1);

    tString s;
    s << target;
    DisplayText(x+.02,y,s,selected,alpha,-1);
}


// *****************************************************

uMenuItemString::uMenuItemString(uMenu *M,
                                 const tOutput& de,
                                 const tOutput& help,
                                 tString &c,
                                 int maxLength )
        :uMenuItem(M,help),description(de),content(&c),cursorPos(0), maxLength_( maxLength ){
    int len=content->Len();
    if (len==0 || (*content)(len-1)!=0)
        (*content)[len]=0;
    cursorPos=content->Len()-1;
    colorMode_ = rTextField::COLOR_SHOW;
}

void uMenuItemString::Render(REAL x,REAL y,
                             REAL alpha,bool selected){
#ifndef DEDICATED
    static int counter=0;
    counter++;

    int cmode=0;
    if (selected){
        cmode=1;
        if (counter & 32) cmode=2;
    }

    // unslected items with COLOR_SHOW should be rendered with COLOR_USE
    rTextField::ColorMode colorMode = colorMode_;
    if ( colorMode == rTextField::COLOR_SHOW && !selected )
        colorMode = rTextField::COLOR_USE;

    DisplayText(x-.02,y,description,selected,alpha,1);
    DisplayText(x+.02,y,&((*content)[0]),selected,alpha,-1,cmode,cursorPos, colorMode, true );
#endif
}

bool uMenuItemString::Event(SDL_Event &e){
#ifndef DEDICATED
    if (e.type!=SDL_KEYDOWN)
        return false;
    bool ret=true;
    SDL_keysym &c=e.key.keysym;
    SDLMod mod = c.mod;
    bool moveWordLeft, moveWordRight, deleteWordLeft, deleteWordRight, moveBeginning, moveEnd, killForwards;
    moveWordLeft = moveWordRight = deleteWordLeft = deleteWordRight = moveBeginning = moveEnd = killForwards = false;

#if defined (MACOSX)
    // For moving over/deleting words
    if (mod & KMOD_ALT) {
        if (c.sym == SDLK_LEFT) {
            moveWordLeft = true;
        }
        else if (c.sym == SDLK_RIGHT) {
            moveWordRight = true;
        }
        else if (c.sym == SDLK_DELETE) {
            deleteWordRight = true;
        }
        else if (c.sym == SDLK_BACKSPACE) {
            deleteWordLeft = true;
        }
    }
    // For moving to extremes of the line
    else if (mod & KMOD_META) {
        if (c.sym == SDLK_LEFT) {
            moveBeginning = true;
        }
        else if (c.sym == SDLK_RIGHT) {
            moveEnd = true;
        }
    }
    // Linux and Windows
#else
    // Word operations
    if (mod & KMOD_CTRL) {
        if (c.sym == SDLK_LEFT) {
            moveWordLeft = true;
        }
        else if (c.sym == SDLK_RIGHT) {
            moveWordRight = true;
        }
        else if (c.sym == SDLK_DELETE) {
            deleteWordRight = true;
        }
        else if (c.sym == SDLK_BACKSPACE) {
            deleteWordLeft = true;
        }
    }
    else if (c.sym == SDLK_HOME) {
        moveBeginning = true;
    }
    else if (c.sym == SDLK_END) {
        moveEnd = true;
    }
#endif
    // "bash" keys
    if (mod & KMOD_CTRL) {
        if (c.sym == SDLK_a) {
            moveBeginning = true;
        }
        else if (c.sym == SDLK_e) {
            moveEnd = true;
        }
        else if (c.sym == SDLK_k) {
            killForwards = true;
        }
    }
    // moveWordLeft = moveWordRight = deleteWordLeft = deleteWordRight = moveBeginning = moveEnd = killForwards

    if (moveWordLeft) {
        cursorPos += content->PosWordLeft(cursorPos);
    }
    else if (moveWordRight) {
        cursorPos += content->PosWordRight(cursorPos);
    }
    else if (deleteWordLeft) {
        cursorPos += content->RemoveWordLeft(cursorPos);
    }
    else if (deleteWordRight) {
        content->RemoveWordRight(cursorPos);
    }
    else if (moveBeginning) {
        cursorPos = 0;
    }
    else if (moveEnd) {
        cursorPos = content->Len()-1;
    }
    else if (killForwards) {
        content->RemoveSubStr(cursorPos,content->Len()-1-cursorPos);
    }
    else if (c.sym == SDLK_LEFT) {
        if (cursorPos > 0) {
            cursorPos--;
        }
    }
    else if (c.sym == SDLK_RIGHT) {
        if (cursorPos < content->Len()-1) {
            cursorPos++;
        }
    }
    else if (c.sym == SDLK_DELETE) {
        if (cursorPos < content->Len()-1) {
            content->RemoveSubStr(cursorPos,1);
        }
    }
    else if (c.sym == SDLK_BACKSPACE) {
        if (cursorPos > 0) {
            content->RemoveSubStr(cursorPos,-1);
            cursorPos--;
        }
    }
    else if (c.sym == SDLK_KP_ENTER || c.sym == SDLK_RETURN) {
        ret = false;
        //        c.sym = SDLK_DOWN;
    }
    else {
        if (32 <= c.unicode  && c.unicode < 256)
        {
            ret=true;

            // insert character if there is room
            if (content->Len() < maxLength_)
            {
                for (int i=content->Len()-1;i>=cursorPos;i--)
                    (*content)[i+1]=(*content)[i];

                // guarantee proper null termination
                (*content)[content->Len()-1]='\0';
                (*content)[cursorPos]=c.unicode;
                cursorPos++;
            }
        }
        else {
            ret=false;
        }
    }

    if (cursorPos<0)    cursorPos=0;
    if (cursorPos > content->Len()-1) cursorPos=content->Len()-1;

    return ret;
#else
    return false;
#endif
}

uMenuItemStringWithHistory::uMenuItemStringWithHistory(uMenu *M,const tOutput& desc, const tOutput& help,tString &c, int maxLength, std::deque<tString> &history, int limit ):
        uMenuItemString(M, desc,help,c, maxLength ),
        m_History(history),
        m_HistoryPos(0),
        m_HistoryLimit(limit)
{
    m_History.push_front(tString());
}

uMenuItemStringWithHistory::~uMenuItemStringWithHistory()
{
    if (content->Len() > 1)
    {
        for (std::deque<tString>::iterator i=m_History.begin(); i!=m_History.end(); ++i)
        {
            if (*i == *content)
            {
                m_History.erase(i);
                break;
            }
        }
        m_History.front() = *content;
    }
    else
    {
        m_History.pop_front();
    }
    if (m_History.size() > m_HistoryLimit)
        m_History.pop_back();
}

bool uMenuItemStringWithHistory::Event(SDL_Event &e)
{
    // flag indicating that the event was handled
    bool ret = false;
#ifndef DEDICATED
    SDLMod mod = e.key.keysym.mod;

    if (e.type == SDL_KEYDOWN
            && ((e.key.keysym.sym == SDLK_UP)
                || (e.key.keysym.sym == SDLK_p && mod & KMOD_CTRL)))
    {
        if (m_History.size() - 1 > m_HistoryPos)
        {
            // the new entry... save it before overwriting it
            if (m_HistoryPos == 0)
                m_History.front() = *content;
            m_HistoryPos++;
            *content = m_History[m_HistoryPos];
            cursorPos = content->Len() - 1;
        }

        ret = true;
    }
    else if (e.type == SDL_KEYDOWN
             && ((e.key.keysym.sym == SDLK_DOWN)
                 || (e.key.keysym.sym == SDLK_n && mod & KMOD_CTRL)))
    {
        if (m_HistoryPos > 0)
        {
            m_HistoryPos--;
            *content = m_History[m_HistoryPos];
            cursorPos = content->Len() - 1;
        }

        ret = true;
    }

    // clamp cursor position
    if (cursorPos<0)
        cursorPos=0;
    if (cursorPos > content->Len() - 1)
        cursorPos=content->Len() - 1;
#endif

    // return result or delegate
    return ret || uMenuItemString::Event(e);
}

// *****************************************************
//  Submenu
// *****************************************************


uMenuItemSubmenu::uMenuItemSubmenu(uMenu *M,
                                   uMenu *s,
                                   const tOutput& help)
        :uMenuItem(M,help),submenu(s){}


void uMenuItemSubmenu::Render(REAL x,REAL y,REAL alpha,bool selected){
    DisplayTextSpecial(x,y,submenu->title,selected,alpha,0);
}

void uMenuItemSubmenu::Enter(){
    submenu->Enter();
}

// *****************************************************
//  action
// *****************************************************


uMenuItemAction::uMenuItemAction(uMenu *M,
                                 const tOutput& n, const tOutput& help )
        :uMenuItem(M,help),name_(n){}


void uMenuItemAction::Render(REAL x,REAL y,REAL alpha,bool selected){
    DisplayTextSpecial(x,y,name_,selected,alpha,0);
}


void uMenuItemAction::Enter()
{
    tASSERT( 0 )
}


// *****************************************************
//  function
// *****************************************************


uMenuItemFunction::uMenuItemFunction(uMenu *M,
                                     const tOutput& n, const tOutput& help,
                                     FUNCPTR f)
        :uMenuItemAction(M,n,help),func(f){}

void uMenuItemFunction::Enter(){
    (*func)();
}



uMenuItemFunctionInt::uMenuItemFunctionInt(uMenu *M,
        const tOutput& n,
        const tOutput& help,
        INTFUNCPTR f,int a)
        :uMenuItemAction(M,n,help),func(f),arg(a){}


void uMenuItemFunctionInt::Enter(){
    (*func)(arg);
}

// *****************************************************
//  File Selection (added by k)
// *****************************************************

void uMenuItemFileSelection::NewChoice( uSelectItem<bool> * ) {}
void uMenuItemFileSelection::NewChoice( char *, bool ) {}

void uMenuItemFileSelection::Reload()
{
    Clear();
    if ( defaultFileName_.Len() > 1 && defaultFilePath_.Len() > 1 )
        AddFile( defaultFileName_, defaultFilePath_, formatName_ );
    LoadDirectory( dir_, fileSpec_, formatName_ );
}

void uMenuItemFileSelection::LoadDirectory( const char *dir, const char *fileSpec,
        bool formatName /*= true*/ )
{
    tArray <tString> files;
    tString filePath ( dir );
    tDirectories::GetFiles( tString( dir ), tString( fileSpec ), files, getFilesFlag_ );
    for ( int i = 0; i < files.Len(); i++ )
    {
        AddFile( files( i ), filePath + files( i ), formatName );
    }
}

void uMenuItemFileSelection::AddFile( const char *fileName, const char *filePath,
                                      bool formatName /*= true*/ )
{
    tString menuName ( fileName );
    if ( formatName )
        tDirectories::FileNameToMenuName( fileName, menuName );
    uMenuItemSelection<tString>::NewChoice( menuName, "", tString( filePath ) );
}

// *****************************************************
// Menu Enter/Leave-Callback
// *****************************************************

static tCallback *enter_anchor=NULL,*leave_anchor=NULL, *background_anchor=NULL;

uCallbackMenuEnter::uCallbackMenuEnter(VOIDFUNC *f)
        :tCallback(enter_anchor,f){}

void uCallbackMenuEnter::MenuEnter(){
    Exec(enter_anchor);
}

uCallbackMenuLeave::uCallbackMenuLeave(VOIDFUNC *f)
        :tCallback(leave_anchor,f){}

void uCallbackMenuLeave::MenuLeave(){
    Exec(leave_anchor);
}

uCallbackMenuBackground::uCallbackMenuBackground(VOIDFUNC *f)
        :tCallback(background_anchor,f){}

void uCallbackMenuBackground::MenuBackground(){
    Exec(background_anchor);
}

// poll input, return true if ESC was pressed
bool uMenu::IdleInput( bool processInput )
{
#if defined(AA_LIGHT_EDITION) && !defined(DEDICATED)
    sr_LightPresentationTick();
#endif
#ifndef DEDICATED
    if( !processInput )
    {
        sr_LockSDL();
        SDL_PumpEvents();
        sr_UnlockSDL();
        return uMenu::quickexit != uMenu::QuickExit_Off;
    }

    SDL_Event event;
    uInputProcessGuard inputProcessGuard;
    while (!s_idleBackground && su_GetSDLInput(event))
    {   
        switch (event.type)
        {
        case SDL_KEYDOWN:
            switch (event.key.keysym.sym)
            {
            case(SDLK_ESCAPE):
#ifdef AA_LIGHT_EDITION
                sr_LightLoadingCancel();
#endif
                s_globalRepeat = false;
                lastkey=tSysTimeFloat();
                return true;
                break;
            default:
                break;
            }   
        default:
            break;
        }
    }   

    return uMenu::quickexit != uMenu::QuickExit_Off;
#endif

    return false;
}

// return value: false only if the user pressed ESC
bool uMenu::Message(const tOutput& message, const tOutput& interpretation, REAL to){
#if defined(AA_LIGHT_EDITION) && !defined(DEDICATED)
    srLightPresentationSuspender presentation;
#endif
    bool ret = true;
#ifdef DEDICATED
    con << message << ":\n";
    con << interpretation << '\n';
#else

    // reload textures (just in case)
    rITexture::UnloadAll();

    bool textOutBack = sr_textOut;
    sr_textOut = false;

    FUNCPTR idle_back = idle;
    uMenu::SetIdle(NULL);

    rTextField::SetDefaultColor( tColor(1,1,1,1) );
    rTextField::SetBlendColor( tColor(1,1,1,1) );

    rSysDep::ClearGL();
    rSysDep::SwapGL();
    if (sr_glOut)
    {
        rFont::s_defaultFont.Select();
        rFont::s_defaultFontSmall.Select();
    }
    rSysDep::ClearGL();
    rSysDep::SwapGL();

    REAL timeout = tSysTimeFloat() + to;
    SDL_Event tEvent;

    // catch some keyboard input
    {
        uInputProcessGuard inputProcessGuard;
        while (su_GetSDLInput(tEvent)) ;
    }

    {
        uInputProcessGuard inputProcessGuard;

        unsigned offset = 0; //amount of scrolling taking place
        //convert to an array for scrolling
        tString interpretationString;
        interpretationString << interpretation << "\n";
        std::vector<tString> lines;
        int lastNewline = 0;
        for (int i = 0; i < interpretationString.Len() - 1; ++i) {
            if (interpretationString[i] == '\n' && i != 0) {
                lines.push_back(interpretationString.SubStr(lastNewline, i - lastNewline));
                lastNewline = i + 1;
            }
        }
        while (  !quickexit &&
                 (to < 0 || tSysTimeFloat() < timeout)){
            //while(  !quickexit && ( !su_GetSDLInput(tEvent) || tEvent.type!=SDL_KEYDOWN) &&
            //        (to < 0 || tSysTimeFloat() < timeout)){
            if ( su_GetSDLInput(tEvent) && tEvent.type==SDL_KEYDOWN) {
                switch (tEvent.key.keysym.sym) {
                case SDLK_UP:
                    if (offset > 0)
                        offset -= 1;
                    continue;
                case SDLK_DOWN:
                    offset += 1;
                    continue;
                case SDLK_ESCAPE:
                    ret = false;
                    break;
                default:
                    break;
                }
                break;
            }
            if ( sr_glOut )
            {
                sr_ResetRenderState(true);
                rViewport::s_viewportFullscreen.Select();

                rSysDep::ClearGL();

                GenericBackground();

                //16*3/640.0, 32*3/480.0
                REAL w=0.1*(REAL(sr_screenHeight)/sr_screenWidth),h=0.2;

                //REAL middle=-.6;

                tString m(message);
                int len = m.Len();
                if (w * len > 1.8)
                {
                    h = h * 1.8 / (w * len);
                    w = 1.8 / len;
                }

                Color(1,1,1);
#ifdef AA_LIGHT_EDITION
                DisplayText(-.8f,.8f,w,h,m,-1);
#else
                DisplayText(0,.8,w,h, message);
#endif

                //16/640.0
                w = 1/30.0*(REAL(sr_screenHeight)/sr_screenWidth);
                h = 32/480.0;

                if (offset >= lines.size()) offset = lines.size() - 1;
                {
                    rTextField c(-.8,.6, w, h);

                    for (unsigned i = offset; i < lines.size(); ++i)
                        c << lines[i] << "\n";
                }
            }
            rSysDep::SwapGL();
            tAdvanceFrame();
        }
    }

    // catch some keyboard input
    {
        uInputProcessGuard inputProcessGuard;
        while (su_GetSDLInput(tEvent)) ;
    }

    uMenu::SetIdle(idle_back);

    // reload textures (just in case)
    rITexture::UnloadAll();

    sr_textOut = textOutBack;
#endif

    return ret;
}

