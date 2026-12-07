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

#include "uInput.h"
#include "tMemManager.h"
#include "rScreen.h"
#include "tInitExit.h"
#include "tConfiguration.h"
#include "rConsole.h"
#include "uMenu.h"
#include "tSysTime.h"
#if defined(AA_LIGHT_EDITION) && !defined(DEDICATED)
#include "tDirectories.h"
#include <array>
#include <cstdlib>
#include <fstream>
#include <memory>
#include <sstream>
#include <string>
#include <vector>
extern bool sg_ClassicTurnTraceState(int player,int& turns,int& winding,int& alive,
    double& gameTime,double& cycleTime,double& lastTurnTime,double& turnDelay,double& sameTurnDelay,double& speed);
#endif
#if defined(AA_TEST_DRIVER) && defined(AA_LIGHT_EDITION) && !defined(DEDICATED)
#include "uInputQueue.h"
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <set>
#endif

bool su_mouseGrab = false;

static uAction* su_allActions[uMAX_ACTIONS];
static int     su_allActionsLen = 0;

uAction::uAction(uAction *&anchor,const char* name,
                 int priority_,
                 uInputType t)
        :tListItem<uAction>(anchor),tooltip_(NULL),type(t),priority(priority_),internalName(name){
    globalID = localID = su_allActionsLen++;

    tASSERT(localID < uMAX_ACTIONS);

    su_allActions[localID] = this;

    tString descname;
    descname << "input_" << name << "_text";
    tToLower( descname );

    const_cast<tOutput&>(description).AddLocale(descname);

    tString helpname;
    helpname << "input_" << name << "_help";
    tToLower( helpname );

    const_cast<tOutput&>(helpText).AddLocale(helpname);
}

uAction::uAction(uAction *&anchor,const char* name,
                 const tOutput& desc,
                 const tOutput& help,
                 int priority_,
                 uInputType t)
        :tListItem<uAction>(anchor),tooltip_(NULL),type(t),priority(priority_),internalName(name), description(desc), helpText(help){
    globalID = localID = su_allActionsLen++;

    tASSERT(localID < uMAX_ACTIONS);

    su_allActions[localID] = this;
}

uAction::~uAction(){
    su_allActions[localID] = NULL;
}

uAction * uAction::Find( char const * name )
{
    for(int i=su_allActionsLen-1;i>=0;i--)
        if(!strcmp(name,su_allActions[i]->internalName))
            return su_allActions[i];

    return 0;
}

// ****************************************
// a configuration class for keyboard binds
// ****************************************

class tConfItem_key:public tConfItemBase{
public:
    tConfItem_key():tConfItemBase("KEYBOARD"){}
    ~tConfItem_key(){}

    // write the complete keymap
    virtual void WriteVal(std::ostream &s){
        int first=1;
        for(int keysym=SDLK_NEWLAST-1;keysym>=0;keysym--){
            if (keymap[keysym]){

                if (!first)
                    s << "\nKEYBOARD\t";
                else
                    first=0;

                s << keysym << '\t';
                keymap[keysym]->Write(s);
            }
        }
        if (first)
            s << "-1";
    }

    // read one keybind
    virtual void ReadVal(std::istream &s){
        tString in;
        int keysym;
        s >> keysym;
        if (keysym>=0){
            tASSERT(keysym < SDLK_NEWLAST);
            s >> in;
            if (uBindPlayer::IsKeyWord(in))
            {
                keymap[keysym] = NULL;
                keymap[keysym]=uBindPlayer::NewBind(s);
                if (!keymap[keysym]->act)
                {
                    keymap[keysym]=NULL;
                }
                /* if (global_bind::IsKeyWord(in))
                   keymap[keysym]=new global_bind(s); */
            }
        }
        char c=' ';
        while(c!='\n' && s.good() && !s.eof()) c=s.get();
    }
};

// we need just one
static tConfItem_key x;

static uAction *s_playerActions;
static uAction *s_cameraActions;
static uAction *s_globalActions;

uActionPlayer::uActionPlayer(const char *name,
                             int priority,
                             uInputType t)
    :uAction(s_playerActions,name,priority,t){}

uActionPlayer::uActionPlayer(const char *name,
                             const tOutput& desc,
                             const tOutput& help,
                             int priority,
                             uInputType t)
        :uAction(s_playerActions,name,desc,help,priority,t){}

uActionPlayer::~uActionPlayer(){}

bool uActionPlayer::operator==(const uActionPlayer &x){
    return x.globalID == globalID;}

uActionPlayer *uActionPlayer::Find(int id){
    uAction *run = s_playerActions;

    while (run){
        if (run->ID() == id)
            return static_cast<uActionPlayer*>(run);
        run = run->Next();
    }

    return NULL;
}


uActionCamera::uActionCamera(const char *name,
                             int priority,
                             uInputType t)
    :uAction(s_cameraActions,name,priority,t){}

uActionCamera::~uActionCamera(){}

bool uActionCamera::operator==(const uActionCamera &x){
    return x.globalID == globalID;}


// global actions
uActionGlobal::uActionGlobal(const char *name,
                             int priority,
                             uInputType t)
        :uAction(s_globalActions,name,priority,t){}

uActionGlobal::~uActionGlobal(){}

bool uActionGlobal::operator==(const uActionGlobal &x){
    return x.globalID == globalID;}

bool uActionGlobal::IsBreakingGlobalBind(int sym){
    if (!keymap[sym])
        return false;
    uAction *act=keymap[sym]->act;
    if (!act)
        return false;

    return uActionGlobalFunc::IsBreakingGlobalBind(act);
}

// ***************************
//    the generic keymaps
// ***************************

