// retrocycles presentation layer. GPL-2.0-or-later.
#if defined(AA_LIGHT_EDITION) && !defined(DEDICATED)
#include "gLightHUD.h"
#include "rClassicAudio.h"
#include "gCycle.h"
#include "ePlayer.h"
#include "eTeam.h"
#include "nNetwork.h"
#include "rLightTheme.h"
#include "tDirectories.h"
#include "tSysTime.h"
#include "uMenu.h"
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <deque>
#include <fstream>
#include <map>
#include <string>
#include <vector>
#ifdef AA_TEST_DRIVER
#include "tConfiguration.h"
#include "tConsole.h"
#include <sstream>
#endif
#define KILL_TRACE(x) do {if(std::getenv("RETROCYCLES_KILL_DIAGNOSTICS")) {std::ofstream trace; if(tDirectories::Var().Open(trace,"kill-diagnostics.txt",std::ios::app)) trace<<tRealSysTimeFloat()<<" "<<x<<std::endl;}} while(0)

namespace {
#ifdef AA_TEST_DRIVER
bool scoreboardProbe=false;
struct ScoreTextProbe {std::string value;float x,y;tColor color;};
std::vector<ScoreTextProbe> scoreboardText;
#endif
lightstats::Ledger ledger;
lightstats::NoticeQueue notices;
bool session=false,recording=false;
std::string consolePartial;
bool consoleOverflow=false;
struct Feed {
    unsigned long life; double when; std::string actor,victim;
    float r,g,b; bool known=false,suicide=false,teamkill=false;
    double confirmedAt=-1e9;
};
struct Message {double when;std::string text;};
struct Recent {unsigned long life=0;double when=0;};
std::deque<Feed> feed;
std::deque<Message> messages;
std::map<lightstats::Id,Recent> recent;
// std::exit can skip the game-session guard. Disable callbacks before any of
// these containers is destroyed, including callbacks from other static owners.
struct StopHudObservers {
    ~StopHudObservers() { session=false; recording=false; }
} stopHudObservers;
lightstats::Id id(const void* p) {return reinterpret_cast<lightstats::Id>(p);}
std::string plain(const tString& s) {return std::string(tColoredString::RemoveColors(s));}
std::string name(ePlayerNetID* p) {return p?plain(p->GetName()):std::string();}
ePlayerNetID* player(lightstats::Id key) {
    for(int i=0;i<se_PlayerNetIDs.Len();++i) if(id(se_PlayerNetIDs(i))==key) return se_PlayerNetIDs(i);
    return 0;
}
void elimination(unsigned long life,ePlayerNetID* victim,ePlayerNetID* killer,bool teamkill) {
    if(!life || !victim) return;
    bool fresh=ledger.death(life);
    double now=tRealSysTimeFloat();
    if(fresh) {
        sr_ClassicDeathSound();
        recent[id(victim)]={life,now};
        const float r=victim->r/15.f,g=victim->g/15.f,b=victim->b/15.f;
        feed.push_front({life,now,"",name(victim),r,g,b});
        while(feed.size()>5) feed.pop_back();
    }
    if(killer) {
        bool localKill=false;
        bool credited=ledger.credit(life,id(killer),teamkill);
        KILL_TRACE("credit life="<<life<<" killer="<<name(killer)<<" accepted="<<credited<<" kills="<<ledger.get(id(killer)).kills<<" local="<<(ePlayer::PlayerConfig(0)?name(ePlayer::PlayerConfig(0)->netPlayer):"null"));
        if(credited) {
            for(int i=0;i<MAX_PLAYERS;++i) {
                auto local=ePlayer::PlayerConfig(i);
                if(local && local->netPlayer==killer && victim!=killer && !teamkill) {
                    localKill=true;
                    break;
                }
            }
        }
        for(auto& row:feed) if(row.life==life && !row.known) {
            row.actor=name(killer);row.known=true;row.suicide=killer==victim;row.teamkill=teamkill;
            if(localKill) row.confirmedAt=now;
            break;
        }
    }
}
std::string clipped(const std::string& s,float h,float width) {
    std::string value=s;
    if(sr_LightTextWidth(value.c_str(),h)<=width) return value;
    while(!value.empty() && sr_LightTextWidth((value+"...").c_str(),h)>width) value.pop_back();
    return value+"...";
}
float text(float x,float y,float h,const std::string& s,float width=10,float alpha=1,bool muted=false,const tColor* color=nullptr) {
    auto value=clipped(s,h,width);
    rTextField::SetDefaultColor(color?*color:muted?tColor(.67f,.73f,.81f,alpha):tColor(.92f,.95f,.98f,alpha));
    rTextField::SetBlendColor(tColor(1,1,1,1));
#ifdef AA_TEST_DRIVER
    if(scoreboardProbe) scoreboardText.push_back({s,x,y,rTextField::GetDefaultColor()});
#endif
    DisplayText(x,y,h*.5f*rTextField::AspectWidthMultiplier(),h,value.c_str(),-1);
    RenderEnd(true);return sr_LightTextWidth(value.c_str(),h);
}
std::string number(int value) {return std::to_string(value);}
void icon(float x,float y,float h,int kind,float alpha) {
    GLint viewport[4];glGetIntegerv(GL_VIEWPORT,viewport);
    float a=float(viewport[3])/std::max(1,viewport[2]);
    glDisable(GL_TEXTURE_2D);glColor4f(.63f,.71f,.80f,alpha);
    // Filled, pixel-scaled strokes avoid driver-dependent aliased GL lines.
    auto segment=[&](float x1,float y1,float x2,float y2) {
        float dx=x2-x1,dy=y2-y1,n=std::sqrt(dx*dx+dy*dy),r=.075f;
        if(n==0) return;float nx=-dy/n*r,ny=dx/n*r;
        BeginQuads();
        glVertex2f(x+(x1+nx)*h*a,y+(y1+ny)*h);glVertex2f(x+(x2+nx)*h*a,y+(y2+ny)*h);
        glVertex2f(x+(x2-nx)*h*a,y+(y2-ny)*h);glVertex2f(x+(x1-nx)*h*a,y+(y1-ny)*h);RenderEnd(true);
    };
    if(kind==0) { // two clean turn segments meeting at an impact cut
        segment(-.7f,-.4f,-.05f,-.4f);segment(-.05f,-.4f,-.05f,.45f);
        segment(.23f,.45f,.75f,.45f);segment(.23f,-.6f,.68f,-.08f);
    } else { // interrupted diamond: an unattributed crash or suicide
        segment(-.7f,0,-.12f,.58f);segment(.12f,.58f,.7f,0);
        segment(.7f,0,.12f,-.58f);segment(-.12f,-.58f,-.7f,0);
        if(kind==2) {segment(-.22f,-.22f,.22f,.22f);segment(-.22f,.22f,.22f,-.22f);}
    }
}
}
void sg_LightSession(bool active) {
    if(!active && !session) return;
    sr_ClassicStopDeathSounds();
    session=active;recording=false;
    consolePartial.clear();consoleOverflow=false;
    KILL_TRACE("hud session="<<active);
    ledger=lightstats::Ledger();notices=lightstats::NoticeQueue();feed.clear();messages.clear();recent.clear();
}
bool sg_LightSessionActive() {return session;}
void sg_LightMatchReset() {
    if(!session) return;
    KILL_TRACE("match reset");
    sr_ClassicStopDeathSounds();
    ledger.resetMatch();notices=lightstats::NoticeQueue();
    feed.clear();
}
void sg_LightRecording(bool active) {recording=active && session;}
void sg_LightLifeCreated(gCycle* cycle) {
    if(!session || !cycle) return;
    auto life=ledger.begin(id(cycle),id(cycle->Player()));
    KILL_TRACE("created life="<<life<<" player="<<name(cycle->Player()));
}
void sg_LightLifeEnded(gCycle* cycle) {
    if(!session || !cycle) return;
    notices.retire(ledger.find(id(cycle)));
    ledger.retire(id(cycle));
}
void sg_LightForgetPlayer(ePlayerNetID* p) {
    if(!session || !p) return;
    ledger.forget(id(p));notices.forget(id(p));recent.erase(id(p));
}
lightstats::Totals sg_LightStats(ePlayerNetID* p) {
    if(!session || !p) return {};
    return ledger.get(id(p));
}
void sg_LightDeath(gCycle* cycle,ePlayerNetID* killer,bool teamkill,const eCoord*,int) {
    if(!recording || !cycle || !cycle->Player()) return;
    KILL_TRACE("death recording="<<recording<<" victim="<<name(cycle->Player())<<" killer="<<name(killer));
    auto life=ledger.find(id(cycle));
    if(!life) life=ledger.begin(id(cycle),id(cycle->Player()));
    elimination(life,cycle->Player(),killer,teamkill);
    auto pending=notices.died(life,tRealSysTimeFloat());
    if(pending.victim==id(cycle->Player())) elimination(life,cycle->Player(),player(pending.killer),pending.teamkill);
}
#ifdef AA_TEST_DRIVER
static bool testClientConsole=false;

