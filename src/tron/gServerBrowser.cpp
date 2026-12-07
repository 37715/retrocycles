/*

*************************************************************************

ArmageTron -- Just another Tron Lightcycle Game in 3D.
Copyright (C) 2000  Manuel Moos (manuel@moosnet.de)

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

#include "gServerBrowser.h"
#include "gGame.h"
#include "gLogo.h"
#include "gServerFavorites.h"
#include "gFriends.h"

#include "nServerInfo.h"
#include "nNetwork.h"

#include "rSysdep.h"
#include "rScreen.h"
#include "rConsole.h"
#include "rRender.h"
#include "rLightFont.h"
#include "rLightUI.h"
#include "rLightTheme.h"
#include "rLightSettings.h"
#include <string>
#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <vector>
#include <set>
#include <sstream>

#include "uMenu.h"
#include "uInputQueue.h"

#include "tMemManager.h"
#include "tSysTime.h"
#include "tToDo.h"

#include "tDirectories.h"
#include "tConfiguration.h"
#if defined(AA_TEST_DRIVER) && defined(AA_LIGHT_EDITION) && defined(_WIN32) && !defined(DEDICATED)
#include <SDL_syswm.h>
#endif

int gServerBrowser::lowPort  = 4534;

int gServerBrowser::highPort = 4540;
static bool continuePoll = false;
static int sg_simultaneous = 20;
static tSettingItem< int > sg_simultaneousConf( "BROWSER_QUERIES_SIMULTANEOUS", sg_simultaneous );

static tOutput *sg_StartHelpText = NULL;

nServerInfo::QueryType sg_queryType = nServerInfo::QUERY_OPTOUT;
tCONFIG_ENUM( nServerInfo::QueryType );
static tSettingItem< nServerInfo::QueryType > sg_query_type( "BROWSER_QUERY_FILTER", sg_queryType );

class gServerMenuItem;


class gServerInfo: public nServerInfo
{
public:
    gServerMenuItem *menuItem;
#if defined(AA_LIGHT_EDITION) && !defined(DEDICATED)
    bool favoriteOnly=false;
    void RestoreFavorite(std::string const& address,unsigned int port) {
        SetConnectionName(tString(address.c_str()));SetPort(port);
        name=address.c_str();name<<":"<<port;
        favoriteOnly=true;timesNotAnswered=0;
    }
    void PrepareFavoriteQuery() {
        if(timesNotAnswered>0) advancedInfoSetEver=false;
        timesNotAnswered=0;
    }
#endif
	bool show; //for server browser hiding

    gServerInfo():menuItem(NULL), show(true)
    {
    }

    virtual ~gServerInfo();

    // during browsing, the whole server list consists of gServerInfos
    static gServerInfo * GetFirstServer()
    {
        return dynamic_cast< gServerInfo * >( nServerInfo::GetFirstServer() );
    }

    gServerInfo * Next()
    {
        return dynamic_cast< gServerInfo * >( nServerInfo::Next() );
    }
};

nServerInfo* CreateGServer()
{
    nServerInfo *ret = tNEW(gServerInfo);

    //if (!continuePoll)
    //{
    //    nServerInfo::StartQueryAll( sg_queryType );
    //    continuePoll = true;
    // }

    return ret;
}


class gServerMenu: public uMenu
{
    int sortKey_;
#if defined(AA_LIGHT_EDITION) && !defined(DEDICATED)
    bool sortAscending_;
    bool followTop_;
    bool searchFocused_;
    bool searchSelectAll_;
    std::string search_;
    size_t searchCursor_;
    int visibleServers_;
    int totalServers_;
    double nextRefresh_;

    bool WantsTextInput() const override {return searchFocused_;}
    void SortBy(int key);
    void ResetToTop();
    void InvalidateRows();
#endif

public:
    virtual void OnRender();

    void Update(); // refresh the visible server view
    gServerMenu(const char *title);
    ~gServerMenu();

    virtual void HandleEvent( SDL_Event event );
#if defined(AA_LIGHT_EDITION) && !defined(DEDICATED)
    void RenderChrome();
    void RenderDetails(gServerInfo const* server);
    bool HasSearch() const {return !search_.empty();}
#ifdef AA_TEST_DRIVER
    void TestDraw();
    int TestSortKey() const {return sortKey_;}
    bool TestSortAscending() const {return sortAscending_;}
    int TestVisible() const {return visibleServers_;}
    bool TestSearchFocused() const {return searchFocused_;}
    int TestSelected() const {return selected;}
    REAL TestOffset() const {return yOffset;}
    bool TestExited() const {return exitFlag;}
    bool TestFollowsTop() const {return followTop_;}
#endif
#endif

    void Render(REAL y,
                const tString &servername, const tOutput &score,
                const tOutput &users     , const tOutput &ping);

    void Render(REAL y,
                const tString &servername, const tString &score,
                const tString &users     , const tString &ping);
};


class gBrowserMenuItem: public uMenuItem
{
protected:
    bool displayHelp_;
    REAL helpAlpha_;
    
    gBrowserMenuItem(uMenu *M,const tOutput &help): uMenuItem( M, help )
      , displayHelp_{false}
      , helpAlpha_(0.0f)
    {
    }

    // handles a key press
    virtual bool Event( SDL_Event& event );

    virtual void RenderBackground();

    virtual bool DisplayHelp( bool display, REAL y, REAL alpha )
    {
        helpAlpha_ = alpha;
        displayHelp_ = display;
        return false;
    }
};

class gServerMenuItem: public gBrowserMenuItem
{
protected:
    gServerInfo *server;
    double      lastPing_; //!< the time of the last manual ping
    bool        favorite_; //!< flag indicating whether this is a favorite
public:
    void AddFavorite();
    void SetServer(nServerInfo *s);
    gServerInfo *GetServer();

    virtual void Render(REAL x,REAL y,REAL alpha=1, bool selected=0);
    virtual void RenderBackground();

    virtual void Enter();

    // handles a key press
    virtual bool Event( SDL_Event& event );

    gServerMenuItem(gServerMenu *men);
    virtual ~gServerMenuItem();
};

class gServerStartMenuItem: public gBrowserMenuItem
{
public:
    virtual void Render(REAL x,REAL y,REAL alpha=1, bool selected=0);

    virtual void Enter();

    gServerStartMenuItem(gServerMenu *men);
    virtual ~gServerStartMenuItem();
};






static bool sg_RequestLANcontinuously = false;

void gServerBrowser::BrowseMaster()
{
    BrowseSpecialMaster(0,"");
}

// the currently active master
static nServerInfoBase * sg_currentMaster = 0;
nServerInfoBase * gServerBrowser::CurrentMaster()
{
    return sg_currentMaster;
}


#if defined(AA_LIGHT_EDITION) && !defined(DEDICATED)
class LightDiscoveryScreen {
    bool newline,fullscreen,text;
public:
    explicit LightDiscoveryScreen(const char* label):newline(sr_con.autoDisplayAtNewline),fullscreen(sr_con.fullscreen),text(sr_textOut) {
        sr_con.autoDisplayAtNewline=false;sr_con.fullscreen=false;sr_textOut=false;
        sr_LightLoadingBegin(label);
    }
    ~LightDiscoveryScreen() {
        sr_LightLoadingEnd();sr_con.autoDisplayAtNewline=newline;sr_con.fullscreen=fullscreen;sr_textOut=text;
    }
};
#endif

void gServerBrowser::BrowseSpecialMaster( nServerInfoBase * master, char const * prefix )
{
    sg_currentMaster = master;

    sg_RequestLANcontinuously = false;

    sn_ServerInfoCreator *cback = nServerInfo::SetCreator(&CreateGServer);

#if defined(AA_LIGHT_EDITION) && !defined(DEDICATED)
    {
        LightDiscoveryScreen loading("finding servers");
        nServerInfo::DeleteAll();
        nServerInfo::GetFromMaster(master,prefix);
        nServerInfo::Save();
    }
#else
    sr_con.autoDisplayAtNewline=true;
    sr_con.fullscreen=true;

#ifndef DEDICATED
    rSysDep::SwapGL();
    rSysDep::ClearGL();
    rSysDep::SwapGL();
    rSysDep::ClearGL();
#endif

    bool to=sr_textOut;
    sr_textOut=true;

    nServerInfo::DeleteAll();
    nServerInfo::GetFromMaster( master, prefix );
    nServerInfo::Save();

    //  gLogo::SetBig(true);
    //  gLogo::SetSpinning(false);

    sr_textOut = to;
#endif

#if defined(AA_LIGHT_EDITION) && !defined(DEDICATED)
    if(sr_LightLoadingCanceled() || uMenu::quickexit!=uMenu::QuickExit_Off) {nServerInfo::SetCreator(cback);return;}
#endif
    tOutput StartHelpTextInternet("$network_master_host_inet_help");
    sg_StartHelpText = &StartHelpTextInternet;
    sg_TalkToMaster = true;

    BrowseServers();

    nServerInfo::Save();

    sg_TalkToMaster = false;

    nServerInfo::SetCreator(cback);

    sg_currentMaster = master;
}

void gServerBrowser::BrowseLAN()
{
    // TODO: reacivate and see what happens. Done.
    sg_RequestLANcontinuously = true;
    //	sg_RequestLANcontinuously = false;

    sn_ServerInfoCreator *cback = nServerInfo::SetCreator(&CreateGServer);

#if defined(AA_LIGHT_EDITION) && !defined(DEDICATED)
    {
        LightDiscoveryScreen loading("finding nearby servers");
        nServerInfo::DeleteAll();
        nServerInfo::GetFromLAN(lowPort,highPort);
    }
#else
    sr_con.autoDisplayAtNewline=true;
    sr_con.fullscreen=true;

#ifndef DEDICATED
    rSysDep::SwapGL();
    rSysDep::ClearGL();
    rSysDep::SwapGL();
    rSysDep::ClearGL();
#endif

    bool to=sr_textOut;
    sr_textOut=true;

    nServerInfo::DeleteAll();
    nServerInfo::GetFromLAN(lowPort, highPort);

    sr_textOut = to;
#endif

#if defined(AA_LIGHT_EDITION) && !defined(DEDICATED)
    if(sr_LightLoadingCanceled() || uMenu::quickexit!=uMenu::QuickExit_Off) {nServerInfo::SetCreator(cback);return;}
#endif
    tOutput StartHelpTextLAN("$network_master_host_lan_help");
    sg_StartHelpText = &StartHelpTextLAN;
    sg_TalkToMaster = false;

    BrowseServers();

    nServerInfo::SetCreator(cback);
}

#if defined(AA_LIGHT_EDITION) && !defined(DEDICATED)
static void sg_BrowserSeedFavorites();
static void sg_BrowserPrepareFavorites();
#endif

void gServerBrowser::BrowseServers()
{
    //nServerInfo::CalcScoreAll();
    //nServerInfo::Sort();
#if defined(AA_LIGHT_EDITION) && !defined(DEDICATED)
    sg_BrowserSeedFavorites();
    sg_BrowserPrepareFavorites();
#endif
    nServerInfo::StartQueryAll( sg_queryType );
    continuePoll = true;

    gServerMenu browser("Server Browser");

#if !defined(AA_LIGHT_EDITION) || defined(DEDICATED)
    gServerStartMenuItem start(&browser);
#endif

    /*
      while (nServerInfo::DoQueryAll(sg_simultaneous));
      sn_SetNetState(nSTANDALONE);
      nServerInfo::Sort();

      if (nServerInfo::GetFirstServer())
      ConnectToServer(nServerInfo::GetFirstServer());
    */
    browser.Update();

    // eat excess input the user made while the list was fetched
    SDL_Event ignore;
    REAL time;
    while(su_GetSDLInput(ignore, time)) ;

    browser.Enter();

    nServerInfo::GetFromLANContinuouslyStop();

    //  gLogo::SetBig(false);
    //  gLogo::SetSpinning(true);
    // gLogo::SetDisplayed(true);
}