tJUST_CONTROLLED_PTR< uBind > keymap[SDLK_NEWLAST];
bool                          pressed[SDLK_NEWLAST];

static void keyboard_init(){
    for(int i=0;i<SDLK_NEWLAST;i++)
        keymap[i]=NULL;
    //uBindPlayer::Init();
    //global_bind::Init();
}

static void keyboard_exit(){
    for(int i=0;i<SDLK_NEWLAST;i++)
        keymap[i] = 0;
    //uBindPlayer::Init();
    //global_bind::Init();
}

static tInitExit keyboard_ie(&keyboard_init, &keyboard_exit);

// *********************************************
// generic keypress/mouse movement binding class
// *********************************************

uBind::~uBind(){}

uBind::uBind(uAction *a ):lastValue_(0), delayedValue_(0), lastSym_(-1), lastTime_(-1), act(a){}

uBind::uBind(std::istream &s): lastValue_(0), delayedValue_(0), lastSym_(-1), lastTime_(-1), act(NULL)
{
    std::string name;
    s >> name;
    act = uAction::Find( name.c_str() );
}

void uBind::Write(std::ostream &s){
    s << act->internalName << '\t';
}

bool GlobalAct(uAction *act,REAL x){
    return uActionGlobalFunc::GlobalAct(act,x);
}

bool uBind::Activate(REAL x, bool delayed )
{
    delayedValue_ = x;

    if ( !delayed || !Delayable() )
    {
        lastValue_ = x;
        return this->DoActivate( x );
    }

    return true;
}

void uBind::HanldeDelayed()
{
    if ( lastValue_ != delayedValue_ )
    {
        lastValue_ = delayedValue_;
        this->DoActivate( delayedValue_ );
    }
}

REAL su_doubleBindTimeout=-10.0f;

bool uBind::IsDoubleBind( int sym )
{
    double currentTime = tSysTimeFloat();

    // if a different key was used for this action a short while ago, give alarm.
    bool ret = ( su_doubleBindTimeout > 0 && sym != lastSym_ && currentTime - lastTime_ < su_doubleBindTimeout );

    // store last usage
    lastSym_ = sym;
    lastTime_ = currentTime;

    // return result
    return ret;
}

// *******************
// player config
// *******************

static int nextid = 0;

uPlayerPrototype* uPlayerPrototype::PlayerConfig(int i){
    tASSERT(i>=0 && i<uMAX_PLAYERS);
    return playerConfig[i];
}


uPlayerPrototype::uPlayerPrototype(){
    static bool inited=false;
    if (!inited)
    {
        for(int i=uMAX_PLAYERS-1; i >=0; i--)
            playerConfig[i] = NULL;

        inited = true;
    }

    id = nextid++;
    tASSERT(id < uMAX_PLAYERS);
    playerConfig[id] = this;


}

uPlayerPrototype::~uPlayerPrototype(){
    playerConfig[id] = NULL;
}

uPlayerPrototype* uPlayerPrototype::playerConfig[uMAX_PLAYERS];

int uPlayerPrototype::Num(){return nextid;}

// *******************
// Input configuration
// *******************


// *****************************************************
//  Menuitem for input selection
// *****************************************************

static char const * keyname(int sym){
#ifndef DEDICATED
    if (sym<=SDLK_LAST)
        return SDL_GetKeyName(static_cast<SDLKey>(sym));
    else switch (sym){
        case SDLK_MOUSE_X_PLUS: return "Mouse right";
        case SDLK_MOUSE_X_MINUS: return "Mouse left";
        case SDLK_MOUSE_Y_PLUS: return "Mouse up";
        case SDLK_MOUSE_Y_MINUS: return "Mouse down";
        case SDLK_MOUSE_Z_PLUS: return "Mouse z up";
        case SDLK_MOUSE_Z_MINUS: return "Mouse z down";
        case SDLK_MOUSE_BUTTON_1: return "Mousebutton 1";
        case SDLK_MOUSE_BUTTON_2: return "Mousebutton 2";
        case SDLK_MOUSE_BUTTON_3: return "Mousebutton 3";
        case SDLK_MOUSE_BUTTON_4: return "Mousebutton 4";
        case SDLK_MOUSE_BUTTON_5: return "Mousebutton 5";
        case SDLK_MOUSE_BUTTON_6: return "Mousebutton 6";
        case SDLK_MOUSE_BUTTON_7: return "Mousebutton 7";
        }
#endif
    return "";
}

class uMenuItemInput: uMenuItem{
    uAction      *act;
    int         ePlayer;
    bool        active;
public:
    uMenuItemInput(uMenu *M,uAction *a,int p)
            :uMenuItem(M,a->helpText),act(a),ePlayer(p),active(0){
    }

    virtual ~uMenuItemInput(){}
#if defined(AA_LIGHT_EDITION) && !defined(DEDICATED)
    bool CapturesPointer() const override {return active;}
#endif

    virtual void Render(REAL x,REAL y,REAL alpha=1,bool selected=0){
        DisplayText(REAL(x-.02),y,act->description,selected,alpha,1);

        if (active)
        {
            tString s;
            s << tOutput("$input_press_any_key");
            DisplayText(REAL(x+.02),y,s,selected,alpha,-1);
        }
        else{
            tString s;

            bool first=1;

            for(int keysym=SDLK_NEWLAST-1;keysym>=0;keysym--)
                if(keymap[keysym] &&
                        keymap[keysym]->act==act &&
                        keymap[keysym]->CheckPlayer(ePlayer)){
                    if (!first)
                        s << ", ";
                    else
                        first=0;

                    s << keyname(keysym);
                }
            if(!first)
                DisplayText(REAL(x+.02),y,s,selected,alpha,-1);
            else
                DisplayText(REAL(x+.02),y,tOutput("$input_items_unbound"),selected,alpha,-1);
        }
    }