void aaTestConsoleKillPipeline() {
    sg_LightSession(true);
    sg_LightRecording(true);
    testClientConsole=true;
    auto local=new ePlayerNetID(0);
    auto victim=new ePlayerNetID();
    local->SetName("pipeline owner");
    victim->SetName("pipeline target");
    ePlayer::PlayerConfig(0)->netPlayer=local;

    unsigned long cycle=888000;
    auto next=[&]() {
        const auto life=ledger.begin(++cycle,id(victim));
        elimination(life,victim,nullptr,false);
    };
    auto expect=[&](int kills,int deaths,const char* scenario) {
        const auto localStats=sg_LightStats(local);
        const auto victimStats=sg_LightStats(victim);
        if(localStats.kills==kills && victimStats.deaths==deaths &&
           localStats.deaths==0 && victimStats.kills==0) return;
        std::ofstream("console-pipeline-checks.txt")<<"FAIL "<<scenario
            <<": expected "<<kills<<" kills and "<<deaths<<" deaths, got "
            <<localStats.kills<<" kills and "<<victimStats.deaths<<" deaths.\n";
        std::exit(233);
    };
    const std::string line="pipeline owner core dumped pipeline target for 30 points.\n";
    for(int i=1;i<=12;++i) {
        next();
        con << tString(line.c_str());
        expect(i,i,"repeated confirmed kills");
    }
    con << tString(line.c_str());
    expect(12,12,"duplicate notice");

    con << "unrelated console line\n";
    next();
    con << "0xff0000pipeline owner0xffffff core dumped ";
    con << "pipeline target for 30 points.\n";
    expect(13,13,"fragmented coloured notice");

    next();
    con << tString(("server preamble\n"+line+"server tail\n").c_str());
    expect(14,14,"multiple lines in one console write");

    next();
    con << tString(("pipeline target: "+line).c_str());
    expect(14,15,"spoofed player chat");

    next();
    con << "preamble\npipeline owner core ";
    con << "dumped pipeline target for 30 points.\n";
    expect(15,16,"partial line after a complete line");

    next();
    con << tString((std::string(16385,'x')+line).c_str());
    expect(15,17,"oversized console line");

    // The client retains the preferred name, including a trailing space.
    // The server's stock name filter can strip it before sending the notice.
    local->SetName("detach ");
    victim->SetName("pipeline target ");
    if(name(local)!="detach " || name(victim)!="pipeline target ") std::exit(259);
    next();
    con << "0xff0000detach0xffffff core dumped pipeline target for 30 points.\n";
    expect(16,18,"server-trimmed name");
    const char* trimmed="detach core dumped pipeline target for 30 points.\n";
    con << trimmed;
    expect(16,18,"duplicate notice after name normalization");

    auto imposters=tConfItemBase::GetConfItemMap().find(tString("ALLOW_IMPOSTERS"))->second;
    std::ostringstream oldImposters;
    imposters->WriteVal(oldImposters);
    std::istringstream allowImposters("1");
    imposters->ReadVal(allowImposters);
    auto ambiguous=new ePlayerNetID();
    ambiguous->SetName("detach");
    if(name(ambiguous)!="detach" || name(local)!="detach ") std::exit(263);
    next();
    con << trimmed;
    expect(16,19,"ambiguous normalized names");
    if(sg_LightStats(ambiguous).kills) std::exit(262);
    ambiguous->SetName("other rider");
    std::istringstream restoreImposters(oldImposters.str());
    imposters->ReadVal(restoreImposters);

    con << "Remise a zero des scores...\n";
    expect(0,0,"translated match reset");
    if(!feed.empty()) std::exit(228);
    con << trimmed;
    expect(0,0,"delayed notice from the previous match");
    next();
    con << trimmed;
    expect(1,1,"first kill after resetting the match");

    testClientConsole=false;
    sg_LightSession(false);
    // Object and console cleanup can continue after the last match has ended.
    sg_LightRecording(true);
    sg_LightLifeCreated(nullptr);
    sg_LightLifeEnded(nullptr);
    sg_LightDeath(nullptr,local);
    sg_LightForgetPlayer(victim);
    sg_LightMatchReset();
    con << trimmed;
    if(recording || sg_LightSessionActive()) std::exit(264);
    expect(0,0,"inactive HUD callbacks");
    std::ofstream("console-pipeline-checks.txt")
        <<"PASS: repeated kills, duplicate notices, fragmented and multiline output, "
        <<"spoofed chat, oversized output, trailing-space names, ambiguous names, "
        <<"match resets, and inactive HUD callbacks through the native console pipeline.\n";
}
#endif
static void observeConsoleLine(const tString& raw,bool client) {
    if(!session) return;
    std::string line=plain(raw);
    while(!line.empty() && (line.back()=='\n' || line.back()=='\r')) line.pop_back();
    if(line.empty()) return;
    if(client) {
        std::string reset=plain(tString(tOutput("$gamestate_resetnow_console")));
        while(!reset.empty() && (reset.back()=='\n' || reset.back()=='\r')) reset.pop_back();
        if(lightstats::matchResetNotice(line) || (!reset.empty() && line==reset)) {sg_LightMatchReset();return;}
    }
    std::vector<lightstats::Name> names;
    for(int i=0;i<se_PlayerNetIDs.Len();++i) names.push_back({id(se_PlayerNetIDs(i)),name(se_PlayerNetIDs(i))});
    const auto notice=lightstats::parse(line,names);
    if(notice.victim || line.find("core dumped")!=std::string::npos || line.find("committed suicide")!=std::string::npos) {
        KILL_TRACE("notice client="<<client<<" recording="<<recording<<" parsed="<<notice.victim<<" ["<<line<<"]");
        if(!notice.victim) for(const auto& n:names) {KILL_TRACE("known player="<<n.id<<" ["<<n.text<<"]");}
    }
    if(notice.victim) {
        if(client && recording) {
            auto victim=player(notice.victim);auto killer=player(notice.killer);
            if(victim) {
                unsigned long current=victim->Object()?ledger.find(id(dynamic_cast<gCycle*>(victim->Object()))):0;
                auto found=recent.find(notice.victim);
                unsigned long previous=found==recent.end()?0:found->second.life;
                double now=tRealSysTimeFloat(),age=found==recent.end()?1e9:now-found->second.when;
                unsigned long candidate=current?current:age<2.?previous:0;
                auto attribution=notices.announced(notice,current,previous,age,now,ledger.dead(candidate));
                KILL_TRACE("attribution current="<<current<<" recent="<<previous<<" age="<<age<<" dead="<<ledger.dead(candidate)<<" matched="<<attribution.life);
                if(attribution.life) elimination(attribution.life,victim,killer,notice.teamkill);
            }
        }
        return; // Original line remains available in the full console archive.
    }
    // Keep player conversations and useful match notices; omit the engine log.
    bool chat=false;
    for(const auto& n:names) if(line.compare(0,n.text.size()+1,n.text+":")==0) chat=true;
    bool useful=chat || line.find(" awarded ")!=std::string::npos || line.find("wins the")!=std::string::npos ||
        line.find("entered the game")!=std::string::npos || line.find("left the game")!=std::string::npos;
    if(useful) {messages.push_front({tRealSysTimeFloat(),line});while(messages.size()>3) messages.pop_back();}
}
void sg_LightConsoleLine(const tString& raw) {
    bool client=sn_GetNetState()==nCLIENT;
#ifdef AA_TEST_DRIVER
    client=client || testClientConsole;
#endif
    observeConsoleLine(raw,client);
}
void sg_LightConsoleOutput(const tString& raw) {
    if(!session) return;
    std::vector<std::string> complete;
    for(const char* c=raw;*c;++c) {
        if(*c=='\n') {
            if(!consoleOverflow) complete.push_back(consolePartial);
            consolePartial.clear();consoleOverflow=false;
        } else if(!consoleOverflow) {
            if(consolePartial.size()==16384) {consolePartial.clear();consoleOverflow=true;}
            else consolePartial+=*c;
        }
    }
    // Console output can include multiple lines and a trailing partial line.
    // Detach complete lines before callbacks, which can themselves print.
    for(const auto& line:complete) sg_LightConsoleLine(tString(line.c_str()));
}
void sg_LightFeed() {
    extern bool se_LightScoresShown();
    if(!session || uMenu::MenuActive() || se_LightScoresShown()) return;
    glPushAttrib(GL_ENABLE_BIT|GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);
    glDisable(GL_DEPTH_TEST);glEnable(GL_BLEND);glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
    const float scale=1.f;
    float y=-.50f;double now=tRealSysTimeFloat();
    GLint vp[4];glGetIntegerv(GL_VIEWPORT,vp);float a=float(vp[3])/std::max(1,vp[2]);
    for(const auto& row:feed) {
        double age=now-row.when;if(age>8) continue;
        float alpha=std::min(1.,8-age),h=.034f*scale;
        const float pulse=std::max(0.,1.-(now-row.confirmedAt)/.85);
        if(pulse>0) aaLightRect(-.956f,y-.019f,-.32f,y+.035f,
            .16f,.23f,.32f,pulse*.72f);
        aaLightRect(-.949f,y-.012f,-.943f+.012f*pulse,y+.012f,row.r,row.g,row.b,alpha);
        float x=-.926f;
        if(row.known && !row.suicide) {
            x+=text(x,y,h,row.actor,.25f*scale,alpha)+.032f*a*scale;
            icon(x+.018f*a,y,.018f*scale*(1+.7f*pulse),row.teamkill?2:0,alpha);x+=.065f*a;
            text(x,y,h,row.victim,.25f*scale,alpha);
        } else {
            icon(x+.016f*a,y,.018f*scale,1,alpha);x+=.053f*a;
            x+=text(x,y,h,row.victim,.25f*scale,alpha)+.024f*a*scale;
            text(x,y,.027f*scale,"out",.1f,alpha,true);
        }
        y-=.054f*scale;
    }
    glPopAttrib();
}
void sg_LightScoreboard() {
    if(!session || (uMenu::MenuActive()
#ifdef AA_TEST_DRIVER
        && !scoreboardProbe
#endif
    )) return;
    glPushAttrib(GL_ENABLE_BIT|GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);
    glDisable(GL_DEPTH_TEST);glEnable(GL_BLEND);glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
    std::vector<ePlayerNetID*> players;
    for(int i=0;i<se_PlayerNetIDs.Len();++i) players.push_back(se_PlayerNetIDs(i));
    std::stable_sort(players.begin(),players.end(),[](ePlayerNetID* a,ePlayerNetID* b){return a->Score()>b->Score();});
    ePlayerNetID* me=0;if(ePlayer::PlayerConfig(0)) me=ePlayer::PlayerConfig(0)->netPlayer;
    size_t total=players.size();
    if(players.size()>20) {
        bool include=me && std::find(players.begin(),players.begin()+20,me)==players.begin()+20;
        players.resize(20);if(include) players.back()=me;
    }
    // Sort a presentation-only copy: never reorder the engine's team list.
    std::vector<eTeam*> teams;
    for(int i=0;i<eTeam::teams.Len();++i) teams.push_back(eTeam::teams(i));
    std::stable_sort(teams.begin(),teams.end(),[](eTeam* a,eTeam* b){return a->Score()>b->Score();});
    const bool teamGame=!teams.empty();
    const float a=rTextField::AspectWidthMultiplier(),l=-.84f*a,r=.86f*a;
    const float rowHeight=std::min(.064f,1.08f/std::max(1,int(players.size())));
    const float teamHeight=std::min(.078f,1.08f/std::max(1,int(teams.size())));
    const float top=.76f,first=.46f;
    const float bottom=first-std::max(rowHeight*players.size(),teamHeight*teams.size())-.10f;
    aaLightRect(l-.05f*a,bottom-.02f,r+.04f*a,top+.07f,.012f,.018f,.032f,.90f);
    text(l,top,.060f,"scoreboard");
    text(l,top-.067f,.027f,"this match",1.5f*a,1,true);
    if(teamGame) {
        text(l,.55f,.028f,"teams",.25f*a,1,true);
        text(-.48f*a,.55f,.028f,"score",.10f*a,1,true);
        aaLightRect(-.385f*a,bottom+.10f,-.384f*a,.58f,.33f,.40f,.49f,.25f);
        float y=first;
        const float height=std::min(.035f,teamHeight*.65f);
        for(auto team:teams) {
            const tColor color(team->R()/15.f,team->G()/15.f,team->B()/15.f);
            aaLightRect(l-.012f*a,y-.012f,l-.006f*a,y+.012f,color.r_,color.g_,color.b_);
            text(l,y,height,plain(team->Name()),.32f*a,1,false,&color);
            auto score=number(team->Score());
            float width=sr_LightTextWidth(score.c_str(),height);
            text(-.415f*a-width,y,height,score,.13f*a,1,false,&color);
            y-=teamHeight;
        }
    }
    const float teamCols[]={-.33f,.025f,.25f,.37f,.49f,.62f,.75f};
    const float soloCols[]={-.84f,-.30f,.04f,.19f,.34f,.51f,.69f};
    const float* cols=teamGame?teamCols:soloCols;
    const float riderLeft=cols[0]*a;
    const char* labels[]={"rider","team","kills","deaths","score","ping","state"};
    for(int i=0;i<7;++i) text(cols[i]*a,.55f,.028f,labels[i],1,1,true);
    float y=first;
    for(auto p:players) {
        if(p==me) {
            aaLightRect(riderLeft-.025f*a,y-.030f,riderLeft-.020f*a,y+.030f,.51f,.68f,.80f);
        }
        const auto team=p->CurrentTeam();
        const tColor color((team?team->R():p->r)/15.f,(team?team->G():p->g)/15.f,(team?team->B():p->b)/15.f);
        aaLightRect(riderLeft-.012f*a,y-.010f,riderLeft-.006f*a,y+.010f,color.r_,color.g_,color.b_);
        auto stats=sg_LightStats(p);
        text(riderLeft,y,.037f,name(p),(teamGame?.31f:.49f)*a,1,false,&color);
        text(cols[1]*a,y,.030f,team?plain(team->Name()):"-",(teamGame?.19f:.28f)*a,1,false,team?&color:nullptr);
        text(cols[2]*a,y,.037f,number(stats.kills));text(cols[3]*a,y,.037f,number(stats.deaths));
        text(cols[4]*a,y,.037f,number(p->Score()));
        text(cols[5]*a,y,.032f,number(int(p->ping*1000)),.11f*a,1,true);
        text(cols[6]*a,y,.029f,!p->IsActive()?"away":p->Object() && p->Object()->Alive()?"riding":"out",.11f*a,1,true);
        y-=rowHeight;
    }
    text(l,bottom+.04f,.026f,number(int(total))+" riders  /  ping in ms",1.5f*a,1,true);
    glPopAttrib();
}
#ifdef AA_TEST_DRIVER
void aaTestTeamScoreboard() {
    struct Team: eTeam {
        void configure(const char* label,int points,int red,int green,int blue) {
            name=label;score=points;r=red;g=green;b=blue;
        }
    };
    sg_LightSession(true);
    Team* teams[5];tJUST_CONTROLLED_PTR<eTeam> keepTeams[5];
    for(int i=0;i<5;++i) keepTeams[i]=teams[i]=new Team;
    const char* names[]={"olive","maGiFl","ellis","Googol","GooSeD","Toasty","Kane","reserve"};
    const int membership[]={3,2,0,0,1,2,1,4};
    const int scores[]={780,710,550,510,510,240,220,0};
    ePlayerNetID* players[8];
    for(int i=0;i<8;++i) {
        auto p=players[i]=new ePlayerNetID();p->SetName(names[i]);
        p->SetTeamForce(teams[membership[i]]);p->UpdateTeam();
        p->AddScore(scores[i],tOutput(""),tOutput(""));
        p->r=15;p->g=0;p->b=15; // deliberately different personal colour
    }
    auto setup=[&]() {
        teams[0]->configure("Team purple",1730,10,3,15);
        teams[1]->configure("Team orange",1550,15,7,0);
        teams[2]->configure("Team ugly",1760,5,10,7);
        teams[3]->configure("Team gold",2060,15,13,0);
        teams[4]->configure("Team blue",-10,2,7,15);
    };
    setup();scoreboardProbe=true;
    auto check=[&](bool ok,const char* reason) {
        if(!ok) {std::ofstream("scoreboard-checks.txt")<<"FAIL: "<<reason<<"\n";std::exit(116);}
    };
    auto draw=[&]() {scoreboardText.clear();glClearColor(0,0,0,1);glClear(GL_COLOR_BUFFER_BIT);sg_LightScoreboard();};
    auto find=[&](const std::string& label)->ScoreTextProbe {
        for(const auto& item:scoreboardText) if(item.value.compare(0,label.size(),label)==0) return item;
        check(false,("missing scoreboard row: "+label).c_str());return {};
    };
    auto sameColor=[](const tColor& c,const eTeam* t) {
        return std::fabs(c.r_-t->R()/15.f)<.001f && std::fabs(c.g_-t->G()/15.f)<.001f && std::fabs(c.b_-t->B()/15.f)<.001f;
    };
    std::vector<eTeam*> engineOrder;
    for(int i=0;i<eTeam::teams.Len();++i) engineOrder.push_back(eTeam::teams(i));
    draw();
    for(int i=0;i<eTeam::teams.Len();++i) check(engineOrder[i]==eTeam::teams(i),"scoreboard must not reorder engine teams");
    const int order[]={3,2,0,1,4};
    float previousY=2;float column=find("Team gold").x;
    for(int i:order) {
        auto item=find(plain(teams[i]->Name()));
        check(item.x==column && item.y<previousY,"teams must be a vertical list descending by points, including fifth team");
        check(sameColor(item.color,teams[i]),"team standings must use the actual team colour");previousY=item.y;
    }
    for(int i=0;i<8;++i) {
        auto item=find(names[i]);
        check(item.x>column,"player table must be to the right of team standings");
        check(sameColor(item.color,teams[membership[i]]),"player name must use current team colour, not personal colour");
    }
    const float oldGoldY=find("Team gold").y;
    teams[1]->SetScore(3000);draw();
    check(find("Team orange").y==oldGoldY,"team rank must update when score changes");
    players[0]->SetTeamForce(teams[0]);players[0]->UpdateTeam();setup();draw();
    check(sameColor(find("olive").color,teams[0]),"player colour must follow a team switch");
    teams[0]->SetScore(3000);teams[1]->SetScore(3000);draw();
    const float purpleY=find("Team purple").y,orangeY=find("Team orange").y;
    draw();check(find("Team purple").y==purpleY && find("Team orange").y==orangeY,"equal team scores must not flicker between positions");
    players[0]->SetTeamForce(nullptr);players[0]->UpdateTeam();draw();
    auto solo=find("olive").color;
    check(std::fabs(solo.r_-players[0]->r/15.f)<.001f && std::fabs(solo.g_-players[0]->g/15.f)<.001f && std::fabs(solo.b_-players[0]->b/15.f)<.001f,"teamless player colour fallback");
    players[0]->SetTeamForce(teams[3]);players[0]->UpdateTeam();setup();draw();
    check(glGetError()==GL_NO_ERROR,"OpenGL scoreboard rendering");
    scoreboardProbe=false;
    std::ofstream("scoreboard-checks.txt")<<"PASS: five teams vertically ranked by score; real team colours for standings and players; live score/team changes, stable ties, teamless fallback, engine order untouched; GL=0\n";
}
#endif

#endif