#if defined(AA_LIGHT_EDITION) && !defined(DEDICATED)
// Store opaque, whitespace-free address/port keys in the normal user config.
// Hex encoding also handles IPv6 literals without ambiguous delimiters.
static tString sg_browserFavorites;
static tConfItemLine sg_browserFavoritesConf("RETROCYCLES_SERVER_FAVORITES",sg_browserFavorites);
#ifdef AA_TEST_DRIVER
static bool sg_browserFixture=false;
#endif
static std::string sg_BrowserFavoriteKey(nServerInfoBase const* server)
{
    if(!server) return std::string();
    static const char hex[]="0123456789abcdef";
    const std::string address=static_cast<char const*>(server->GetConnectionName());
    std::string key;
    for(unsigned char c:address) {
        c=static_cast<unsigned char>(std::tolower(c));
        key+=hex[c>>4];key+=hex[c&15];
    }
    return key+":"+std::to_string(server->GetPort());
}
static std::set<std::string> sg_BrowserFavoriteKeys()
{
    std::istringstream input(static_cast<char const*>(sg_browserFavorites));
    std::set<std::string> keys;
    std::string key;
    while(input>>key) keys.insert(key);
    return keys;
}
static bool sg_BrowserIsFavorite(nServerInfoBase const* server)
{
    return server && sg_BrowserFavoriteKeys().count(sg_BrowserFavoriteKey(server))!=0;
}
static void sg_BrowserToggleFavorite(nServerInfoBase const* server)
{
    if(!server) return;
    auto keys=sg_BrowserFavoriteKeys();
    const auto key=sg_BrowserFavoriteKey(server);
    const bool removed=keys.erase(key)!=0;
    if(!removed) keys.insert(key);
    sg_browserFavorites="";
    for(auto const& value:keys) sg_browserFavorites<<value.c_str()<<" ";
#ifdef AA_TEST_DRIVER
    if(!sg_browserFixture)
#endif
        st_SaveConfig();
    auto info=dynamic_cast<gServerInfo const*>(server);
    if(removed && info && info->favoriteOnly) delete info;
}
static void sg_BrowserSeedFavorites()
{
    auto missing=sg_BrowserFavoriteKeys();
    for(auto server=gServerInfo::GetFirstServer();server;server=server->Next())
        missing.erase(sg_BrowserFavoriteKey(server));
    for(auto const& key:missing) {
        const auto separator=key.find(':');
        if(separator==std::string::npos || separator==0 || separator%2) continue;
        std::string address;
        const auto nibble=[](char c) {return c>='0' && c<='9' ? c-'0' : c>='a' && c<='f' ? c-'a'+10 : -1;};
        bool valid=true;
        for(size_t i=0;i<separator;i+=2) {
            const int hi=nibble(key[i]),lo=nibble(key[i+1]);
            if(hi<0 || lo<0) {valid=false;break;}
            const unsigned char c=static_cast<unsigned char>(hi*16+lo);
            if(c<=32 || c==127) {valid=false;break;}
            address+=static_cast<char>(c);
        }
        unsigned int port=0;char extra;
        std::istringstream input(key.substr(separator+1));
        if(!valid || !(input>>port) || (input>>extra) || port==0 || port>65535) continue;
        auto server=tNEW(gServerInfo);
        server->RestoreFavorite(address,port);
    }
}
static void sg_BrowserPrepareFavorites()
{
    const auto favorites=sg_BrowserFavoriteKeys();
    for(auto server=gServerInfo::GetFirstServer();server;server=server->Next())
        if(favorites.count(sg_BrowserFavoriteKey(server))) server->PrepareFavoriteQuery();
}
static void Refresh();
static std::string sg_BrowserSearchText(tString const& text)
{
    std::string plain(static_cast<char const*>(tColoredString::RemoveColors(text)));
    for(char& c:plain) c=static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return plain;
}

// Opt-in focus diagnostics. Record event classes and coordinates only, never
// the query, server names, key symbols or typed character values.
static bool sg_BrowserSearchTraceEnabled()
{
    static const bool enabled=[]() {
        const char* value=std::getenv("RETROCYCLES_SEARCH_TRACE");
        return value && *value && std::string(value)!="0";
    }();
    return enabled;
}
static void sg_BrowserSearchTrace(const std::string& message)
{
    if(!sg_BrowserSearchTraceEnabled())return;
    const tString path=tDirectories::Var().GetWritePath("search-input-trace.txt");
    if(FILE* output=std::fopen(static_cast<const char*>(path),"a")) {
        std::fprintf(output,"%.6f %s\n",tRealSysTimeFloat(),message.c_str());
        std::fclose(output);
    }
}

void gServerMenu::InvalidateRows()
{
    for(int i=0;i<items.Len();++i) items(i)->pointerValid=false;
}

void gServerMenu::ResetToTop()
{
    followTop_=true;
    selected=items.Len()-1;
    yOffset=menuTop;
    InvalidateRows();
}

void gServerMenu::SortBy(int key)
{
    if(sortKey_==key) sortAscending_=!sortAscending_;
    else {
        sortKey_=key;
        sortAscending_=key==nServerInfo::KEY_PING || key==nServerInfo::KEY_NAME;
    }
    searchFocused_=false;
    ResetToTop();
    Update();
}
#endif