    virtual void Enter(){
        active=1;
    }

#define MTHRESH 5
#define MREL    2

#ifndef DEDICATED

    virtual bool Event(SDL_Event &e){
        int sym=-1;
        switch (e.type){
        case SDL_MOUSEMOTION:
            if(active){
                REAL xrel=e.motion.xrel;
                REAL yrel=-e.motion.yrel;

                if (fabs(xrel)>MREL*fabs(yrel)){ // x motion
                    if (xrel>MTHRESH) // left
                        sym=SDLK_MOUSE_X_PLUS;
                    if (xrel<-MTHRESH) // left
                        sym=SDLK_MOUSE_X_MINUS;
                }

                if (fabs(yrel)>MREL*fabs(xrel)){ // x motion
                    if (yrel>MTHRESH) // left
                        sym=SDLK_MOUSE_Y_PLUS;
                    if (yrel<-MTHRESH) // left
                        sym=SDLK_MOUSE_Y_MINUS;
                }

                if (sym>0)
                    active=0;
            }

            break;
        case SDL_MOUSEBUTTONDOWN:
            if(active){
                int button=e.button.button;
                if (button<=MOUSE_BUTTONS)
                    sym=SDLK_MOUSE_BUTTON_1+button-1;

                active=0;
            }
            break;

        case SDL_KEYDOWN:{
                SDL_keysym &c=e.key.keysym;
                if(!active){
                    if (c.sym==SDLK_DELETE || c.sym==SDLK_BACKSPACE)
                    {
                        for(int keysym=SDLK_NEWLAST-1;keysym>=0;keysym--)
                            if(keymap[keysym] &&
                                    keymap[keysym]->act==act &&
                                    keymap[keysym]->CheckPlayer(ePlayer)){
                                keymap[keysym]=NULL;
                            }
                        return true;
                    }
                    return false;
                }

                active=0;

                if (c.sym!=SDLK_ESCAPE)
                    sym=c.sym;
                else
                    return true;
            }
            break;
        default:
            return(false);
        }

        if(sym>=0){
            if(keymap[sym] &&
                    keymap[sym]->act==act &&
                    keymap[sym]->CheckPlayer(ePlayer)){
                keymap[sym]=NULL;
            }
            else{
                keymap[sym]=NULL;
                keymap[sym]=uBindPlayer::NewBind(act,ePlayer);
            }
            return true;
        }
        return false;
    }
#endif

    virtual tString Help(){
        tString ret;
        ret << helpText << "\n";
        ret << tOutput("$input_item_help");
        return ret;
    }
};

#if defined(AA_TEST_DRIVER) && defined(AA_LIGHT_EDITION) && !defined(DEDICATED)
static void aaTestClassicBindingMenu();

void aaTestClassicBindings()
{
    aaTestClassicBindingMenu();
    class TestMenu : public uMenu {
    public:
        TestMenu() : uMenu(tOutput("mouse bindings"), false) {}
        using uMenu::HandleEvent;
    } menu;

    uAction* turnLeft=uAction::Find("CYCLE_TURN_LEFT");
    if (!turnLeft) std::abort();
    const int player = 2;
    uMenuItemInput binding(&menu, turnLeft, player);
    menu.SetSelected(0);
    const auto check = [&](SDL_Event event, int symbol) {
        tJUST_CONTROLLED_PTR<uBind> previous = keymap[symbol];
        keymap[symbol] = NULL;
        // There are no rendered hit boxes. An armed row must still capture this event.
        binding.Enter();
        menu.HandleEvent(event);
        const bool bound = keymap[symbol] && keymap[symbol]->act == turnLeft &&
                           keymap[symbol]->CheckPlayer(player) && !binding.CapturesPointer();
        keymap[symbol] = previous;
        if (!bound) {
            std::fprintf(stderr, "Failed to bind mouse symbol %d through the controls menu\n", symbol);
            std::abort();
        }
    };

    SDL_Event motion = {};
    motion.type = SDL_MOUSEMOTION;
    motion.motion.xrel = 12;
    check(motion, SDLK_MOUSE_X_PLUS);
    motion.motion.xrel = -12;
    check(motion, SDLK_MOUSE_X_MINUS);
    motion.motion.xrel = 0;
    motion.motion.yrel = -12;
    check(motion, SDLK_MOUSE_Y_PLUS);
    motion.motion.yrel = 12;
    check(motion, SDLK_MOUSE_Y_MINUS);

    SDL_Event button = {};
    button.type = SDL_MOUSEBUTTONDOWN;
    for (Uint8 which : {SDL_BUTTON_RIGHT, SDL_BUTTON_MIDDLE, SDL_BUTTON_WHEELUP, SDL_BUTTON_WHEELDOWN}) {
        button.button.button = which;
        check(button, SDLK_MOUSE_BUTTON_1 + which - 1);
    }
}
#endif

