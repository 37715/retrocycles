// detached presentation layer. GPL-2.0-or-later.
#if defined(AA_LIGHT_EDITION) && !defined(DEDICATED)
#include "gLightHUD.h"
#include "gCycle.h"
#include "tConsole.h"
#include "ePlayer.h"
#include "eTeam.h"
#include "eTimer.h"
#include "nNetwork.h"
#include "rLightTheme.h"
#include "rLightUI.h"
#include "rLightSettings.h"
#include "tSysTime.h"
#include "uMenu.h"
#include "eSound.h"
#include "rLightRenderer.h"
#include <deque>
#include <algorithm>
#include <cmath>
#include <memory>
#include <fstream>
#include "tDirectories.h"
#ifdef AA_TEST_DRIVER
#include "tConfiguration.h"
#include <sstream>
#endif
#define KILL_TRACE(x) do {if(std::getenv("DETACHED_KILL_DIAGNOSTICS")) {std::ofstream trace; if(tDirectories::Var().Open(trace,"kill-diagnostics.txt",std::ios::app)) trace<<tRealSysTimeFloat()<<" "<<x<<std::endl;}} while(0)

namespace {
struct KillSound {
    eWavData wav{"sound/hitmarker.wav"};
    std::unique_ptr<eSoundPlayer> voices[4];
    unsigned next=0;
    void play() {
        eSoundLocker lock;
        auto& voice=voices[next++%4];
        if(!voice) {voice.reset(new eSoundPlayer(wav));voice->MakeGlobal();}
        voice->Reset();
    }
    void stop() {eSoundLocker lock;for(auto& voice:voices) if(voice) voice->End();}
};
KillSound& killSound() {static KillSound sound;return sound;}
lightstats::Ledger ledger;
lightstats::NoticeQueue notices;
struct DeathSpot {float x,y,r,g,b;};
struct KillEffect {DeathSpot spot;double when;int points=0;bool traced=false,drawn=false;};
struct DeathSplash {DeathSpot spot;double when;};
std::deque<DeathSplash> deathSplashes;
std::map<unsigned long,DeathSpot> deathSpots;
std::deque<KillEffect> killEffects;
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
lightstats::Id id(const void* p) {return reinterpret_cast<lightstats::Id>(p);}
std::string plain(const tString& s) {return std::string(tColoredString::RemoveColors(s));}
std::string name(ePlayerNetID* p) {return p?plain(p->GetName()):std::string();}
ePlayerNetID* player(lightstats::Id key) {
    for(int i=0;i<se_PlayerNetIDs.Len();++i) if(id(se_PlayerNetIDs(i))==key) return se_PlayerNetIDs(i);
    return 0;
}
void elimination(unsigned long life,ePlayerNetID* victim,ePlayerNetID* killer,bool teamkill,int points=0) {
    if(!life || !victim) return;
    bool fresh=ledger.death(life);
    double now=tRealSysTimeFloat();
    if(fresh) {
        killSound().play();
        auto spot=deathSpots.find(life);
        if(spot!=deathSpots.end()) {deathSplashes.push_back({spot->second,now});while(deathSplashes.size()>64) deathSplashes.pop_front();}
        recent[id(victim)]={life,now};
        float r=victim->r/15.f,g=victim->g/15.f,b=victim->b/15.f;aaLightPastel(r,g,b);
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
                    auto spot=deathSpots.find(life);
                    if(spot!=deathSpots.end() && points>0) {
                        killEffects.push_back({spot->second,now,points});
                        KILL_TRACE("effect queued life="<<life<<" points="<<points<<" death="<<spot->second.x<<","<<spot->second.y);
                        while(killEffects.size()>32) killEffects.pop_front();
                    }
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
    std::string value=sr_LightLower(s.c_str());
    if(sr_LightTextWidth(value.c_str(),h)<=width) return value;
    while(!value.empty() && sr_LightTextWidth((value+"...").c_str(),h)>width) value.pop_back();
    return value+"...";
}
float text(float x,float y,float h,const std::string& s,float width=10,float alpha=1,bool muted=false) {
    auto value=clipped(s,h,width);
    rTextField::SetDefaultColor(muted?tColor(.37f,.43f,.49f,alpha):tColor(.135f,.145f,.165f,alpha));
    rTextField::SetBlendColor(tColor(1,1,1,1));
    DisplayText(x,y,h*.5f*rTextField::AspectWidthMultiplier(),h,value.c_str(),-1);
    RenderEnd(true);return sr_LightTextWidth(value.c_str(),h);
}
std::string number(int value) {return std::to_string(value);}
void icon(float x,float y,float h,int kind,float alpha) {
    GLint viewport[4];glGetIntegerv(GL_VIEWPORT,viewport);
    float a=float(viewport[3])/std::max(1,viewport[2]);
    glDisable(GL_TEXTURE_2D);glColor4f(.34f,.44f,.52f,alpha);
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
    consolePartial.clear();consoleOverflow=false;
    KILL_TRACE("detached preview 30 session="<<active);
    killSound().stop();
    deathSpots.clear();killEffects.clear();deathSplashes.clear();
    session=active;recording=false;ledger=lightstats::Ledger();notices=lightstats::NoticeQueue();feed.clear();messages.clear();recent.clear();
}
bool sg_LightSessionActive() {return session;}
void sg_LightMatchReset() {
    KILL_TRACE("match reset");
    killSound().stop();ledger.resetMatch();notices=lightstats::NoticeQueue();
    feed.clear();deathSpots.clear();killEffects.clear();deathSplashes.clear();
}
void sg_LightKillEffects() {
    const double now=tRealSysTimeFloat();
    while(!killEffects.empty() && now-killEffects.front().when>=2.2) killEffects.pop_front();
    while(!deathSplashes.empty() && now-deathSplashes.front().when>=1.6) deathSplashes.pop_front();
    if(killEffects.empty() && deathSplashes.empty()) return;
    for(const auto& splash:deathSplashes) {const auto& p=splash.spot;sr_LightElimination(p.x,p.y,float(now-splash.when),p.r,p.g,p.b);}
    RenderEnd(true);
    GLdouble model[16],projection[16];GLint viewport[4],matrixMode;
    glGetDoublev(GL_MODELVIEW_MATRIX,model);glGetDoublev(GL_PROJECTION_MATRIX,projection);
    glGetIntegerv(GL_VIEWPORT,viewport);glGetIntegerv(GL_MATRIX_MODE,&matrixMode);
    struct Label {float x,y,age;int points;};std::vector<Label> labels;
    for(auto& effect:killEffects) {
        GLdouble x,y,z;const auto& p=effect.spot;
        if(gluProject(p.x,p.y,.12,model,projection,viewport,&x,&y,&z)) {
            float nx=2*(x-viewport[0])/viewport[2]-1,ny=2*(y-viewport[1])/viewport[3]-1;
            bool visible=z>=0 && z<=1 && nx>=-1 && nx<=1 && ny>=-1 && ny<=1;
            if(!effect.traced || (visible && !effect.drawn)) {KILL_TRACE("effect projected death="<<p.x<<","<<p.y<<" ndc="<<nx<<","<<ny<<","<<z<<" visible="<<visible<<" age="<<now-effect.when);effect.traced=true;}
            if(visible) {effect.drawn=true;labels.push_back({nx,ny,float(now-effect.when),effect.points});}
        }
    }
    glPushAttrib(GL_ENABLE_BIT|GL_CURRENT_BIT|GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT|GL_TEXTURE_BIT);
    glDisable(GL_DEPTH_TEST);glDepthMask(GL_FALSE);glDisable(GL_LIGHTING);glDisable(GL_FOG);
    glDisable(GL_CULL_FACE);glDisable(GL_ALPHA_TEST);glEnable(GL_BLEND);glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
    ProjMatrix();glPushMatrix();glLoadIdentity();ModelMatrix();glPushMatrix();glLoadIdentity();
    TexMatrix();glPushMatrix();glLoadIdentity();ModelMatrix();
    sr_LightFontViewport();
    for(const auto& label:labels) {
        const float t=label.age/2.2f,fade=std::min(1.f,(1-t)/.25f);
        const float h=.058f*(1+.18f*std::exp(-label.age*14)),y=std::min(.93f,label.y+.045f+.11f*(1-(1-t)*(1-t)));
        std::string value="+"+std::to_string(label.points);
        const float width=sr_LightTextWidth(value.c_str(),h),centre=label.x;
        auto draw=[&](float x,float y) {
            float left=x-width*.5f;
            for(unsigned char c:value) {sr_LightGlyph(c,left,y+h*.5f,h);left+=sr_LightGlyphAdvance(c,h);}
            RenderEnd(true);
        };
        const float dx=2.f/viewport[2],dy=2.f/viewport[3];
        glColor4f(.25f,.39f,.43f,.55f*fade);draw(centre+dx*.5f,y-dy);
        glColor4f(.93f,1.f,.98f,fade);draw(centre,y);

    }
    TexMatrix();glPopMatrix();ModelMatrix();glPopMatrix();ProjMatrix();glPopMatrix();
    if(matrixMode==GL_MODELVIEW) ModelMatrix();else if(matrixMode==GL_TEXTURE) TexMatrix();
    glPopAttrib();
}
void sg_LightRecording(bool active) {recording=active && session;}
void sg_LightLifeCreated(gCycle* cycle) {auto life=ledger.begin(id(cycle),id(cycle->Player()));KILL_TRACE("created life="<<life<<" player="<<name(cycle->Player()));}
void sg_LightLifeEnded(gCycle* cycle) {notices.retire(ledger.find(id(cycle)));ledger.retire(id(cycle));}
void sg_LightForgetPlayer(ePlayerNetID* p) {ledger.forget(id(p));notices.forget(id(p));recent.erase(id(p));}
lightstats::Totals sg_LightStats(ePlayerNetID* p) {return ledger.get(id(p));}
void sg_LightDeath(gCycle* cycle,ePlayerNetID* killer,bool teamkill,const eCoord* deathPosition,int points) {
    KILL_TRACE("death recording="<<recording<<" victim="<<(cycle?name(cycle->Player()):"null")<<" killer="<<name(killer));
    if(!recording || !cycle || !cycle->Player()) return;
    auto life=ledger.find(id(cycle));
    if(!life) life=ledger.begin(id(cycle),id(cycle->Player()));
    if(deathSpots.find(life)==deathSpots.end()) {
        const eCoord p=deathPosition?*deathPosition:cycle->Position();
        float r=cycle->Player()->r/15.f,g=cycle->Player()->g/15.f,b=cycle->Player()->b/15.f;
        aaLightPastel(r,g,b);deathSpots[life]={p.x,p.y,r,g,b};
        while(deathSpots.size()>4096) deathSpots.erase(deathSpots.begin());
    }
    elimination(life,cycle->Player(),killer,teamkill,points);
    auto pending=notices.died(life,tRealSysTimeFloat());
    if(pending.victim==id(cycle->Player())) elimination(life,cycle->Player(),player(pending.killer),pending.teamkill,pending.points);
}
static void observeConsoleLine(const tString& raw,bool client);
#ifdef AA_TEST_DRIVER
static bool testClientConsole=false;
#endif
#ifdef AA_TEST_DRIVER
extern void fill_audio(void*,Uint8*,int);
void aaTestConsoleKillPipeline() {
    sg_LightSession(true);sg_LightRecording(true);testClientConsole=true;
    auto local=new ePlayerNetID(0);auto victim=new ePlayerNetID();
    local->SetName("pipeline owner");victim->SetName("pipeline target");ePlayer::PlayerConfig(0)->netPlayer=local;
    auto next=[&]() {static unsigned long key=888000;auto life=ledger.begin(++key,id(victim));deathSpots[life]={0,0,.3f,.65f,.6f};elimination(life,victim,nullptr,false);};
    std::string line=name(local)+" core dumped "+name(victim)+" for 30 points.\n";
    for(int i=1;i<=12;++i) {
        next();con << tString(line.c_str());
        if(sg_LightStats(local).kills!=i || killEffects.size()!=i) {
            std::ofstream("console-pipeline-checks.txt")<<"FAIL: repeated kill "<<i<<" counted="<<sg_LightStats(local).kills<<std::endl;std::exit(233);
        }
    }
    con << tString(line.c_str());if(sg_LightStats(local).kills!=12) std::exit(234);
    con << "unrelated console line\n";next();
    con << "0xff0000pipeline owner0xffffff core dumped ";con << "pipeline target for 30 points.\n";
    if(sg_LightStats(local).kills!=13) std::exit(235);
    next();con << tString(("server preamble\n"+line+"server tail\n").c_str());
    if(sg_LightStats(local).kills!=14) std::exit(236);
    next();con << tString((name(victim)+": "+line).c_str());
    if(sg_LightStats(local).kills!=14) std::exit(237);
    next();con << "preamble\npipeline owner core ";con << "dumped pipeline target for 30 points.\n";
    if(sg_LightStats(local).kills!=15) std::exit(238);
    con << tString((std::string(16385,'x')+line).c_str());
    if(sg_LightStats(local).kills!=15) std::exit(239);
    // Reproduce the actual local preference: PLAYER_1 detach\\ . The
    // client keeps the final space while a server with STRIP_NAMES removes it.
    local->SetName("detach ");victim->SetName("pipeline target ");
    if(name(local)!="detach ") std::exit(259);
    next();con << "0xff0000detach0xffffff core dumped pipeline target for 30 points.\n";
    if(sg_LightStats(local).kills!=16 || killEffects.size()!=16 || killEffects.back().points!=30) std::exit(260);
    con << "detach core dumped pipeline target for 30 points.\n";
    if(sg_LightStats(local).kills!=16) std::exit(261);
    auto imposters=tConfItemBase::GetConfItemMap().find(tString("ALLOW_IMPOSTERS"))->second;
    std::ostringstream oldImposters;imposters->WriteVal(oldImposters);
    std::istringstream allowImposters("1");imposters->ReadVal(allowImposters);
    auto ambiguous=new ePlayerNetID();ambiguous->SetName("detach");
    if(name(ambiguous)!="detach" || name(local)!="detach ") std::exit(263);
    next();con << "detach core dumped pipeline target for 30 points.\n";
    if(sg_LightStats(local).kills!=16 || sg_LightStats(ambiguous).kills) std::exit(262);
    std::istringstream restoreImposters(oldImposters.str());imposters->ReadVal(restoreImposters);
    testClientConsole=false;sg_LightSession(false);
    std::ofstream("console-pipeline-checks.txt")<<"PASS: 12 repeated kills, duplicate deduplication, fragmented coloured notice, multiline message and spoofed chat rejection through actual console pipeline; saved trailing-space local name receives server-trimmed +30 once at victim; ambiguous normalized names rejected.\n";
}
void aaTestConfirmedKillSetup() {
    sg_LightSession(true);sg_LightRecording(true);
    auto local=new ePlayerNetID(0);auto victim=new ePlayerNetID();
    local->SetName("cue owner");victim->SetName("cue target");ePlayer::PlayerConfig(0)->netPlayer=local;
    auto life=ledger.begin(987654,id(victim));
    deathSpots[life]={0,0,.3f,.65f,.6f};elimination(life,victim,nullptr,false);
    // Credit can arrive after the death; it must start a fresh points animation.
    recent[id(victim)].when-=.75;
    std::string line=name(local)+" core dumped "+name(victim)+" for 30 points.";
    observeConsoleLine(tString(line.c_str()),true);
    if(killEffects.size()!=1 || killEffects.front().points!=30 || sg_LightStats(local).kills!=1 || tRealSysTimeFloat()-killEffects.front().when>.1 || feed.empty() || tRealSysTimeFloat()-feed.front().confirmedAt>.1) std::exit(226);
    observeConsoleLine(tString(line.c_str()),true);if(killEffects.size()!=1) std::exit(227);
    // Exercise the real client match-reset notice, then seed a new match cue.
    observeConsoleLine(tString("Remise a zero des scores..."),true);
    if(sg_LightStats(local).kills || sg_LightStats(victim).deaths || !killEffects.empty() || !deathSplashes.empty()) std::exit(228);
    auto next=ledger.begin(987655,id(victim));deathSpots[next]={0,0,.3f,.65f,.6f};
    elimination(next,victim,nullptr,false);observeConsoleLine(tString(line.c_str()),true);
    if(killEffects.size()!=1 || deathSplashes.size()!=1 || sg_LightStats(local).kills!=1) std::exit(229);
}
void aaTestPositionLabel(float x,float y,float age) {
    aaTestConfirmedKillSetup();deathSplashes.clear();killEffects.front().spot.x=x;killEffects.front().spot.y=y;killEffects.front().when-=age;
}
void aaTestDeathSplashSetup(float age) {
    sg_LightSession(true);sg_LightRecording(true);
    auto victim=new ePlayerNetID();auto life=ledger.begin(876543,id(victim));
    deathSpots[life]={0,0,.3f,.65f,.6f};elimination(life,victim,nullptr,false);
    elimination(life,victim,nullptr,false);
    if(deathSplashes.size()!=1 || !killEffects.empty()) std::exit(253);
    deathSplashes.front().when-=age;
}
void aaTestLiveDeath(gCycle* victim,ePlayerNetID* killer,const eCoord& position) {
    sg_LightDeath(victim,nullptr,false,&position);
    victim->Die(victim->LastTime());
    observeConsoleLine(tString((name(killer)+" core dumped "+name(victim->Player())+" for 30 points.").c_str()),true);
    if(killEffects.empty() || killEffects.back().points!=30) std::exit(251);
}
void aaTestRewardOwnership() {
    sg_LightSession(true);sg_LightRecording(true);
    auto local=new ePlayerNetID(0);auto other=new ePlayerNetID();auto remote=new ePlayerNetID();
    local->SetName("reward owner");other->SetName("reward victim");remote->SetName("remote killer");
    ePlayer::PlayerConfig(0)->netPlayer=local;
    unsigned long serial=700000;
    auto event=[&](ePlayerNetID* victim,ePlayerNetID* killer,int award,bool teamkill=false) {
        auto life=ledger.begin(++serial,id(victim));
        deathSpots[life]=victim==local?DeathSpot{-50,12,.3f,.6f,.7f}:DeathSpot{80,-25,.5f,.7f,.6f};
        elimination(life,victim,killer,teamkill,award);
        elimination(life,victim,killer,teamkill,award);
    };
    event(local,local,30);event(local,remote,30);event(other,remote,30);event(other,local,30,true);
    if(!killEffects.empty()) std::exit(254);
    event(other,local,0);event(other,local,-7);
    if(!killEffects.empty()) std::exit(255);
    for(int award:{7,30,125}) {
        event(other,local,award);
        const auto& effect=killEffects.back();
        if(effect.points!=award || effect.spot.x!=80 || effect.spot.y!=-25) std::exit(256);
    }
    if(killEffects.size()!=3) std::exit(257);
    sg_LightMatchReset();if(!killEffects.empty() || !deathSplashes.empty()) std::exit(258);
    std::ofstream("reward-ownership-checks.txt")<<"PASS: own death/suicide, remote kill, teamkill and nonpositive awards never create rewards; +7/+30/+125 anchor to opponent; duplicates suppressed; reset clears effects.\n";
}
void aaTestKillSound() {
    ePlayerNetID* local=new ePlayerNetID(0);
    ePlayerNetID* victim=new ePlayerNetID();
    ePlayerNetID* remote=new ePlayerNetID();
    ePlayer::PlayerConfig(0)->netPlayer=local;
    eSoundLocker audioLock;
    auto energy=[]() {
        eSoundLocker lock;short samples[16384]={};
        fill_audio(nullptr,reinterpret_cast<Uint8*>(samples),sizeof(samples));
        long long sum=0;for(short s:samples) sum+=std::abs(int(s));return sum;
    };
    auto drain=[&]() {for(int i=0;i<16;++i) energy();};
    auto life=[&]() {static unsigned long cycle=100000;return ledger.begin(++cycle,id(victim));};
    se_LightSetMuted(false);drain();
    auto first=life();elimination(first,victim,local,false);
    if(!energy()) std::exit(211);
    drain();elimination(first,victim,local,false);if(energy()) std::exit(212);
    elimination(life(),victim,victim,false);if(!energy()) std::exit(213);drain();
    elimination(life(),victim,local,true);if(!energy()) std::exit(214);drain();
    elimination(life(),victim,remote,false);if(!energy()) std::exit(215);drain();
    auto late=life();elimination(late,victim,nullptr,false);if(!energy()) std::exit(216);drain();
    elimination(late,victim,local,false);if(energy()) std::exit(217);drain();
    se_LightSetMuted(true);elimination(life(),victim,local,false);if(energy()) std::exit(218);drain();
    se_LightSetMuted(false);elimination(life(),victim,local,false);if(!energy()) std::exit(219);
    elimination(life(),victim,local,false);sg_LightSession(false);if(energy()) std::exit(222);
    auto matchLife=life();elimination(matchLife,victim,local,false);
    ePlayerNetID::ResetScore();
    if(sg_LightStats(local).kills || sg_LightStats(victim).deaths) std::exit(223);
    elimination(matchLife,victim,local,false);
    if(sg_LightStats(local).kills || sg_LightStats(victim).deaths) std::exit(224);
    elimination(life(),victim,local,false);
    if(sg_LightStats(local).kills!=1 || sg_LightStats(victim).deaths!=1) std::exit(225);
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
                if(attribution.life) elimination(attribution.life,victim,killer,notice.teamkill,notice.points);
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
    float y=.92f;double now=tRealSysTimeFloat();
    GLint vp[4];glGetIntegerv(GL_VIEWPORT,vp);float a=float(vp[3])/std::max(1,vp[2]);
    for(const auto& row:feed) {
        double age=now-row.when;if(age>8) continue;
        float alpha=std::min(1.,8-age),h=.034f*scale;
        const float pulse=std::max(0.,1.-(now-row.confirmedAt)/.85);
        if(pulse>0) aaLightRect(-.956f,y-.019f,-.32f,y+.035f,
            .75f+.2f*row.r,.75f+.2f*row.g,.75f+.2f*row.b,pulse*.65f);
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
    if(y<.92f) y-=.012f*scale;
    for(auto it=messages.rbegin();it!=messages.rend();++it) {
        double age=now-it->when;if(age>9) continue;
        text(-.94f,y,.029f*scale,it->text,1.2f,std::min(1.,9-age),true);y-=.044f*scale;
    }
    glPopAttrib();
}
void sg_LightScoreboard() {
    if(!session || uMenu::MenuActive()) return;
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
    const float a=rTextField::AspectWidthMultiplier(),l=-.84f*a,r=.84f*a;
    float rowHeight=std::min(.064f,1.08f/std::max(1,int(players.size()))),top=.76f,bottom=.41f-rowHeight*players.size()-.10f;
    text(l,top,.060f,"scoreboard");
    text(l,top-.067f,.027f,"k/d this match  /  kills from confirmed eliminations",1.5f*a,1,true);
    // Preserve team totals alongside individual scores in fortress/team modes.
    float tx=l,ty=top-.142f;
    for(int i=0;i<eTeam::teams.Len() && i<4;++i) {
        auto team=eTeam::teams(i);
        std::string label=plain(team->Name())+"  "+number(team->Score());
        text(tx,ty,.030f,label,.36f*a,1,true);tx+=.42f*a;
    }
    const float cols[]={-.84f,-.30f,.04f,.19f,.34f,.51f,.69f};
    const char* labels[]={"rider","team","kills","deaths","score","ping","state"};
    for(int i=0;i<7;++i) text(cols[i]*a,.50f,.028f,labels[i],1,1,true);
    float y=.41f;
    for(auto p:players) {
        if(p==me) {
            aaLightRect(l-.025f*a,y-.030f,l-.020f*a,y+.030f,.28f,.61f,.63f);
        }
        float cr=p->r/15.f,cg=p->g/15.f,cb=p->b/15.f;aaLightPastel(cr,cg,cb);
        aaLightRect(l-.012f*a,y-.010f,l-.006f*a,y+.010f,cr,cg,cb);
        auto stats=sg_LightStats(p);
        text(l,y,.037f,name(p),.49f*a);
        text(cols[1]*a,y,.033f,p->CurrentTeam()?plain(p->CurrentTeam()->Name()):"-",.28f*a,1,true);
        text(cols[2]*a,y,.037f,number(stats.kills));text(cols[3]*a,y,.037f,number(stats.deaths));
        text(cols[4]*a,y,.037f,number(p->Score()));
        text(cols[5]*a,y,.032f,number(int(p->ping*1000)),.14f*a,1,true);
        text(cols[6]*a,y,.029f,!p->IsActive()?"away":p->Object() && p->Object()->Alive()?"riding":"out",.15f*a,1,true);
        y-=rowHeight;
    }
    text(l,bottom+.04f,.026f,number(int(total))+" riders  /  ping in ms",1.5f*a,1,true);
    glPopAttrib();
}
#endif