void gServerMenu::HandleEvent( SDL_Event event )
{
#ifndef DEDICATED
#ifdef AA_LIGHT_EDITION
    if(event.type==SDL_MOUSEBUTTONDOWN) {
        // SDL 1.2 reports the wheel as mouse buttons; handle it before uMenu's
        // pointer dispatcher consumes the event as a non-activating click.
        if(event.button.button==SDL_BUTTON_WHEELUP || event.button.button==SDL_BUTTON_WHEELDOWN) {
            const int direction=event.button.button==SDL_BUTTON_WHEELUP ? 1 : -1;
            followTop_=false;
            const int before=selected;
            selected=std::max(0,std::min(items.Len()-1,selected+direction*3));
            yOffset-=rowSpacing*(selected-before);
            // Scrolling results does not transfer keyboard focus.
            InvalidateRows();
            return;
        }
        if(event.button.button==SDL_BUTTON_LEFT) {
            const REAL aspect=rTextField::AspectWidthMultiplier();
            const REAL x=(2.f*event.button.x/sr_screenWidth-1)/aspect;
            const REAL y=1-2.f*event.button.y/sr_screenHeight;
            if(sg_BrowserSearchTraceEnabled()) {
                int mouseX=0,mouseY=0;SDL_GetMouseState(&mouseX,&mouseY);
                std::ostringstream trace;
                trace<<"click event="<<event.button.x<<","<<event.button.y
                     <<" current="<<mouseX<<","<<mouseY
                     <<" screen="<<sr_screenWidth<<","<<sr_screenHeight<<" aspect="<<aspect
                     <<" searchHit="<<(x>=-.925f && x<=.925f && y>=.61f && y<=.70f)
                     <<" focusBefore="<<searchFocused_;
                sg_BrowserSearchTrace(trace.str());
            }
            if(y>=-.95f && y<=-.865f) {
                if(x>=-.925f && x<=-.64f) {Exit();return;}
                if(x>=.60f && x<=.925f) {ResetToTop();Refresh();Update();return;}
                return;
            }
            if(x>=-.925f && x<=.925f && y>=.61f && y<=.70f) {
                SDL_EnableUNICODE(1);
                searchFocused_=true;
                searchSelectAll_=false;
                searchCursor_=search_.size();
                sg_BrowserSearchTrace("focus acquired by click");
                if(x>=.82f && !search_.empty()) {
                    search_.clear();searchCursor_=0;ResetToTop();Update();
                }
                return;
            }
            searchFocused_=false;
            if(y>=.50f && y<=.57f) {
                if(x>=-.82f && x<.40f) {SortBy(nServerInfo::KEY_NAME);return;}
                if(x>=.40f && x<.67f) {SortBy(nServerInfo::KEY_USERS);return;}
                if(x>=.67f && x<=.925f) {SortBy(nServerInfo::KEY_PING);return;}
                if(x>=-.925f && x<=.925f) return;
            }
            if(x>=-.925f && x<=-.82f) {
                for(int i=0;i<items.Len();++i) {
                    auto row=static_cast<gServerMenuItem*>(items(i));
                    if(row->pointerValid && y>=row->pointerBottom && y<=row->pointerTop) {
                        sg_BrowserToggleFavorite(row->GetServer());
                        Update();return; // A star click can never fall through to join.
                    }
                }
                return;
            }
        }
    }
    if(event.type==SDL_MOUSEBUTTONUP && (event.button.button==SDL_BUTTON_WHEELUP || event.button.button==SDL_BUTTON_WHEELDOWN)) return;
    if(event.type==SDL_MOUSEMOTION && (searchFocused_ ||
       (followTop_ && event.motion.xrel==0 && event.motion.yrel==0))) return;
    if(event.type==SDL_MOUSEBUTTONDOWN && event.button.button==SDL_BUTTON_LEFT) {
        const REAL x=2.f*event.button.x/sr_screenWidth-1;
        const REAL y=1-2.f*event.button.y/sr_screenHeight;
        for(int i=0;i<items.Len();++i) {
            auto row=items(i);
            if(row->pointerValid && x>=row->pointerLeft && x<=row->pointerRight && y>=row->pointerBottom && y<=row->pointerTop) {
                followTop_=false;break;
            }
        }
    }
    if(event.type==SDL_KEYDOWN) {
        SDL_keysym const& key=event.key.keysym;
        if(sg_BrowserSearchTraceEnabled()) {
            std::ostringstream trace;
            trace<<"key focus="<<searchFocused_
                 <<" unicodePresent="<<(key.unicode!=0)
                 <<" printable="<<(key.unicode>=32 && key.unicode!=127 && key.unicode<256)
                 <<" ctrl="<<bool(key.mod & KMOD_CTRL)<<" alt="<<bool(key.mod & KMOD_ALT)
                 <<" meta="<<bool(key.mod & KMOD_META)
                 <<" focusShortcut="<<((key.sym==SDLK_f && (key.mod & KMOD_CTRL)) || key.sym==SDLK_TAB || (!searchFocused_ && key.sym==SDLK_SLASH));
            sg_BrowserSearchTrace(trace.str());
        }
        if((key.sym==SDLK_f && (key.mod & KMOD_CTRL)) || key.sym==SDLK_TAB ||
           (!searchFocused_ && key.sym==SDLK_SLASH)) {
            searchFocused_=!searchFocused_ || key.sym!=SDLK_TAB;
            if(searchFocused_) SDL_EnableUNICODE(1);
            searchSelectAll_=key.sym==SDLK_f;
            searchCursor_=search_.size();
            return;
        }
        if(searchFocused_) {
            if(key.sym==SDLK_ESCAPE) {
                if(search_.empty()) searchFocused_=false;
                else {search_.clear();searchCursor_=0;ResetToTop();Update();}
                searchSelectAll_=false;
                return;
            }
            if(key.sym==SDLK_RETURN || key.sym==SDLK_KP_ENTER || key.sym==SDLK_DOWN || key.sym==SDLK_UP) {
                searchFocused_=false;searchSelectAll_=false;
                ResetToTop();followTop_=false;return;
            }
            if(key.sym==SDLK_a && (key.mod & KMOD_CTRL)) {searchSelectAll_=true;return;}
            if(key.sym==SDLK_HOME) {searchCursor_=0;searchSelectAll_=false;return;}
            if(key.sym==SDLK_END) {searchCursor_=search_.size();searchSelectAll_=false;return;}
            if(key.sym==SDLK_LEFT) {if(searchCursor_) --searchCursor_;searchSelectAll_=false;return;}
            if(key.sym==SDLK_RIGHT) {if(searchCursor_<search_.size()) ++searchCursor_;searchSelectAll_=false;return;}
            const bool erase=key.sym==SDLK_BACKSPACE || key.sym==SDLK_DELETE;
            const bool insert=!erase && key.unicode>=32 && key.unicode!=127 && key.unicode<256 &&
                              !(key.mod & (KMOD_CTRL|KMOD_ALT|KMOD_META));
            if(erase || insert) {
                if(searchSelectAll_) {search_.clear();searchCursor_=0;searchSelectAll_=false;}
                else if(key.sym==SDLK_BACKSPACE && searchCursor_) search_.erase(--searchCursor_,1);
                else if(key.sym==SDLK_DELETE && searchCursor_<search_.size()) search_.erase(searchCursor_,1);
                if(insert && search_.size()<64) search_.insert(searchCursor_++,1,static_cast<char>(key.unicode));
                ResetToTop();Update();
                if(sg_BrowserSearchTraceEnabled()) {
                    std::ostringstream trace;trace<<"edit insert="<<insert<<" erase="<<erase
                        <<" length="<<search_.size()<<" visible="<<visibleServers_;
                    sg_BrowserSearchTrace(trace.str());
                }
            }
            return; // Search text must never trigger refresh, favorite, or connect shortcuts.
        }
        if(key.sym==SDLK_LEFT) {SortBy(nServerInfo::KEY_PING);return;}
        if(key.sym==SDLK_RIGHT) {SortBy(nServerInfo::KEY_USERS);return;}
        if((key.mod & KMOD_CTRL) && key.sym==SDLK_n) {SortBy(nServerInfo::KEY_NAME);return;}
        // Score tuning belongs to the stock browser, never this table.
        if(((key.mod & KMOD_CTRL) && key.sym==SDLK_s) || key.unicode=='+' || key.unicode=='-') return;
        if(key.sym==SDLK_UP || key.sym==SDLK_DOWN || key.sym==SDLK_PAGEUP || key.sym==SDLK_PAGEDOWN || key.sym==SDLK_HOME || key.sym==SDLK_END) followTop_=false;
        if(key.sym==SDLK_r) {ResetToTop();Refresh();Update();return;}
        if(key.sym==SDLK_m) {FriendsToggle();Update();return;}
    }
#else
    switch (event.type)
    {
    case SDL_KEYDOWN:
        switch (event.key.keysym.sym)
        {
        case(SDLK_LEFT):
            sortKey_ = ( sortKey_ + nServerInfo::KEY_MAX-1 ) % nServerInfo::KEY_MAX;
            Update();
            return;
            break;
        case(SDLK_RIGHT):
            sortKey_ = ( sortKey_ + 1 ) % nServerInfo::KEY_MAX;
            Update();
            return;
            break;
		case(SDLK_m):
			FriendsToggle();
            Update();
			return;
			break;
        default:
            break;
        }
    }
#endif
#endif

    uMenu::HandleEvent( event );
}

void gServerMenu::OnRender()
{
    uMenu::OnRender();

#if defined(AA_LIGHT_EDITION) && !defined(DEDICATED)
    center=-.9f*rTextField::AspectWidthMultiplier();
    SetBot(-.665f);
    if(nextRefresh_<tSysTimeFloat()) {
        Update();nextRefresh_=tSysTimeFloat()+2.0;
    }
#else
    // next time the server list is to be resorted
    static double sg_serverMenuRefreshTimeout=-1E+32f;

    if (sg_serverMenuRefreshTimeout < tSysTimeFloat())
    {
        Update();
        sg_serverMenuRefreshTimeout = tSysTimeFloat()+2.0f;
    }
#endif
}

void gServerMenu::Update()
{
#if defined(AA_LIGHT_EDITION) && !defined(DEDICATED)
    gServerMenuItem* current=selected>=0 && selected<items.Len()
        ? dynamic_cast<gServerMenuItem*>(items(selected)) : NULL;
    gServerInfo* selectedServer=current ? current->GetServer() : NULL;
    const int fromTop=std::max(0,items.Len()-1-selected);
    std::vector<gServerInfo*> servers;
    bool friendFound=false;
    for(gServerInfo* run=gServerInfo::GetFirstServer();run;run=run->Next()) {
        run->show=!getFriendsEnabled();
        if(getFriendsEnabled()) {
            tString const names=run->UserNames();
            tString* friends=getFriends();
            for(int i=0;i<MAX_FRIENDS;++i) {
                if(run->Users()>0 && friends[i].Len()>1 && names.StrPos(friends[i])>=0) {
                    run->show=true;friendFound=true;break;
                }
            }
        }
        servers.push_back(run);
    }
    totalServers_=static_cast<int>(servers.size());
    const std::string query=sg_BrowserSearchText(tString(search_.c_str()));
    servers.erase(std::remove_if(servers.begin(),servers.end(),[&](gServerInfo* server) {
        if(getFriendsEnabled() && friendFound && !server->show) return true;
        if(query.empty()) return false;
        const std::string searchable=sg_BrowserSearchText(server->GetName())+" "+
            sg_BrowserSearchText(server->UserNames())+" "+sg_BrowserSearchText(server->Options());
        return searchable.find(query)==std::string::npos;
    }),servers.end());
    const auto favorites=sg_BrowserFavoriteKeys();
    std::stable_sort(servers.begin(),servers.end(),[&](gServerInfo* a,gServerInfo* b) {
        const bool aFavorite=favorites.count(sg_BrowserFavoriteKey(a))!=0;
        const bool bFavorite=favorites.count(sg_BrowserFavoriteKey(b))!=0;
        if(aFavorite!=bFavorite) return aFavorite;
        if(sortKey_==nServerInfo::KEY_USERS && a->Users()!=b->Users())
            return sortAscending_ ? a->Users()<b->Users() : a->Users()>b->Users();
        if(sortKey_==nServerInfo::KEY_PING && a->Ping()!=b->Ping())
            return sortAscending_ ? a->Ping()<b->Ping() : a->Ping()>b->Ping();
        const auto nameA=sg_BrowserSearchText(a->GetName());
        const auto nameB=sg_BrowserSearchText(b->GetName());
        return (sortKey_==nServerInfo::KEY_NAME && !sortAscending_) ? nameA>nameB : nameA<nameB;
    });
    visibleServers_=static_cast<int>(servers.size());

    // Detach every mapping before reusing any row, so a reordered server cannot
    // clear another row's freshly assigned server or leave a dangling selection.
    ReverseItems();
    for(int i=0;i<items.Len();++i) static_cast<gServerMenuItem*>(items(i))->SetServer(NULL);
    const int wanted=std::max(1,visibleServers_); // Empty results still render the browser and receive input.
    while(items.Len()<wanted) tNEW(gServerMenuItem)(this);
    while(items.Len()>wanted) delete items(items.Len()-1);
    for(int i=0;i<visibleServers_;++i) static_cast<gServerMenuItem*>(items(i))->SetServer(servers[i]);
    ReverseItems();
    selected=std::max(0,items.Len()-1-fromTop);
    if(followTop_) {selected=items.Len()-1;yOffset=menuTop;}
    else if(selectedServer && selectedServer->menuItem) selected=selectedServer->menuItem->GetID();
    InvalidateRows();
#else
    // get currently selected server
    gServerMenuItem *item = NULL;
    if ( selected >= 0 && selected < items.Len() )
    {
        item = dynamic_cast<gServerMenuItem*>(items(selected));
    }
    gServerInfo* info = NULL;
    if ( item )
    {
        info = item->GetServer();
    }

    // keep the cursor position relative to the top, if possible
    int selectedFromTop = items.Len() - selected;

    ReverseItems();

    nServerInfo::CalcScoreAll();
    nServerInfo::Sort( nServerInfo::PrimaryKey( sortKey_ ) );

    int mi = 1;
    gServerInfo *run = gServerInfo::GetFirstServer();
	bool oneFound = false; //so we can display all if none were found
    while (run)
    {
		//check friend filter
		if (getFriendsEnabled())
		{
			run->show = false;
			int i;
			tString userNames = run->UserNames();
			tString* friends = getFriends();
			for (i = MAX_FRIENDS-1; i>=0; i--)
			{
				if (run->Users() > 0 && friends[i].Len() > 1 && userNames.StrPos(friends[i]) >= 0)
				{
					oneFound = true;
					run->show = true;
				}
			}
		}
        run = run->Next();
	}

	run = gServerInfo::GetFirstServer();
	{
   		while (run)
    	{
			if (run->show || oneFound == false)
			{
	        	if (mi >= items.Len())
    		        tNEW(gServerMenuItem)(this);

    	    	gServerMenuItem *item = dynamic_cast<gServerMenuItem*>(items(mi));
    	    	item->SetServer(run);
	    	    mi++;
			}
        	run = run->Next();
		}
    }

    if (items.Len() == 1)
        selected = 1;

    while(mi < items.Len() && items.Len() > 2)
    {
        uMenuItem *it = items(items.Len()-1);
        delete it;
    }

    ReverseItems();

    // keep the cursor position relative to the top, if possible ( calling function will handle the clamping )
    selected = items.Len() - selectedFromTop;

    // set cursor to currently selected server, if possible
    if ( info && info->menuItem )
    {
        selected = info->menuItem->GetID();
    }
#endif

    if (sg_RequestLANcontinuously)
    {
        static REAL timeout=-1E+32f;

        if (timeout < tSysTimeFloat())
        {
            nServerInfo::GetFromLANContinuously();
            if (!continuePoll)
            {
#if defined(AA_LIGHT_EDITION) && !defined(DEDICATED)
                sg_BrowserPrepareFavorites();
#endif
                nServerInfo::StartQueryAll( sg_queryType );
                continuePoll = true;
            }
            timeout = tSysTimeFloat()+10;
        }
    }
}