namespace
{
class Input_Comparator
{
public:
    static int Compare( const uAction* a, const uAction* b )
    {
        if ( a->priority < b->priority )
            return 1;
        else if ( a->priority > b->priority )
            return -1;
        return tString::CompareAlphaNumerical( a->internalName, b->internalName );
    }
};

#if defined(AA_LIGHT_EDITION) && !defined(DEDICATED)
bool su_ShowClassicBinding(const std::string& id, bool global) {
    if (id=="LOOK_LEFT" || id=="LOOK_RIGHT" || id=="BANK_UP" || id=="BANK_DOWN" ||
        id.compare(0,13,"INSTANT_CHAT_")==0 || id.compare(0,5,"MOVE_")==0 || id=="TOGGLE_SPECTATOR") return false;

    return !global || id=="INGAME_MENU" || id=="SCORE" || id=="TOGGLE_FULLSCREEN" ||
        id=="PAUSE_GAME" || id=="CONSOLE_INPUT" || id=="SCREENSHOT" || id=="MESS_UP" ||
        id=="MESS_DOWN" || id=="MESS_END";
}

struct ClassicBinding {uAction* action;int player;};

std::vector<ClassicBinding> su_ClassicBindings(int player) {
    std::vector<ClassicBinding> bindings;
    const auto append = [&](uAction*& actions, int slot) {
        uAction::Sort<Input_Comparator>(actions);
        for (uAction* action=actions; action; action=action->Next()) {
            if (su_ShowClassicBinding(static_cast<const char*>(action->internalName),slot==0))
                bindings.push_back({action,slot});
        }
    };
    append(s_playerActions,player);
    append(s_cameraActions,player);
    append(s_globalActions,0);
    return bindings;
}
#endif
}

#if defined(AA_TEST_DRIVER) && defined(AA_LIGHT_EDITION) && !defined(DEDICATED)
static void aaTestClassicBindingMenu() {
    std::set<std::string> names,globals;
    const auto check=[](bool ok,const char* issue) {
        if(!ok) {std::fprintf(stderr,"Combined binds menu: %s\n",issue);std::abort();}
    };
    for(const auto& binding:su_ClassicBindings(1)) {
        const char* id=binding.action->internalName;
        check(names.insert(id).second,"duplicate action");
        check(binding.player==0 || binding.player==1,"unexpected local player slot");
        if(binding.player==0)globals.insert(id);
    }
    for(const char* id:{"CYCLE_TURN_LEFT","GLANCE_LEFT","GLANCE_RIGHT","GLANCE_BACK","ZOOM_IN","ZOOM_OUT","SWITCH_VIEW"})
        check(names.count(id) && !globals.count(id),id);
    for(const char* id:{"LOOK_LEFT","LOOK_RIGHT","BANK_UP","BANK_DOWN"})
        check(!names.count(id) && uAction::Find(id),id);
    check(globals==std::set<std::string>{"INGAME_MENU","SCORE","TOGGLE_FULLSCREEN","PAUSE_GAME","CONSOLE_INPUT",
        "SCREENSHOT","MESS_UP","MESS_DOWN","MESS_END"},"unexpected global actions");
}
#endif

static void s_InputConfigGeneric(int ePlayer, uAction *&actions,const tOutput &title){
    uMenuItemInput **input;

    uMenu input_menu(title);

    uActionTooltip::Disable(ePlayer+1);

    uAction::Sort<Input_Comparator>(actions);

    int len = uAction::Len(actions);

    input=tNEW(uMenuItemInput*)[len];
    int a=0;
    for(uAction *A=actions;A; A = A->Next()){
        input[a++]=new uMenuItemInput(&input_menu,
                                      A,
                                      ePlayer+1);

    }

    input_menu.ReverseItems();
    input_menu.Enter();

    for(int b=a-1;b>=0;b--)
        delete input[b];
    delete[] input;
}

void su_InputConfig(int ePlayer){
#if defined(AA_LIGHT_EDITION) && !defined(DEDICATED)
    uMenu menu(tOutput("binds"),false);
    menu.SetPlainBackground();
    menu.SetCenter(-.42f);
    uActionTooltip::Disable(ePlayer+1);
    std::vector<std::unique_ptr<uMenuItemInput>> rows;

    for(const auto& binding:su_ClassicBindings(ePlayer+1))
        rows.emplace_back(new uMenuItemInput(&menu,binding.action,binding.player));
    uMenuItemExit back(&menu,tOutput("back"),tOutput("return to player & controls."));
    menu.ReverseItems();
    menu.Enter();
#else

    tOutput name;
    name.SetTemplateParameter(1, ePlayer+1);
    name.SetTemplateParameter(2, uPlayerPrototype::PlayerConfig(ePlayer)->Name());
    name << "$input_for_player";

    s_InputConfigGeneric(ePlayer,s_playerActions,name);
#endif
}

void su_InputConfigCamera(int player){

    tOutput name;
    name.SetTemplateParameter(1, uPlayerPrototype::PlayerConfig(player)->Name());
    name << "$camera_controls";

    s_InputConfigGeneric(player,s_cameraActions,name);
}

void su_InputConfigGlobal(){
    s_InputConfigGeneric(-1,s_globalActions,"$input_items_global");
}


REAL mouse_sensitivity=REAL(.1);
REAL key_sensitivity=40;
static double lastTime=0;
static REAL ts=0;

static bool su_delayed = false;

#if defined(AA_LIGHT_EDITION) && !defined(DEDICATED)
namespace {
bool su_TurnTraceEnabled(const char* value) {return value && value[0]=='1' && value[1]=='\0';}
struct TurnTraceEvent {
    double time;
    int source,memory,predict;
    char direction;
    bool down,rejected,delayed,menu;
    int turns=-1,winding=0,alive=-1;
    double gameTime=0,cycleTime=0,lastTurnTime=0,turnDelay=0,sameTurnDelay=0,speed=0;
};
struct TurnTraceBuffer {
    static constexpr size_t capacity=2048;
    std::array<TurnTraceEvent,capacity> events;
    unsigned long long total=0;
    void Add(const TurnTraceEvent& event) {events[size_t(total++%capacity)]=event;}
    size_t Size() const {return total<capacity?size_t(total):capacity;}
    void Write(std::ostream& out) const {
        out<<"retrocycles turn input trace v1\n"
           <<"dispatch only; forwarded does not mean a bike completed the turn\n"
           <<"cycle snapshot is before dispatch; turns/alive -1 means no local bike\n"
           <<"retained "<<Size()<<" of "<<total<<" events; capacity "<<capacity<<"\n"
           <<"sequence realtime_seconds source edge result delayed menu turn_memory predict_objects turns winding alive game_seconds cycle_seconds last_turn_seconds turn_delay same_turn_delay speed\n";
        out.setf(std::ios::fixed,std::ios::floatfield);out.precision(6);
        for(unsigned long long i=total-Size();i<total;++i) {
            const auto& event=events[size_t(i%capacity)];
            out<<i+1<<' '<<event.time<<' '<<(event.direction=='L'?"left":"right")<<event.source
               <<' '<<(event.down?"down":"up")<<' '<<(event.rejected?"doublebind_rejected":"forwarded")
               <<' '<<event.delayed<<' '<<event.menu<<' '<<event.memory<<' '<<event.predict
               <<' '<<event.turns<<' '<<event.winding<<' '<<event.alive<<' '<<event.gameTime<<' '<<event.cycleTime
               <<' '<<event.lastTurnTime<<' '<<event.turnDelay<<' '<<event.sameTurnDelay<<' '<<event.speed<<'\n';
        }
    }
};
int su_TurnTraceSetting(const char* name) {
    const auto& settings=tConfItemBase::GetConfItemMap();
    const auto found=settings.find(tString(name));
    if(found==settings.end())return -1;
    std::ostringstream value;found->second->WriteVal(value);
    std::istringstream input(value.str());int result=-1;input>>result;return result;
}
class TurnTraceSession {
    const bool enabled=su_TurnTraceEnabled(std::getenv("RETROCYCLES_TURN_TRACE"));
    std::unique_ptr<TurnTraceBuffer> buffer;
    std::string path;
public:
    TurnTraceSession() {
        if(enabled) {
            // Resolve the active portable/default profile before static teardown.
            path=static_cast<const char*>(tDirectories::Var().GetWritePath("turn-input.txt"));
            buffer.reset(new TurnTraceBuffer);
        }
    }
    bool Enabled() const {return enabled;}
    void Add(const TurnTraceEvent& event) {buffer->Add(event);}
    ~TurnTraceSession() {
        // No per-input disk writes or flushes. A normal exit saves the bounded
        // tail; crashes intentionally do not promise a trace file.
        if(buffer && buffer->total && !path.empty()) {std::ofstream out(path.c_str());if(out)buffer->Write(out);}
    }
};
TurnTraceSession& su_TurnTraceSession() {static TurnTraceSession session;return session;}
void su_TraceTurn(int symbol,REAL amount,bool rejected,bool delayed) {
    auto& session=su_TurnTraceSession();
    if(!session.Enabled())return;
    uBind* binding=keymap[symbol];
    if(!binding || !binding->act)return;
    const std::string action=static_cast<const char*>(binding->act->internalName);
    if(action!="CYCLE_TURN_LEFT" && action!="CYCLE_TURN_RIGHT")return;
    const double time=tRealSysTimeFloat();
    int source=0;
    for(int i=0;i<=symbol;++i)if(keymap[i]==binding)++source;
    TurnTraceEvent event={time,source,su_TurnTraceSetting("CYCLE_TURN_MEMORY"),su_TurnTraceSetting("PREDICT_OBJECTS"),
        action=="CYCLE_TURN_LEFT"?'L':'R',amount>0,rejected,delayed,uMenu::MenuActive()};
    for(int player=1;player<=uMAX_PLAYERS;++player)if(binding->CheckPlayer(player)) {
        sg_ClassicTurnTraceState(player,event.turns,event.winding,event.alive,event.gameTime,event.cycleTime,
            event.lastTurnTime,event.turnDelay,event.sameTurnDelay,event.speed);
        break;
    }
    session.Add(event);
}
}
// Called from the opening menu, before riding, to keep trace allocation and
// profile-directory creation off the first driving input.
void su_InitializeTurnTrace() {su_TurnTraceSession();}
#endif

void su_HandleDelayedEvents ()
{
    // nothing to do
    if ( !su_delayed )
    {
        return;
    }

    su_delayed = false;

    for ( int i = SDLK_NEWLAST - 1; i>=0; --i )
    {
        if ( keymap[i] )
        {
            keymap[i]->HanldeDelayed();
        }
    }
}