gServerMenu::gServerMenu(const char *title)
        : uMenu(title, false)
#if defined(AA_LIGHT_EDITION) && !defined(DEDICATED)
        , sortKey_(nServerInfo::KEY_USERS),sortAscending_(false),followTop_(true)
        , searchFocused_(false),searchSelectAll_(false),searchCursor_(0)
        , visibleServers_(0),totalServers_(0),nextRefresh_(-1E32)
{
    SetPlainBackground();
    SetCustomChrome();
    SetTop(.55f);
    SetRowSpacing(.078f); // Use the same coordinates for layout, text and hit testing.
    SetBot(-.665f);
    center=-.9f*rTextField::AspectWidthMultiplier();
    yOffset=menuTop;
    tNEW(gServerMenuItem)(this);
    selected=0;
}
#else
        , sortKey_( nServerInfo::KEY_SCORE )
{
    nServerInfo *run = nServerInfo::GetFirstServer();
    while (run)
    {
        gServerMenuItem *item = tNEW(gServerMenuItem)(this);
        item->SetServer(run);
        run = run->Next();
    }

    ReverseItems();

    if (items.Len() <= 0)
    {
        selected = 1;
        tNEW(gServerMenuItem)(this);
    }
    else
        selected = items.Len();
}
#endif

gServerMenu::~gServerMenu()
{
    for (int i=items.Len()-1; i>=0; i--)
        delete items(i);
}

#ifndef DEDICATED
#ifdef AA_LIGHT_EDITION
static REAL text_height=.040f;
static REAL text_width=.020f;
static REAL shrink=1.f;
static REAL displace=0;

static void sg_BrowserText(REAL x,REAL y,REAL height,char const* value,REAL width=2.0f)
{
    const REAL aspect=rTextField::AspectWidthMultiplier();
    std::string text=value;
    const REAL available=width*aspect;
    if(sr_LightTextWidth(text.c_str(),height)>available) {
        const REAL limit=available-sr_LightTextWidth("...",height);
        std::string clipped;
        REAL used=0;
        for(size_t i=0;i<text.size();) {
            if(text[i]=='0' && i+8<=text.size() && text[i+1]=='x') {
                clipped.append(text,i,8);i+=8;continue;
            }
            used+=sr_LightGlyphAdvance(static_cast<unsigned char>(text[i]),height);
            if(used>limit) break;
            clipped+=text[i++];
        }
        text=clipped+"...";
    }
    ::DisplayText(x*aspect,y,height*.5f*aspect,height,text.c_str(),-1);
}

void gServerMenu::RenderChrome()
{
    const REAL aspect=rTextField::AspectWidthMultiplier();
    const tColor muted(.57f,.64f,.76f,1), ink(.88f,.91f,.97f,1), accent=sr_ClassicAccent();
    rTextField::SetBlendColor(tColor(1,1,1,1));
    rTextField::SetDefaultColor(muted);
    tString count;
    if(HasSearch()) count<<visibleServers_<<" of "<<totalServers_<<" servers";
    else count<<visibleServers_<<(visibleServers_==1 ? " server" : " servers");
    if(getFriendsEnabled()) count<<" / friends";
    rTextField::SetDefaultColor(ink);
    sg_BrowserText(-.9f,.855f,.078f,"server browser",1.8f);
    rTextField::SetDefaultColor(muted);
    sg_BrowserText(-.9f,.765f,.034f,count);
    sr_LightBrowserActivity(continuePoll);

    aaLightRect(-.925f*aspect,.61f,.925f*aspect,.70f,.035f,.045f,.075f);
    aaLightRect(-.925f*aspect,.61f,.925f*aspect,.613f,
                searchFocused_ ? accent.r_ : .16f,searchFocused_ ? accent.g_ : .20f,searchFocused_ ? accent.b_ : .29f);
    rTextField::SetDefaultColor(search_.empty() ? muted : ink);
    const REAL searchHeight=.038f;
    std::string visible=search_;
    size_t start=0;
    // Keep the insertion point in view when a long query exceeds the field.
    while(start<searchCursor_ && sr_LightTextWidth(search_.substr(start,searchCursor_-start).c_str(),searchHeight)>1.55f*aspect) ++start;
    visible=search_.substr(start);
    if(searchFocused_ && searchSelectAll_ && !search_.empty()) {
        const REAL width=std::min(1.57f*aspect,sr_LightTextWidth(visible.c_str(),searchHeight));
        aaLightRect(-.89f*aspect,.634f,-.89f*aspect+width,.678f,.15f,.22f,.36f);
    }
    sg_BrowserText(-.89f,.655f,searchHeight,search_.empty() ? "search servers or players" : visible.c_str(),1.56f);
    if(searchFocused_ && !searchSelectAll_) {
        const REAL cursor=-.89f*aspect+sr_LightTextWidth(search_.substr(start,searchCursor_-start).c_str(),searchHeight);
        aaLightRect(cursor,.638f,cursor+2.f/sr_screenWidth,.675f,accent.r_,accent.g_,accent.b_);
    }
    rTextField::SetDefaultColor(muted);
    sg_BrowserText(.85f,.655f,.030f,search_.empty() ? "/" : "x",.05f);

    const auto sortLabel=[&](int key,REAL x,char const* label) {
        const bool active=sortKey_==key;

        rTextField::SetDefaultColor(active ? accent : muted);
        sg_BrowserText(x,.535f,.031f,label,.15f);
        if(active) {
            const REAL cx=(x+.153f)*aspect,cy=.535f,dy=sortAscending_ ? .006f : -.006f;
            glDisable(GL_TEXTURE_2D);glColor4f(accent.r_,accent.g_,accent.b_,1);
            BeginTriangles();glVertex2f(cx-.006f*aspect,cy-dy);glVertex2f(cx+.006f*aspect,cy-dy);glVertex2f(cx,cy+dy);RenderEnd(true);
        }
    };
    sortLabel(nServerInfo::KEY_NAME,-.80f,"server");
    sortLabel(nServerInfo::KEY_USERS,.43f,"users");
    sortLabel(nServerInfo::KEY_PING,.71f,"ping");
    aaLightRect(-.925f*aspect,.49f,.925f*aspect,.492f,.16f,.20f,.29f);
    rTextField::SetDefaultColor(muted);
    sg_BrowserText(-.9f,-.91f,.045f,"back",.25f);
    sg_BrowserText(.64f,-.91f,.045f,"refresh",.28f);
    sg_BrowserText(-.44f,-.91f,.028f,"click to join / scroll to browse",1.0f);
}

void gServerMenu::RenderDetails(gServerInfo const* server)
{
    const REAL aspect=rTextField::AspectWidthMultiplier();
    aaLightRect(-.925f*aspect,-.68f,.925f*aspect,-.678f,.16f,.20f,.29f);
    rTextField::SetBlendColor(tColor(1,1,1,1));
    rTextField::SetDefaultColor(tColor(.57f,.64f,.76f,1));
    if(!server) {
        sg_BrowserText(-.9f,-.735f,.031f,HasSearch() ? "try another search or clear the field" : "refresh to check for available servers",1.8f);
        return;
    }
    tString players;
    players<<"players  /  ";
    if(server->UserNamesOneLine().Len()>2) players<<server->UserNamesOneLine();
    else players<<"no one playing yet";
    sg_BrowserText(-.9f,-.735f,.031f,players,1.8f);
    tString details;
    if(server->Polling()) details<<"checking connection";
    else if(!server->Reachable()) details<<"unreachable";
    else if(server->Compatibility()!=nServerInfo::Compat_Ok) details<<"incompatible version";
    else if(server->Users()>=server->MaxUsers()) details<<"server full";
    if(server->Release().Len()>1) {if(details.Len()>1) details<<" / ";details<<server->Release();}
    if(server->Options().Len()>1) {if(details.Len()>1) details<<"  /  ";details<<server->Options();}
    sg_BrowserText(-.9f,-.795f,.029f,details,1.8f);
    sg_BrowserText(-.9f,-.85f,.027f,server->Url(),1.8f);
}
#else
static REAL text_height=.05;
static REAL text_width=.025;