bool su_HandleEvent(SDL_Event &e, bool delayed ){
#ifndef DEDICATED
    int sym=-1;
    REAL pm=0;

    if ( su_delayed && !delayed )
    {
        su_HandleDelayedEvents();
    }

    su_delayed = delayed;

    // there is nearly allways a mouse motion tEvent:
    int xrel=e.motion.xrel;
    int yrel=-e.motion.yrel;


    switch (e.type){
    case SDL_MOUSEMOTION:
        if ( !su_mouseGrab ||
                e.motion.x!=sr_screenWidth/2 || e.motion.x!=sr_screenHeight/2)
        {
            if (keymap[SDLK_MOUSE_X_PLUS])
                keymap[SDLK_MOUSE_X_PLUS]->Activate(xrel*mouse_sensitivity, delayed );

            if (keymap[SDLK_MOUSE_X_MINUS])
                keymap[SDLK_MOUSE_X_MINUS]->Activate(-xrel*mouse_sensitivity, delayed );

            if (keymap[SDLK_MOUSE_Y_PLUS])
                keymap[SDLK_MOUSE_Y_PLUS]->Activate(yrel*mouse_sensitivity, delayed );

            if (keymap[SDLK_MOUSE_Y_MINUS])
                keymap[SDLK_MOUSE_Y_MINUS]->Activate(-yrel*mouse_sensitivity, delayed );
        }


        return true; // no fuss: allways pretend to have handled this.
        break;

    case SDL_MOUSEBUTTONDOWN:
    case SDL_MOUSEBUTTONUP:{
            int button=e.button.button;
            if (button<=MOUSE_BUTTONS){
                sym=SDLK_MOUSE_BUTTON_1+button-1;
            }
        }
        if (e.type==SDL_MOUSEBUTTONDOWN)
            pm=1;
        else
            pm=-1;
        break;

    case SDL_KEYDOWN:
        sym=e.key.keysym.sym;
        pm=1;
        break;

    case SDL_KEYUP:
        sym=e.key.keysym.sym;
        pm=-1;
        break;

    default:
        break;
    }
    if (sym>=0 && keymap[sym]){
        REAL realpm=pm;
        if (keymap[sym]->act->type==uAction::uINPUT_ANALOG)
            pm*=ts*key_sensitivity;
        pressed[sym]=(realpm>0);
        const bool doublebind=pm>0 && keymap[sym]->IsDoubleBind(sym);
#if defined(AA_LIGHT_EDITION) && !defined(DEDICATED)
        su_TraceTurn(sym,realpm,doublebind,delayed);
#endif
        if (doublebind)
            return true;
        return (keymap[sym]->Activate(pm, delayed ));

    }
    else
#endif  
        return false;
}

void su_InputSync(){
    double time=tSysTimeFloat();
    ts=REAL(time-lastTime);

    //static REAL tsSmooth=0;
    //tsSmooth+=REAL(ts*.1);
    //tsSmooth/=REAL(1.1);
    lastTime=time;

    for(int sym=SDLK_NEWLAST-1;sym>=0;sym--)
        if (pressed[sym] && keymap[sym] &&
                keymap[sym]->act->type==uAction::uINPUT_ANALOG)
            keymap[sym]->Activate(ts*key_sensitivity, su_delayed );
}

void su_ClearKeys()
{
    for(int sym=SDLK_NEWLAST-1;sym>=0;sym--)
    {
        if (pressed[sym] && keymap[sym] )
            keymap[sym]->Activate(-1, su_delayed );
        pressed[sym] = false;
    }
}