static REAL shrink = .6f;
static REAL displace = .15;
#endif

void gServerMenu::Render(REAL y,
                         const tString &servername, const tString &score,
                         const tString &users     , const tString &ping)
{
    if (sr_glOut)
    {
        REAL const xAspectMultiplier = rTextField::AspectWidthMultiplier();
#ifdef AA_LIGHT_EDITION
        tString name=servername.Len()>1 ? servername : tString(tOutput("$network_master_unknown"));
        // Names keep the server author's colors and casing. Only browser chrome
        // is lowercase; the numeric columns have fixed proportional-font bounds.
        const REAL height=std::min(.055f,sr_ClassicMenuTextHeight());
        sg_BrowserText(-.80f,y,height,name,1.16f);
        sg_BrowserText(.43f,y,height,users,.23f);
        sg_BrowserText(.71f,y,height,ping,.21f);
        return;
#endif
        rTextField c(-.9f * xAspectMultiplier, y+text_height*.5, text_width * xAspectMultiplier, text_height);
        c.SetWidth(1000);

        c.SetIndent(5);


        //int posDisplacement = 0;
        tColoredString text;
        if (tColoredString::RemoveColors(servername).Len() > 1)
        {
            text << servername << "0xRESETT";
        }
        else
            text << tOutput("$network_master_unknown");

        if (ping.Len() > 1)
        {
            text.SetPos(static_cast<int>(1.35*xAspectMultiplier/c.GetCWidth())  - tColoredString::RemoveColors( ping ).Len() - 1, true );
            text << "0xRESETT";
            text << " " << ping;
        }
        else
        {
            text << "0xRESETT";
        }

        if (users.Len() > 1)
        {
            text.SetPos(static_cast<int>(1.6*xAspectMultiplier/c.GetCWidth()) - tColoredString::RemoveColors( users ).Len(), false );
            text << users;
        }

        if (score.Len() > 1)
        {
            text.SetPos(static_cast<int>(1.8*xAspectMultiplier/c.GetCWidth()) - tColoredString::RemoveColors( score ).Len(), false );
            text << score;
        }

        c << text;
    }
}

void gServerMenu::Render(REAL y,
                         const tString &servername, const tOutput &score,
                         const tOutput &users     , const tOutput &ping)
{
    tColoredString highlight, normal;
#ifdef AA_LIGHT_EDITION
    highlight << tColoredString::ColorString(.88f,.30f,.30f);
    normal << tColoredString::ColorString(.57f,.64f,.76f);
#else
    highlight << tColoredString::ColorString( 1,.7,.7 );
    normal << tColoredString::ColorString( .7,.3,.3 );
#endif

    tString sn, s, u, p;

    sn << normal;
    s << normal;
    u << normal;
    p << normal;

    switch ( sortKey_ )
    {
    case nServerInfo::KEY_NAME:
        sn = highlight;
        break;
    case nServerInfo::KEY_PING:
        p = highlight;
        break;
    case nServerInfo::KEY_USERS:
        u = highlight;
        break;
    case nServerInfo::KEY_SCORE:
        s = highlight;
        break;
    case nServerInfo::KEY_MAX:
        break;
    }

    sn << servername;// tColoredString::RemoveColors( servername );
    s  << score;
    u  << users;
    p  << ping;

    Render(y, sn, s, u, p);
}

#endif /* DEDICATED */
static bool sg_filterServernameColorStrings = true;
static tSettingItem< bool > removeServerNameColors("FILTER_COLOR_SERVER_NAMES", sg_filterServernameColorStrings);
static bool sg_filterServernameDarkColorStrings = true;
static tSettingItem< bool > removeServerNameDarkColors("FILTER_DARK_COLOR_SERVER_NAMES", sg_filterServernameDarkColorStrings);

void gServerMenuItem::Render(REAL x,REAL y,REAL alpha, bool selected)
{
#ifndef DEDICATED
#ifdef AA_LIGHT_EDITION
    gServerMenu* browser=static_cast<gServerMenu*>(menu);
    const REAL aspect=rTextField::AspectWidthMultiplier();
    const REAL rowY=y*shrink+displace;
    pointerValid=false;
    if(rowY>.451f || rowY<-.625f) return;
    if(!server) {
        rTextField::SetDefaultColor(tColor(.57f,.64f,.76f,alpha));
        sg_BrowserText(-.9f,rowY,.038f,browser->HasSearch() ? "no matching servers" : "no servers found",1.7f);
        return;
    }
    PointerBounds(-.925f*aspect,rowY-.039f,.925f*aspect,rowY+.039f);
    if(selected) {
        aaLightRect(pointerLeft,pointerBottom,pointerRight,pointerTop,.045f,.055f,.075f,alpha);
        const tColor accent=sr_ClassicAccent(alpha);
        aaLightRect(pointerLeft,pointerBottom,pointerLeft+.003f*aspect,pointerTop,accent.r_,accent.g_,accent.b_,accent.a_);
    }
    rTextField::SetDefaultColor(tColor(.88f,.91f,.97f,alpha));
    rTextField::SetBlendColor(tColor(1,1,1,1));
    tString users,ping,name;
    if(server->Reachable()) {
        users<<server->Users()<<"/"<<server->MaxUsers();
        ping<<std::max(0,std::min(10000,static_cast<int>(server->Ping()*1000)))<<" ms";
    } else {users="-";ping="-";}
    if(sg_filterServernameColorStrings) name=tColoredString::RemoveColors(server->GetName(),false);
    else if(sg_filterServernameDarkColorStrings) name=tColoredString::RemoveColors(server->GetName(),true);
    else name=server->GetName();
    browser->Render(rowY,name,tString(),users,ping);
    const bool favorite=sg_BrowserIsFavorite(server);
    sr_LightIcon(favorite?sr_StarFilled:sr_StarOutline,-.875f*aspect,rowY,.034f,
        favorite?.88f:.53f,favorite?.72f:.59f,favorite?.36f:.68f,alpha);
    return;
#else
    // REAL time=tSysTimeFloat()*10;

    SetColor( selected, alpha );

    gServerMenu *serverMenu = static_cast<gServerMenu*>(menu);

    if (server)
    {
        tColoredString name;
        tString score;
        tString users;
        tString ping;

        int p = static_cast<int>(server->Ping()*1000);
        if (p < 0)
            p = 0;
        if (p > 10000)
            p = 10000;

        int s = static_cast<int>(server->Score());
        if (server->Score() > 10000)
            s = 10000;
        if (server->Score() < -10000)
            s = -10000;

        if (server->Polling())
        {
            score << tOutput("$network_master_polling");
        }
        else if (!server->Reachable())
        {
            score << tOutput("$network_master_unreachable");
        }
        else if ( nServerInfo::Compat_Ok != server->Compatibility() )
        {
            switch( server->Compatibility() )
            {
            case nServerInfo::Compat_Upgrade:
                score << tOutput( "$network_master_upgrage" );
                break;
            case nServerInfo::Compat_Downgrade:
                score << tOutput( "$network_master_downgrage" );
                break;
            default:
                score << tOutput( "$network_master_incompatible" );
                break;
            }
        }
        else if ( server->Users() >= server->MaxUsers() )
        {
            score << tOutput( "$network_master_full" );
            score << " (" << server->Users() << "/" << server->MaxUsers() << ")";
        }
        else
        {
            if ( favorite_ )
            {
                score << "B ";
            }

            score << s;
            users << server->Users() << "/" << server->MaxUsers();
            ping  << p;
        }

        if ( sg_filterServernameColorStrings )
            name << tColoredString::RemoveColors( server->GetName(), false );
	else if ( sg_filterServernameDarkColorStrings )
            name << tColoredString::RemoveColors( server->GetName(), true );
        else
        {
            name << server->GetName();
        }

        serverMenu->Render(y*shrink + displace,
                           name,
                           score, users, ping);
    }
    else
    {
        tOutput o("$network_master_noserver");
        tString s;
        s << o;
        serverMenu->Render(y*shrink + displace,
                           s,
                           tString(""), tString(""), tString(""));

    }
#endif
#endif
}

static REAL sg_menuBottom    = -.9;
static REAL sg_requestBottom = -.9;

void gServerMenuItem::RenderBackground()
{
#ifndef DEDICATED
#ifdef AA_LIGHT_EDITION
    gBrowserMenuItem::RenderBackground();
    static_cast<gServerMenu*>(menu)->RenderDetails(server);
#else
    REAL helpTopReal = sg_requestBottom*shrink + displace - .05;;

    gBrowserMenuItem::RenderBackground();

    rTextField::SetDefaultColor( tColor(1,1,1) );

    REAL const xAspectMultiplier = rTextField::AspectWidthMultiplier();
    rTextField players( -.9, helpTopReal, text_width * xAspectMultiplier, text_height );
    if ( server )
    {
        players << tOutput( "$network_master_players" );
        if ( server->UserNamesOneLine().Len() > 2 )
            players << server->UserNamesOneLine();
        else
            players << tOutput( "$network_master_players_empty" );
        players << "\n" << tColoredString::ColorString(1,1,1);
        tColoredString uri;
        uri << server->Url() << tColoredString::ColorString(1,1,1);
        players << tOutput( "$network_master_serverinfo", server->Release(), uri, server->Options() );
    }

    {
        players << "\n";
        players.SetColor(tColor(1,1,1,displayHelp_ ? helpAlpha_ : 0));
        players << Help();
    }

    REAL helpSpace = players.GetTop() - players.GetBottom();
    REAL helpTop = -.85 + helpSpace;
    REAL helpTopScaled = ( helpTop - displace )/shrink;
    REAL helpTopMax = .25;
    REAL helpTopMin = -.9;
    if( helpTopScaled > helpTopMax )
    {
        helpTopScaled = helpTopMax;
    }
    if( helpTopScaled < helpTopMin )
    {
        helpTopScaled = helpTopMin;
    }
    sg_requestBottom = helpTopScaled;
#endif
#endif
}