#if defined(AA_TEST_DRIVER) && defined(AA_LIGHT_EDITION) && !defined(DEDICATED)
// Exercise the shipped dispatcher and SDL event queue without steering a bike.
// Multiple keys share a binding, just as uBindPlayer::NewBind does in gameplay.
void aaTestClassicTurnInput17()
{
    const auto check=[](bool ok,const char* issue) {
        if(!ok) {std::fprintf(stderr,"Turn input probe: %s\n",issue);std::abort();}
    };
    class Probe : public uBind {
        std::string& received;
        char direction;
        bool Delayable() override {return true;}
        bool DoActivate(REAL amount) override {
            if(amount>.5f) received+=direction;
            return true;
        }
    public:
        Probe(uAction* action,std::string& output,char turn):uBind(action),received(output),direction(turn){}
        bool CheckPlayer(int player) override {return player==1;}
    };
    const SDLKey symbols[]={SDLK_RIGHT,SDLK_LEFT,SDLK_UP,SDLK_z,SDLK_x};
    tJUST_CONTROLLED_PTR<uBind> previous[5];
    bool previousPressed[5];
    for(int i=0;i<5;++i) {previous[i]=keymap[symbols[i]];previousPressed[i]=pressed[symbols[i]];}
    const bool previousDelayed=su_delayed;
    const REAL previousDoublebind=su_doubleBindTimeout;
    su_delayed=false;
    su_doubleBindTimeout=-10;
    std::string received;
    tJUST_CONTROLLED_PTR<uBind> left=new Probe(uAction::Find("CYCLE_TURN_LEFT"),received,'L');
    tJUST_CONTROLLED_PTR<uBind> right=new Probe(uAction::Find("CYCLE_TURN_RIGHT"),received,'R');
    check(left->act && right->act,"turn actions missing");
    keymap[SDLK_LEFT]=left;keymap[SDLK_UP]=left;keymap[SDLK_z]=left;
    keymap[SDLK_RIGHT]=right;keymap[SDLK_x]=right;
    std::ofstream report("turn-input-checks.txt");
    const auto event=[](SDLKey symbol,bool down,bool unicode) {
        SDL_Event input={};
        input.type=down?SDL_KEYDOWN:SDL_KEYUP;
        input.key.state=down?SDL_PRESSED:SDL_RELEASED;
        input.key.keysym.sym=symbol;
        input.key.keysym.scancode=Uint8(symbol);
        input.key.keysym.unicode=unicode && down && symbol<=SDLK_z?Uint16(symbol):0;
        return input;
    };
    const auto drain=[&](bool dispatch) {
        uInputProcessGuard guard;
        for(int i=0;i<4096;++i) {
            SDL_Event input={};REAL time=0;
            bool present=su_GetSDLInput(input,time);
            if(present) {if(dispatch)su_HandleEvent(input,false);}
            // A filtered event returns false with its type still populated.
            // Continue with the next batch, as the next gameplay frame does.
            else if(input.type==0)return;
        }
        check(false,"event queue did not drain");
    };
    drain(false);
    const auto replay=[&](const char* label,bool queued,bool unicode,bool letterRight,const char* expected) {
        const SDLKey rightKey=letterRight?SDLK_x:SDLK_RIGHT;
        const SDLKey sequence[]={rightKey,SDLK_LEFT,SDLK_UP,SDLK_z,rightKey,SDLK_LEFT,SDLK_UP,rightKey};
        received.clear();
        for(SDLKey symbol:sequence) {
            for(bool down:{true,false}) {
                SDL_Event input=event(symbol,down,unicode);
                if(queued)check(SDL_PushEvent(&input)==0,"could not enqueue key");
                else check(su_HandleEvent(input,false),"bound key was not handled");
            }
        }
        if(queued)drain(true);
        report<<label<<": "<<received<<"\n";report.flush();
        check(received==expected,label);
    };
    replay("direct dispatcher, triple-bound left",false,true,false,"RLLLRLLR");
    replay("SDL queue, triple-bound left",true,true,false,"RLLLRLLR");
    replay("SDL queue, letter right",true,true,true,"RLLLRLLR");
    // Document the stock filter boundary separately: SDL must supply Unicode
    // for printable keys. These cases intentionally reproduce discarded input.
    replay("stock filter, zero-Unicode z discarded",true,false,false,"RLLRLLR");
    replay("stock filter, zero-Unicode x and z discarded",true,false,true,"LLLL");
    left=new Probe(uAction::Find("CYCLE_TURN_LEFT"),received,'L');
    keymap[SDLK_LEFT]=left;keymap[SDLK_UP]=left;keymap[SDLK_z]=left;
    received.clear();su_doubleBindTimeout=-10;
    for(SDLKey symbol:{SDLK_LEFT,SDLK_UP}) {
        // A fresh bind's last timestamp is -1; start with detection disabled
        // so the artificial 60-second window cannot reject the first press.
        if(symbol==SDLK_UP)su_doubleBindTimeout=60;
        for(bool down:{true,false}) {
            SDL_Event input=event(symbol,down,true);
            check(su_HandleEvent(input,false),"doublebind probe was not handled");
        }
    }
    check(received=="L","stock configured doublebind rejection");
    report<<"PASS: configured doublebind rejection suppresses only the second distinct left key.\n";
    for(int i=0;i<5;++i) {keymap[symbols[i]]=previous[i];pressed[symbols[i]]=previousPressed[i];}
    su_delayed=previousDelayed;
    su_doubleBindTimeout=previousDoublebind;
    check(!su_TurnTraceEnabled(nullptr) && !su_TurnTraceEnabled("") && !su_TurnTraceEnabled("0") &&
        !su_TurnTraceEnabled("true") && !su_TurnTraceEnabled("10") && su_TurnTraceEnabled("1"),"diagnostic environment switch");
    TurnTraceBuffer bounded;
    for(size_t i=0;i<TurnTraceBuffer::capacity+7;++i)
        bounded.Add({double(i),1,3,1,'L',true,false,false,false});
    check(bounded.Size()==2048 && bounded.total==2055,"diagnostic ring capacity");
    std::ostringstream saved;bounded.Write(saved);
    check(saved.str().find("retained 2048 of 2055 events")!=std::string::npos &&
        saved.str().find("\n8 7.000000 left1 down forwarded")!=std::string::npos &&
        saved.str().find("\n2055 2054.000000 left1 down forwarded")!=std::string::npos,"diagnostic chronological ring tail");
    check(su_TurnTraceSession().Enabled()==su_TurnTraceEnabled(std::getenv("RETROCYCLES_TURN_TRACE")),"diagnostic enabled at launch");
    report<<"PASS: opt-in environment switch; bounded 2048-event trace keeps chronological tail; active="
          <<su_TurnTraceSession().Enabled()<<" (saved to active profile var/turn-input.txt at normal exit).\n";
    report<<"PASS: direct and queued valid events preserve R LLL R LL R; zero-Unicode filtering recorded separately.\n";
}
#endif

// *****************
// Player binds
// *****************

static char const * Player_keyword="PLAYER_BIND";

uBindPlayer::uBindPlayer(uAction *a,int p):uBind(a),ePlayer(p){}

uBindPlayer::~uBindPlayer(){}

uBindPlayer * uBindPlayer::NewBind(std::istream &s)
{
    // read action
    std::string actionName;
    s >> actionName;
    uAction * act = uAction::Find( actionName.c_str() );

    // read player ID
    int player;
    s >> player;

    // delegate
    return NewBind( act, player );
}

uBindPlayer * uBindPlayer::NewBind( uAction * action, int player )
{
    // see if the bind has an alias
    for ( int i = SDLK_NEWLAST-1; i >= 0; --i )
    {
        // compare action
        uBind * old = keymap[i];
        if ( old && old->act == action )
        {
            uBindPlayer * oldPlayer = dynamic_cast< uBindPlayer * >( old );
            if ( oldPlayer && oldPlayer->ePlayer == player )
                return oldPlayer;
        }
    }

    // no alias found, return new bind
    return tNEW(uBindPlayer)( action, player );
}

bool uBindPlayer::IsKeyWord(const char *n){
    return !strcmp(n,Player_keyword);
}

bool uBindPlayer::CheckPlayer(int p){
    return p==ePlayer;
}

void uBindPlayer::Write(std::ostream &s){
    s << Player_keyword << '\t';
    uBind::Write(s);
    s << ePlayer;
}

bool uBindPlayer::Delayable()
{
    return ( ePlayer!=0 );
}

bool uBindPlayer::DoActivate(REAL x){
    bool ret = false;
    if (ePlayer==0)
        ret = GlobalAct(act,x);
    else
        ret = uPlayerPrototype::PlayerConfig(ePlayer-1)->Act(act,x);

    if( ret && act && act->GetTooltip() && x > 0 )
    {
        act->GetTooltip()->Count(ePlayer);
    }
    
    return ret;
}