#ifndef DEDICATED
static void Refresh()
{
#ifdef AA_LIGHT_EDITION
    sg_BrowserPrepareFavorites();
#endif
    continuePoll = true;
    nServerInfo::StartQueryAll( sg_queryType );
}
#endif

bool gBrowserMenuItem::Event( SDL_Event& event )
{
#ifndef DEDICATED
    switch (event.type)
    {
    case SDL_KEYDOWN:
        switch (event.key.keysym.sym)
        {
        case SDLK_r:
            {
                static double lastRefresh = - 100; //!< the time of the last manual refresh
                if ( tSysTimeFloat() - lastRefresh > 2.0 )
                {
                    lastRefresh = tSysTimeFloat();
                    // trigger refresh
                    st_ToDo( Refresh );
                    return true;
                }
            }
            break;
        default:
            break;
        }
    }
#endif

    return uMenuItem::Event( event );
}


bool gServerMenuItem::Event( SDL_Event& event )
{
#ifndef DEDICATED
    switch (event.type)
    {
    case SDL_KEYDOWN:
        switch (event.key.keysym.sym)
        {
        case SDLK_p:
            continuePoll = true;
            if ( server && tSysTimeFloat() - lastPing_ > .5f )
            {
                lastPing_ = tSysTimeFloat();

                server->SetQueryType( nServerInfo::QUERY_ALL );
                server->QueryServer();
                server->ClearInfoFlags();
            }
            return true;
            break;
        default:
            break;
        }
#ifdef AA_LIGHT_EDITION
        if(event.key.keysym.unicode=='b' && server) {
            sg_BrowserToggleFavorite(server);
            static_cast<gServerMenu*>(menu)->Update();
            return true;
        }
#else
        switch (event.key.keysym.unicode)
        {
        case '+':
            if ( server )
            {
                server->SetScoreBias( server->GetScoreBias() + 10 );
                server->CalcScore();
            }
            (static_cast<gServerMenu*>(menu))->Update();

            return true;
            break;
        case '-':
            if ( server )
            {
                server->SetScoreBias( server->GetScoreBias() - 10 );
                server->CalcScore();
            }
            (static_cast<gServerMenu*>(menu))->Update();

            return true;
            break;
        case 'b':
            if ( server && !favorite_ )
            {
                favorite_ = gServerFavorites::AddFavorite( server );
            }
            return true;
            break;
        default:
            break;
        }
#endif
    }
#endif

    return gBrowserMenuItem::Event( event );
}

void gBrowserMenuItem::RenderBackground()
{
#if !defined(AA_LIGHT_EDITION) || defined(DEDICATED)
    if( menu )
    {
        double now = tSysTimeFloat();
        static double lastTime = now;
        if( sg_menuBottom > sg_requestBottom )
        {
            sg_menuBottom -= now - lastTime;
        }
        lastTime = now;
        if( sg_menuBottom < sg_requestBottom )
        {
            sg_menuBottom = sg_requestBottom;
        }

        menu->SetBot( sg_menuBottom );
        sg_requestBottom = -.9;
    }
#endif

    sn_Receive();
    sn_SendPlanned();

    menu->GenericBackground();
#if defined(AA_LIGHT_EDITION) && !defined(DEDICATED)
    // Dense server columns need the same quiet canvas as discovery, without
    // the main menu's decorative trails passing behind numbers and hover rows.
    if(!menu->IdleFunc()) aaLightMenuArt(false);
#endif
    if (continuePoll)
    {
        continuePoll = nServerInfo::DoQueryAll(sg_simultaneous);
        sn_Receive();
        sn_SendPlanned();
    }

#ifndef DEDICATED
#ifdef AA_LIGHT_EDITION
    static_cast<gServerMenu*>(menu)->RenderChrome();
#else
    rTextField::SetDefaultColor( tColor(.8,.3,.3,1) );

	tString sn2 = tString(tOutput("$network_master_servername"));
	if (getFriendsEnabled()) //display that friends filter is on
		sn2 << " - " << tOutput("$friends_enable");

    static_cast<gServerMenu*>(menu)->Render(.62,
                                            sn2,
                                            tOutput("$network_master_score"),
                                            tOutput("$network_master_users"),
                                            tOutput("$network_master_ping"));
#endif
#endif
}

void gServerMenuItem::Enter()
{
#if defined(AA_LIGHT_EDITION) && !defined(DEDICATED)
    if(!server) return;
#endif
    nServerInfo::GetFromLANContinuouslyStop();

    menu->Exit();

    //  gLogo::SetBig(false);
    //  gLogo::SetSpinning(true);
    // gLogo::SetDisplayed(false);

    if (server)
        ConnectToServer(server);
}


void gServerMenuItem::SetServer(nServerInfo *s)
{
    if (s == server)
        return;

    if (server)
        server->menuItem = NULL;

    server = dynamic_cast<gServerInfo*>(s);

    if (server)
    {
        if (server->menuItem)
            server->menuItem->SetServer(NULL);

        server->menuItem = this;
    }

#if defined(AA_LIGHT_EDITION) && !defined(DEDICATED)
    favorite_ = sg_BrowserIsFavorite(server);
#else
    favorite_ = gServerFavorites::IsFavorite( server );
#endif
}

gServerInfo *gServerMenuItem::GetServer()
{
    return server;
}

static char const * sg_HelpText = "$network_master_browserhelp";

gServerMenuItem::gServerMenuItem(gServerMenu *men)
        :gBrowserMenuItem(men, sg_HelpText), server(NULL), lastPing_(-100), favorite_(false)
{}

gServerMenuItem::~gServerMenuItem()
{
    SetServer(NULL);

#if !defined(AA_LIGHT_EDITION) || defined(DEDICATED)
    // make sure the last entry in the array (the first menuitem)
    // stays the same
    uMenuItem* last = menu->Item(menu->NumItems()-1);
    menu->RemoveItem(last);
    menu->RemoveItem(this);
    menu->AddItem(last);
#endif
}


gServerInfo::~gServerInfo()
{
    if (menuItem)
#if defined(AA_LIGHT_EDITION) && !defined(DEDICATED)
        // Keep the row alive until the next browser update. Network discovery
        // may remove a server while that row is rendering its background.
        menuItem->SetServer(NULL);
#else
        delete menuItem;
#endif
}


void gServerStartMenuItem::Render(REAL x,REAL y,REAL alpha, bool selected)
{
#ifndef DEDICATED
#ifdef AA_LIGHT_EDITION
    const REAL aspect=rTextField::AspectWidthMultiplier();
    PointerBounds(-.925f*aspect,y*shrink+displace-.0225f,.925f*aspect,y*shrink+displace+.0225f);
    if(selected) sr_LightServerFocus(pointerLeft,pointerBottom,pointerRight,pointerTop,alpha);
#endif
    // REAL time=tSysTimeFloat()*10;

    SetColor( selected, alpha );

    tString s;
    s << tOutput("$network_master_start");
    static_cast<gServerMenu*>(menu)->Render(y*shrink + displace,
                                            s,
                                            tString(), tString(), tString());
#endif
}

void gServerStartMenuItem::Enter()
{
    nServerInfo::GetFromLANContinuouslyStop();

    menu->Exit();

    //  gLogo::SetBig(false);
    //  gLogo::SetSpinning(true);
    // gLogo::SetDisplayed(false);

    sg_HostGameMenu();
}

#if defined(AA_TEST_DRIVER) && defined(AA_LIGHT_EDITION) && !defined(DEDICATED)
class aaBrowserFixtureServer:public gServerInfo {
public:
    aaBrowserFixtureServer(const char* title,int people,int ms) {
        name=title;users=people;maxUsers_=32;ping=ms*.001f;score=100;
        static unsigned int fixturePort=20000;
        SetConnectionName(tString("browser-fixture.invalid"));SetPort(fixturePort++);
        advancedInfoSet=advancedInfoSetEver=true;timesNotAnswered=0;
        version_=sn_MyVersion();release_="0.2.8";
        userNames_=userNamesOneLine_="atlas, June, cobalt";
        options_="preview15 fortress";url_="community server";
    }
    void SetStatus(int status) {
        if(status==0) {advancedInfoSet=advancedInfoSetEver=true;timesNotAnswered=0;}
        if(status==1) {advancedInfoSet=advancedInfoSetEver=false;queried=0;timesNotAnswered=0;}
        if(status==2) {advancedInfoSet=advancedInfoSetEver=false;queried=5;timesNotAnswered=50;}
        if(status==3) users=maxUsers_;
    }
    void SetDetails(const char* details) {options_=details;}
    void SetUsers(int people) {users=people;}
};

// Render the real browser rows/chrome with a deterministic local viewport. The
// production menu loop owns input polling and frame timing, so fixtures need no
// master request or nested Enter() loop to exercise these same drawing paths.
void gServerMenu::TestDraw()
{
    extern int menuentries;
    const int previousEntries=menuentries;
    menuentries=items.Len();
    UpdateLightLayout();
    sr_ResetRenderState(true);
    glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);
    aaLightMenuArt(false);
    RenderChrome();
    RenderDetails(static_cast<gServerMenuItem*>(items(selected))->GetServer());
    InvalidateRows();
    RenderLightItems();
    menuentries=previousEntries;
    RenderEnd(true);
}

void aaTestServerPreview() {
    aaBrowserFixtureServer a("0x5b7cc2Pastel0xRESETT / fortress",12,24),b("0x388f89Open Space0xRESETT / sumo",8,36),c("0xc86e68Slow Lines0xRESETT / classic",5,18);
    gServerMenu menu("server browser");
    menu.Update();menu.TestDraw();
}

// Exercise the real server-row renderer and menu dispatch without a network request.
void aaTestServerPointer() {
    const bool previousFixture=sg_browserFixture;sg_browserFixture=true;
    const tString previousFavorites=sg_browserFavorites;
    aaBrowserFixtureServer server("pointer target",4,24);
    class TestMenu:public gServerMenu {
    public: TestMenu():gServerMenu("Pointer regression") {}
        int Selected() const {return selected;}
    } test;
    class TestRow:public gServerMenuItem {
    public: int activations=0;
        TestRow(gServerMenu* menu):gServerMenuItem(menu) {}
        void Enter() {++activations;}
    } row(&test);
    row.SetServer(&server);
    row.Render(0,.42f,1,true);
    test.SetSelected(row.GetID());
    SDL_Event event={}; event.type=SDL_MOUSEBUTTONDOWN; event.button.button=SDL_BUTTON_LEFT;
    event.button.x=sr_screenWidth/2;
    event.button.y=int((1-(.42f*shrink+displace))*sr_screenHeight/2);
    test.HandleEvent(event);
    if(row.activations!=1) std::abort();
    event.button.y=int((1-.58f)*sr_screenHeight/2);
    test.HandleEvent(event);
    if(row.activations!=1) std::abort();
    // A star toggles the address/port favorite without activating its row.
    event.button.x=int((1-.875f*rTextField::AspectWidthMultiplier())*sr_screenWidth/2);
    event.button.y=int((1-.42f)*sr_screenHeight/2);
    test.HandleEvent(event);
    if(row.activations!=1 || !sg_BrowserIsFavorite(&server)) std::abort();
    sg_BrowserToggleFavorite(&server);
    row.Render(0,.42f,1,true);
    // Server columns at the right must target the same row as the server name.
    event.type=SDL_MOUSEMOTION;event.motion.xrel=1;
    event.motion.x=int((1+.8f*rTextField::AspectWidthMultiplier())*sr_screenWidth/2);
    event.motion.y=int((1-(.42f*shrink+displace))*sr_screenHeight/2);
    test.SetSelected(0); test.HandleEvent(event);
    if(test.Selected()!=row.GetID()) std::abort();
    sg_browserFavorites=previousFavorites;sg_browserFixture=previousFixture;
}