// *****************
// Global actions
// *****************

static uActionGlobalFunc *uActionGlobal_anchor=NULL;

uActionGlobalFunc::uActionGlobalFunc(uActionGlobal *a, ACTION_FUNC *f,
                                     bool rebind )
        :tListItem<uActionGlobalFunc>(uActionGlobal_anchor), func (f), act(a),
rebindable(rebind){}

bool uActionGlobalFunc::IsBreakingGlobalBind(uAction *act){
    for(uActionGlobalFunc *run = uActionGlobal_anchor; run ; run = run->Next())
        if (run->act == act && !run->rebindable)
            return true;

    return false;
}

bool uActionGlobalFunc::GlobalAct(uAction *act, REAL x){
    for(uActionGlobalFunc *run = uActionGlobal_anchor; run ; run = run->Next())
        if (run->act == act && run->func(x))
            return true;

    return false;
}

static uActionGlobal mess_up("MESS_UP",1);

static uActionGlobal mess_down("MESS_DOWN",2);

static uActionGlobal mess_end("MESS_END",3);

static bool messup_func(REAL x){
    if (x>0){
        sr_con.Scroll(-1);
    }
    return true;
}

static bool messdown_func(REAL x){
    if (x>0){
        sr_con.Scroll(1);
    }
    return true;
}

static bool messend_func(REAL x){
    if (x>0){
        sr_con.End(2);
    }
    return true;
}

static uActionGlobalFunc mu(&mess_up,&messup_func);
static uActionGlobalFunc md(&mess_down,&messdown_func);
static uActionGlobalFunc me(&mess_end,&messend_func);

// ********
// tooltips
// ********

uActionTooltip::uActionTooltip( uAction & action, int numHelp, VETOFUNC * veto )
: tConfItemBase(action.internalName + "_TOOLTIP"), action_( action ), veto_(veto)
{
    help_ = tString("$input_") + action.internalName + "_tooltip";
    tToLower( help_ );

    // initialize array holding the number of help attempts to give left
    for( int i = uMAX_PLAYERS; i >= 0; --i )
    {
        activationsLeft_[i] = 0; // numHelp;
    }

    action.tooltip_ = this;
}

uActionTooltip::~uActionTooltip()
{
    if( action_.tooltip_ == this )
        action_.tooltip_ = NULL;
        
}

bool uActionTooltip::Help( int player )
{
    if(player < 0 || player > uMAX_PLAYERS)
        return false;

    // find most needed tooltip
    uActionTooltip * mostWanted{};

    // keys bound to the action of the tooltip that needs help
    tString maps;
    tString last;

    // run through binds
    for( int i = SDLK_NEWLAST - 1; i >= 0; --i )
    {
        uBind * bind = keymap[i];
        if( !bind ||!bind->CheckPlayer(player) )
            continue;
        uAction * action = bind->act;
        if( !action )
            continue;
        uActionTooltip * tooltip = action->GetTooltip();
        if( !tooltip || ( tooltip->veto_ && (*tooltip->veto_)(player) ) )
        {
            continue;
        }
        
        int activationsLeft = tooltip->activationsLeft_[player];
        if( activationsLeft > 0 && 
            ( !mostWanted || mostWanted->activationsLeft_[player] < activationsLeft ) )
        {
            mostWanted = tooltip;
            maps = "";
            last = "";
        }

        // build up key list
        if( mostWanted == tooltip )
        {
            if ( maps.Len() > 1 )
            {
                maps << ", ";
            }
            if ( last.Len() > 1 )
            {
                maps << last;
            }
            last = tString("<") + keyname(i) + ">";
        }
    }

    if( mostWanted )
    {
        // notice repeats, hint at how to silence them
        {
            static uActionTooltip * lastMostWanted{};
            static int identicalTooltipCount{};

            if(mostWanted == lastMostWanted)
            {
                identicalTooltipCount++;
                if(identicalTooltipCount >= 3)
                {
                    identicalTooltipCount-=2;
                    con.CenterDisplay(tString(tOutput("$tooltip_how_to_get_rid_of")));
                    return true;
                }
            }
            else
            {
                identicalTooltipCount = 0;
            }

            lastMostWanted = mostWanted;
        }


        if( last.Len() > 1 )
        {
            if( maps.Len() > 1 )
                maps << " " << tOutput("$input_or") << " " << last;
            else
                maps = last;
        }

        con.CenterDisplay(tString(tOutput(mostWanted->help_, maps)));

        return true;
    }

    return false;
}

void uActionTooltip::Disable(int player)
{
    if(player < 0 || player > uMAX_PLAYERS)
        return;

    // run through binds
    for( int i = SDLK_NEWLAST - 1; i >= 0; --i )
    {
        uBind * bind = keymap[i];
        if( !bind ||!bind->CheckPlayer(player) )
            continue;
        uAction * action = bind->act;
        if( !action )
            continue;
        uActionTooltip * tooltip = action->GetTooltip();
        if( !tooltip )
        {
            continue;
        }

        tooltip->activationsLeft_[player] = 0;
    }
}

void uActionTooltip::Count( int player )
{
    if ( activationsLeft_[player] > 0 )
    {
        activationsLeft_[player]--;
        Help(player);
    }
}

void uActionTooltip::WriteVal(std::ostream & s )
{
    for( int i = 0; i <= uMAX_PLAYERS; ++i )
    {
        s << activationsLeft_[i] << " ";
    }
}

void uActionTooltip::ReadVal(std::istream & s )
{
    for( int i = 0; i <= uMAX_PLAYERS; ++i )
    {
        s >> activationsLeft_[i];
    }
}