// Called by the native smoke driver; failures abort before a screenshot can
// claim success. It leaves a complete browser frame ready for the driver's frame().
void aaTestBrowser15() {
    const tString previousFavorites=sg_browserFavorites;
    sg_browserFavorites="";sg_browserFixture=true;
    const bool previousPoll=continuePoll,previousLAN=sg_RequestLANcontinuously;
    const bool previousFriends=getFriendsEnabled();
    continuePoll=false;sg_RequestLANcontinuously=false;
    if(previousFriends) FriendsToggle();
    // Enter the production menu loop, allowing discovery/population changes on
    // separate rendered frames before a user makes an intentional selection.
    {
        class DiscoveryMenu:public gServerMenu {
            int phase=0;
            int checks=0;
            std::vector<std::unique_ptr<aaBrowserFixtureServer>> discovered;
            gServerInfo* chosen=nullptr;
            void Check(bool value) {
                ++checks;
                if(!value) {
                    int x=0,y=0;SDL_GetMouseState(&x,&y);
                    std::fprintf(stderr,"browser06 discovery phase %d check %d failed: focus=%d search=%d visible=%d mouse=%d,%d appstate=%u\n",
                        phase,checks,int(TestSearchFocused()),int(HasSearch()),TestVisible(),x,y,unsigned(SDL_GetAppState()));
                    std::abort();
                }
            }
            void OnRender() override {
                if(phase==0) {
                    for(int i=0;i<35;++i) discovered.emplace_back(new aaBrowserFixtureServer("discovering",i,30));
                    Update();
                    Check(TestSelected()==NumItems()-1 && TestOffset()==GetTop());
                } else if(phase==1) {
                    Check(Item(NumItems()-1)->pointerValid);
                    discovered.front()->SetUsers(50);Update();
                    Check(TestSelected()==NumItems()-1 && TestOffset()==GetTop());
                    Check(static_cast<gServerMenuItem*>(Item(TestSelected()))->GetServer()==discovered.front().get());
                    SDL_Event event={};event.type=SDL_KEYDOWN;event.key.keysym.sym=SDLK_DOWN;HandleEvent(event);
                    chosen=static_cast<gServerMenuItem*>(Item(TestSelected()))->GetServer();
                } else if(phase==2) {
                    discovered.emplace_back(new aaBrowserFixtureServer("late arrival Z",60,10));Update();
                    Check(!TestFollowsTop());
                    Check(static_cast<gServerMenuItem*>(Item(TestSelected()))->GetServer()==chosen);
                    SDL_Event event={};event.type=SDL_KEYDOWN;event.key.keysym.sym=SDLK_RIGHT;HandleEvent(event);
                    Check(TestFollowsTop() && TestSelected()==NumItems()-1 && TestOffset()==GetTop());
                    // Exercise a real queued click and key in the same pump.
                    // Some SDL 1.2 keydowns carry a symbol but no Unicode text.
                    SDL_Event click={};click.type=SDL_MOUSEBUTTONDOWN;click.button.button=SDL_BUTTON_LEFT;
                    click.button.x=sr_screenWidth/2;click.button.y=int(.1725f*sr_screenHeight);
                    Check(SDL_PushEvent(&click)==0);
                    click.type=SDL_MOUSEBUTTONUP;Check(SDL_PushEvent(&click)==0);
                    SDL_Event letter={};letter.type=SDL_KEYDOWN;letter.key.state=SDL_PRESSED;
                    letter.key.keysym.sym=SDLK_z;Check(SDL_PushEvent(&letter)==0);
                    letter.type=SDL_KEYUP;letter.key.state=SDL_RELEASED;Check(SDL_PushEvent(&letter)==0);
                } else if(phase==3) {
                    Check(TestSearchFocused() && HasSearch() && TestVisible()==1);
                    Check(static_cast<gServerMenuItem*>(Item(TestSelected()))->GetServer()==discovered.back().get());
#if defined(_WIN32)
                    // Repeat the focus handoff through Windows messages, not
                    // SDL_PushEvent: this exercises SDL's native translation.
                    SDL_Event escape={};escape.type=SDL_KEYDOWN;escape.key.keysym.sym=SDLK_ESCAPE;
                    HandleEvent(escape);HandleEvent(escape);
                    Check(!TestSearchFocused() && !HasSearch());
                    SDL_SysWMinfo info={};SDL_VERSION(&info.version);
                    Check(SDL_GetWMInfo(&info)>0 && info.window);
                    // Windib samples position only with SDL_APPMOUSEFOCUS;
                    // model the native mouse entry as well as the warp. Hidden
                    // test windows otherwise never get that Windows message.
                    const int targetX=sr_screenWidth/2,targetY=int(.1725f*sr_screenHeight);
                    const LPARAM point=MAKELPARAM(targetX,targetY);
                    SDL_WarpMouse(targetX,targetY);
                    Check(PostMessageW(info.window,WM_MOUSEMOVE,0,point)!=FALSE);
                    SDL_PumpEvents();
                    int mouseX=0,mouseY=0;SDL_GetMouseState(&mouseX,&mouseY);
                    Check(mouseX==targetX && mouseY==targetY);
                    Check(PostMessageW(info.window,WM_LBUTTONDOWN,MK_LBUTTON,point)!=FALSE);
                    Check(PostMessageW(info.window,WM_LBUTTONUP,0,point)!=FALSE);
                    const LPARAM key=1 | (LPARAM(MapVirtualKeyW('Z',MAPVK_VK_TO_VSC))<<16);
                    Check(PostMessageW(info.window,WM_KEYDOWN,'Z',key)!=FALSE);
                    Check(PostMessageW(info.window,WM_KEYUP,'Z',key | LPARAM(0xc0000000u))!=FALSE);
#else
                    Exit();
#endif
                } else {
                    Check(TestSearchFocused() && HasSearch() && TestVisible()==1);
                    Check(static_cast<gServerMenuItem*>(Item(TestSelected()))->GetServer()==discovered.back().get());
                    Exit();
                }
                ++phase;
            }
        public: DiscoveryMenu():gServerMenu("discovery regression") {}
        } discovery;
        discovery.Enter();
    }
    aaTestServerPointer();
    {
        auto saved=std::unique_ptr<aaBrowserFixtureServer>(new aaBrowserFixtureServer("omitted favorite",4,20));
        const auto key=sg_BrowserFavoriteKey(saved.get());
        sg_BrowserToggleFavorite(saved.get());saved.reset();
        const auto findSaved=[&]() -> gServerInfo* {
            gServerInfo* found=nullptr;
            for(auto server=gServerInfo::GetFirstServer();server;server=server->Next()) {
                if(sg_BrowserFavoriteKey(server)==key) {if(found) std::abort();found=server;}
            }
            return found;
        };
        sg_BrowserSeedFavorites();sg_BrowserSeedFavorites();
        auto restored=findSaved();
        if(!restored || restored->Reachable() || !restored->favoriteOnly || !sg_BrowserIsFavorite(restored)) std::abort();
        delete restored; // Closing discovery/reopening after the master omits it.
        sg_BrowserSeedFavorites();restored=findSaved();
        if(!restored) std::abort();
        sg_BrowserToggleFavorite(restored);sg_BrowserSeedFavorites();
        if(findSaved() || !sg_BrowserFavoriteKeys().empty()) std::abort();
    }
    std::vector<std::unique_ptr<aaBrowserFixtureServer>> servers;
    const char* names[]={"0x5b7cc2Pastel0xRESETT / fortress","0x388f89Open Space0xRESETT / sumo",
        "0xc86e68Slow Lines0xRESETT / classic","0x725fb0Night Shift0xRESETT / fortress",
        "0x409999Northbound0xRESETT / racing","0xa77937Amber Room0xRESETT / teams"};
    for(int i=0;i<22;++i) {
        tString name;
        if(i<6) name=names[i];else name<<"community "<<i<<" / classic";
        servers.emplace_back(new aaBrowserFixtureServer(name,22-i,15+i*7));
    }
    {
        gServerMenu browser("server browser");
        browser.Update();
        int check=0;
        const auto require=[&](bool condition) {
            ++check;
            if(!condition) {std::fprintf(stderr,"browser15 fixture failed check %d\n",check);std::abort();}
        };
        const auto key=[&](SDLKey sym,Uint16 unicode=0,int mod=KMOD_NONE) {
            SDL_Event event={};event.type=SDL_KEYDOWN;event.key.keysym.sym=sym;
            event.key.keysym.unicode=unicode;event.key.keysym.mod=static_cast<SDLMod>(mod);browser.HandleEvent(event);
        };
        const auto type=[&](const char* text) {for(;*text;++text) key(SDLKey(static_cast<unsigned char>(*text)),static_cast<unsigned char>(*text));};
        const auto click=[&](REAL x,REAL y) {
            SDL_Event event={};event.type=SDL_MOUSEBUTTONDOWN;event.button.button=SDL_BUTTON_LEFT;
            event.button.x=int((1+x*rTextField::AspectWidthMultiplier())*sr_screenWidth/2);
            event.button.y=int((1-y)*sr_screenHeight/2);browser.HandleEvent(event);
        };
        const auto top=[&]() {return static_cast<gServerMenuItem*>(browser.Item(browser.NumItems()-1))->GetServer();};
        require(browser.TestSortKey()==nServerInfo::KEY_USERS && !browser.TestSortAscending());
        require(top()==servers.front().get());
        const REAL topOffset=browser.TestOffset();
        const auto scrollDown=[&]() {
            browser.SetSelected(browser.NumItems()-1);
            SDL_Event wheel={};wheel.type=SDL_MOUSEBUTTONDOWN;wheel.button.button=SDL_BUTTON_WHEELDOWN;
            for(int i=0;i<4;++i) browser.HandleEvent(wheel);
            require(browser.TestSelected()<browser.NumItems()-1 && browser.TestOffset()>topOffset);
        };
        const auto atTop=[&]() {
            require(browser.TestSelected()==browser.NumItems()-1);
            require(std::fabs(browser.TestOffset()-topOffset)<.001f);
        };
        scrollDown();
        const int retained=browser.TestSelected();const REAL retainedOffset=browser.TestOffset();
        browser.Update();require(browser.TestSelected()==retained && browser.TestOffset()==retainedOffset);
        click(.73f,.535f);
        require(browser.TestSortKey()==nServerInfo::KEY_PING && browser.TestSortAscending());
        require(top()==servers.front().get());
        atTop();scrollDown();
        click(.73f,.535f);
        require(!browser.TestSortAscending() && top()==servers.back().get());
        atTop();scrollDown();
        click(.44f,.535f);
        require(browser.TestSortKey()==nServerInfo::KEY_USERS && !browser.TestSortAscending());
        atTop();scrollDown();click(.44f,.535f);require(browser.TestSortAscending() && top()==servers.back().get());
        atTop();scrollDown();key(SDLK_LEFT);require(browser.TestSortKey()==nServerInfo::KEY_PING);
        atTop();scrollDown();key(SDLK_RIGHT);require(browser.TestSortKey()==nServerInfo::KEY_USERS);atTop();

        scrollDown();key(SDLK_n,'n',KMOD_CTRL);
        require(browser.TestSortKey()==nServerInfo::KEY_NAME && browser.TestSortAscending());
        require(top()==servers[5].get()); // Amber Room, ignoring the leading color code
        atTop();scrollDown();click(-.70f,.535f);
        require(!browser.TestSortAscending() && top()==servers[2].get()); // Slow Lines
        atTop();

        // Score shortcuts do nothing in the modern browser.
        const int previousSort=browser.TestSortKey();
        const int oldBias=top()->GetScoreBias();
        key(SDLK_s,'s',KMOD_CTRL);key(SDLK_PLUS,'+');key(SDLK_MINUS,'-');
        require(browser.TestSortKey()==previousSort && top()->GetScoreBias()==oldBias);
        key(SDLK_RIGHT);

        // Favorites are keyed by address AND port, survive config serialization,
        // and stay above every normal server under both directions of all sorts.
        sg_BrowserToggleFavorite(servers[7].get());sg_BrowserToggleFavorite(servers[8].get());
        require(!sg_BrowserIsFavorite(servers[9].get()));
        std::ostringstream savedFavorites;sg_browserFavoritesConf.WriteVal(savedFavorites);
        sg_browserFavorites="";
        require(!sg_BrowserIsFavorite(servers[7].get()));
        std::istringstream restoredFavorites(savedFavorites.str());sg_browserFavoritesConf.ReadVal(restoredFavorites);
        require(sg_BrowserIsFavorite(servers[7].get()) && sg_BrowserIsFavorite(servers[8].get()));
        servers[8]->SetStatus(2);
        const auto favoritesFirst=[&]() {
            require(sg_BrowserIsFavorite(top()));
            require(sg_BrowserIsFavorite(static_cast<gServerMenuItem*>(browser.Item(browser.NumItems()-2))->GetServer()));
            require(!sg_BrowserIsFavorite(static_cast<gServerMenuItem*>(browser.Item(browser.NumItems()-3))->GetServer()));
        };
        for(REAL column:{.73f,.44f,-.70f}) {
            for(int i=0;i<2;++i) {
                click(column,.535f);favoritesFirst();
                const bool ascending=browser.TestSortAscending();
                const bool firstSeven=browser.TestSortKey()==nServerInfo::KEY_USERS ? !ascending : ascending;
                require(top()==servers[firstSeven?7:8].get());
            }
        }
        browser.TestDraw();
        const auto starred=top();click(-.875f,.45f);
        require(!sg_BrowserIsFavorite(starred) && !browser.TestExited());
        sg_browserFavorites="";servers[8]->SetStatus(0);
        key(SDLK_RIGHT);

        // Filtering must survive scrolling and a live list refresh. Exercise
        // the printable 'r' shortcut and SDL's DEL character as real input.
        click(-.4f,.655f);type("fo");
        SDL_Event scroll={};scroll.type=SDL_MOUSEBUTTONDOWN;scroll.button.button=SDL_BUTTON_WHEELDOWN;
        browser.HandleEvent(scroll);
        scroll.type=SDL_MOUSEBUTTONUP;browser.HandleEvent(scroll);
        browser.Update();require(browser.TestSearchFocused());
        key(SDLK_r,'r');key(SDLK_ESCAPE);
        require(!browser.HasSearch() && browser.TestSearchFocused());
        type("pastexl");key(SDLK_LEFT);key(SDLK_LEFT);key(SDLK_DELETE,127);
        require(browser.TestVisible()==1 && top()==servers.front().get());
        key(SDLK_ESCAPE);

        click(-.4f,.655f);require(browser.TestSearchFocused());type("pREVIEW15");
        require(browser.TestVisible()==22);
        key(SDLK_n,'n',KMOD_CTRL);key(SDLK_s,'s',KMOD_CTRL);
        require(browser.TestSearchFocused() && browser.TestSortKey()==nServerInfo::KEY_USERS);
        auto searchSelection=static_cast<gServerMenuItem*>(browser.Item(browser.TestSelected()))->GetServer();
        const int savedBias=searchSelection->GetScoreBias();
        key(SDLK_PLUS,'+');
        require(browser.TestVisible()==0 && searchSelection->GetScoreBias()==savedBias);
        key(SDLK_BACKSPACE);
        require(browser.TestVisible()==22);
        key(SDLK_a,'a',KMOD_CTRL);type("no-such-server-9187");
        require(browser.TestVisible()==0 && browser.NumItems()==1);
        browser.Item(0)->Enter();require(!browser.TestExited());
        key(SDLK_a,'a',KMOD_CTRL);type("jUNE");require(browser.TestVisible()==22);
        key(SDLK_a,'a',KMOD_CTRL);type("pastel");require(browser.TestVisible()==1 && top()==servers.front().get());
        const tString authoredName=servers.front()->GetName();browser.Update();
        require(servers.front()->GetName()==authoredName && browser.TestVisible()==1);
        // A disappearing selected server leaves a safe placeholder until refresh.
        servers.front().reset();browser.Update();
        require(browser.TestVisible()==0 && browser.NumItems()==1);
        key(SDLK_ESCAPE);require(browser.TestSearchFocused());
        key(SDLK_ESCAPE);require(!browser.TestSearchFocused());

        browser.SetSelected(browser.NumItems()-1);browser.TestDraw();
        const int selected=browser.TestSelected();const REAL offset=browser.TestOffset();
        SDL_Event wheel={};wheel.type=SDL_MOUSEBUTTONDOWN;wheel.button.button=SDL_BUTTON_WHEELDOWN;
        browser.HandleEvent(wheel);
        require(browser.TestSelected()==selected-3 && browser.TestOffset()>offset);
        browser.TestDraw();
        wheel.button.button=SDL_BUTTON_WHEELUP;browser.HandleEvent(wheel);
        require(browser.TestSelected()==selected && std::fabs(browser.TestOffset()-offset)<.001f);
        for(int i=0;i<20;++i) browser.HandleEvent(wheel);
        require(browser.TestSelected()==browser.NumItems()-1);
        wheel.button.button=SDL_BUTTON_WHEELDOWN;
        for(int i=0;i<20;++i) browser.HandleEvent(wheel);
        require(browser.TestSelected()==0);

        // Header/search chrome must not activate a stale row after a re-sort.
        click(-.4f,.655f);key(SDLK_a,'a',KMOD_CTRL);type("preview15");key(SDLK_RETURN);
        require(!browser.TestExited() && browser.TestVisible()==21);
        key(SDLK_f,'f',KMOD_CTRL);key(SDLK_BACKSPACE);key(SDLK_RETURN);
        servers[3]->SetStatus(3);servers[4]->SetStatus(1);servers[5]->SetStatus(2);
        for(auto& server:servers) if(server) server->SetDetails("fortress / fast turns");
        browser.Update();browser.SetSelected(servers[1]->menuItem->GetID());browser.TestDraw();
    }
    if(previousFriends) FriendsToggle();
    continuePoll=previousPoll;sg_RequestLANcontinuously=previousLAN;
    sg_browserFavorites=previousFavorites;sg_browserFixture=false;
}
#endif



gServerStartMenuItem::gServerStartMenuItem(gServerMenu *men)
        :gBrowserMenuItem(men, *sg_StartHelpText)
{}

gServerStartMenuItem::~gServerStartMenuItem()
{
}


