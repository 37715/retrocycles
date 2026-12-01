#include "gLightHUD.h"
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

// I don't know if these includes are needed, I'm brute-forcing it :) - Dave
#include "gMenus.h"
#include "ePlayer.h"
#include "rScreen.h"
#include "nConfig.h"
#include "rConsole.h"
#include "tToDo.h"
#include "rGL.h"
#include "eTimer.h"
#include "eFloor.h"
#include "rRender.h"
#include "rModel.h"
#include "gGame.h"
#include "tRecorder.h"

#include "rRender.h"
#include <math.h>
#include "gCycle.h"
#include <time.h>

#include <algorithm>
#include <cmath>
#if defined(AA_TEST_DRIVER) && defined(AA_LIGHT_EDITION) && !defined(DEDICATED)
#include <cstdlib>
#include <fstream>
#include <vector>
#endif

#include "gHud.h"
#include "rLightTheme.h"
#include "rLightUI.h"
#include "rLightSettings.h"



REAL subby_SpeedGaugeSize=.175, subby_SpeedGaugeLocX=0.0, subby_SpeedGaugeLocY=-0.9;
REAL subby_BrakeGaugeSize=.175, subby_BrakeGaugeLocX=0.48, subby_BrakeGaugeLocY=-0.9;
REAL subby_RubberGaugeSize=.175, subby_RubberGaugeLocX=-0.48, subby_RubberGaugeLocY=-0.9;
bool subby_ShowHUD=true, subby_ShowSpeedFastest=true, subby_ShowScore=true, subby_ShowAlivePeople=true, subby_ShowPing=true, subby_ShowSpeedMeter=true, subby_ShowBrakeMeter=true, subby_ShowRubberMeter=true;
bool showTime=false;
bool show24hour=false;
REAL subby_ScoreLocX=-0.95, subby_ScoreLocY=-0.85, subby_ScoreSize =.13;
REAL subby_FastestLocX=-0.2, subby_FastestLocY=-0.95, subby_FastestSize =.13;
REAL subby_AlivePeopleLocX=.45, subby_AlivePeopleLocY=-0.95, subby_AlivePeopleSize =.13;
REAL subby_PingLocX=.80, subby_PingLocY=-0.95, subby_PingSize =.13;

REAL max_player_speed=0;

namespace
{
static tConfigMigration migrate([](tString const &savedInVersion){
    // defaults for subby_FastestSize and subby_FastestLocX changed on 0.2.9.1
    if(tConfigMigration::SavedBefore(savedInVersion, "0.2.9.1_alpha"))
    {
        if(subby_FastestSize < subby_AlivePeopleSize)
            subby_FastestSize = .13; // was .12
        if(subby_FastestLocX > -.1)
            subby_FastestLocX = -.2; // was -0.0
    }
});
}

#ifndef DEDICATED

void GLmeter_subby(float value,float max, float locx, float locy, float size, const char * t,bool displayvalue = true, bool reverse = false, REAL r=.5, REAL g=.5, REAL b=1)
{

#ifndef DEDICATED
    if (!sr_glOut)
        return;
#endif

    tString title( t );

    float x, y;
    char string[50];
    value>max?value=max:1;
    value<0?value=0:1;
    x= (reverse?-1:1) * cos(M_PI*value/max);
    y= sin(M_PI*value/max);
    if(y<size*.24) displayvalue = false; // dont display text when at minimum

    /* Draws an ugly background on the gauge
    	BeginQuads();
    	Color(1.,1.,1.,.8);
    	Vertex(locx-size-.04,locy-.04,0);
    	Vertex(locx-size-.04,locy+size+.04,0);
    	Vertex(locx+size+.04,locy+size+.04,0);
    	Vertex(locx+size+.04,locy-.04,0);

    	Color(.1,.1,.1,.8);
    	Vertex(locx-size-.02,locy-.02,0);
    	Vertex(locx-size-.02,locy+size+.02,0);
    	Vertex(locx+size+.02,locy+size+.02,0);
    	Vertex(locx+size+.02,locy-.02,0);

    	RenderEnd();*/

    glDisable(GL_TEXTURE_2D);
    Color(r,g, b);
    BeginLines();
    Vertex(-.1*x*size+locx,.1*y*size+locy,0);
    Vertex(-x*size+locx,y*size+locy,0);
    RenderEnd();


    rTextField min_t(-size-(0.1*size)+locx,locy,.12*size,.24*size);
    rTextField max_t(+size+(0.1*size)+locx,locy,.12*size,.24*size);
    min_t << "0xcccccc" << (reverse?max:0);
    max_t << "0xcccccc" << (reverse?0:max);

    if(displayvalue){
        rTextField speed_t(-x*1.45*size+locx,y*1.35*size+locy,.12*size,.24*size);
        snprintf( string, sizeof( string ), "%.1f", value );
        speed_t << "0xccffff" << (string);
    }
    int length = title.Len();
    if ( length > 0 )
    {
        rTextField titletext(locx-((.15*size*(length-1.5))/2.0),locy,.12*size,.24*size); //centre  -1.0 for null char and -.5 for half a char width = -1.5
        titletext << "0xff3333" << title;
    }
}

static REAL sg_hudCacheThreshold=.0001;
static tSettingItem< REAL > sg_minDropIntervalConf( "HUD_CACHE_THRESHOLD", sg_hudCacheThreshold );

class gGLMeter
{
public:
    gGLMeter()
    : oldTime_( -100 ), oldRel_( -100 )
    {
    }

    void Display( float value,float max, float locx, float locy, float size, const char * t,bool displayvalue = true, bool reverse = false, REAL r=.5, REAL g=.5, REAL b=1)
    {
        REAL rel = value/max;
        REAL time = se_GameTime();
        REAL change = rel - oldRel_;

        // see if the gauge change is enough to warrant an update
        if ( change * change * ( time - oldTime_ ) > sg_hudCacheThreshold*sg_hudCacheThreshold || time < oldTime_ )
        {
            list_.Clear();
        }

        if ( !list_.Call() )
        {
            oldRel_ = rel;
            oldTime_ = time;

            rDisplayListFiller filler( list_ );
            GLmeter_subby(value, max,  locx, locy, size, t, displayvalue, reverse, r, g, b );
        }
    }
private:
    REAL oldTime_;      // last rendered game time
    REAL oldRel_;       // last rendered gauge position
    rDisplayList list_; // caching display list
};

// caches stuff based on two float properties
class gTextCache
{
public:
    gTextCache()
    : propa_(-1), propb_(-1)
    {
    }

    bool Call( REAL propa, REAL propb )
    {
        if ( propa != propa_ || propb != propb_ )
        {
            propa_ = propa;
            propb_ = propb;
            list_.Clear();
            return false;
        }
        else
        {
            return list_.Call();
        }
    }
    
    rDisplayList list_;
private:
    REAL propa_, propb_;
};

static int alivepeople, alivemates, thetopscore, hudfpscount;

static void tank_display_hud(ePlayerNetID* me)
{
    if (se_mainGameTimer &&
            se_mainGameTimer->speed > .9 &&
            se_mainGameTimer->speed < 1.1 &&
            se_mainGameTimer->IsSynced() )
    {
        int fps = se_FPS();

        Color(1,1,1);
        rTextField c(-.9,-.6);

        // signed short int playerID = -1;
        //	  unsigned short int alivepeople2 = 0;
        unsigned short int max = se_PlayerNetIDs.Len();
        //	  signed short int scores[16];
        //	  signed short int teamID = -1;

        bool dohudcrap = false;
        if (hudfpscount >= fps) {
            hudfpscount = 0;
            dohudcrap = true;
        }
        else { hudfpscount++; }


        //Calculation, enemies (people not on me's team) alive
        if (dohudcrap) {
            alivepeople=0;
            alivemates=0;
            if (me){
                for(unsigned short int i=0;i<max;i++){
                    ePlayerNetID *p=se_PlayerNetIDs(i);
                    if (p->Object() && p->Object()->Alive()){
                        if (p->CurrentTeam() != me->CurrentTeam()){
                            alivepeople++;
                        }else{
                            alivemates++;
                        }
                    }
                }
            }
        }

        /*	  int max = teams.Len();
        	  for(int i=0;i<max;i++){
        	    eTeam *t = teams(i);
        	  }*/

        if ( me ){
            //Calculation, top player score
            if (dohudcrap) {
                //	    unsigned short int maxscore = 0;
                thetopscore = 0;
                for(unsigned short int i=0;i<max;i++){
                    ePlayerNetID* p2=se_PlayerNetIDs(i);
                    //	  if (p2->TotalScore() > p->TotalScore() || p2->TotalScore() > thetopscore){
                    if (p2->TotalScore() > thetopscore){
                        thetopscore = p2->TotalScore();
                    }
                }
            }

            eCoord pcpos; // = 0 implied
            if (me->Object() && me->Object()->Alive()) {
                pcpos = me->Object()->Position(); }

            tString line1, line2, line3;

            /*    line1 << "HUD: " << p->name;
              line1.SetPos(22, true);
                    line1 << "FPS: " << fps;
              line1.SetPos(34, true);
              line1 << "ENEMIES: " << alivepeople << "\n";

                 line2 << "SCORE: " << p->TotalScore() << ", " << thetopscore;
              line2.SetPos(22, true);
                 line2 << "PING: " << int(p->ping*1000) << "\n";

              line3 << "LOCATION: " << int(pcpos.x);
              line3 << ", " << int(pcpos.y);
              line3.SetPos(22, true);
                // line3 << "RUBBER: " << int(p->rubberstatus*100);


             c <<line1 << line2; */


        }
    }
}

#if defined(AA_LIGHT_EDITION)
static const gCycle* classicHUDCycle(const eGameObject* cameraCenter,const ePlayerNetID* localPlayer)
{
    if(auto* watched=dynamic_cast<const gCycle*>(cameraCenter)) return watched;
    return localPlayer ? dynamic_cast<const gCycle*>(localPlayer->Object()) : nullptr;
}

static std::string classicResourceValue(float remaining,float maximum,bool available=true)
{
    if(!available || !std::isfinite(remaining) || !std::isfinite(maximum) || maximum<=0) return "- / -";
    auto decimal=[](float value) {
        char buffer[64];snprintf(buffer,sizeof(buffer),"%.2f",value);
        std::string result=buffer;
        while(!result.empty() && result.back()=='0')result.pop_back();
        if(!result.empty() && result.back()=='.')result.pop_back();
        return result;
    };
    return decimal(std::max(0.f,std::min(maximum,remaining)))+" / "+decimal(maximum);
}
static void display_resource_value(float right,float y,float height,float width,const std::string& value)
{
    sr_LightFitText(value.c_str(),height,width);
    rTextField::SetDefaultColor(tColor(.90f,.93f,.98f,1));
    rTextField::SetBlendColor(tColor(1,1,1,1));
    DisplayTextAutoWidth(right,y,value.c_str(),height,1);RenderEnd(true);
}
static void display_legacy_resource_meters(const gCycle& cycle,rViewport& viewport)
{
    if(!subby_ShowRubberMeter && !subby_ShowBrakeMeter) return;

    // Use the same aspect correction and gauge settings as the stock HUD.
    viewport.CorrectAspectBottom().Select();
    if(subby_ShowRubberMeter && sg_rubberCycle>0)
    {
        GLmeter_subby(cycle.GetRubber(),sg_rubberCycle,
                     subby_RubberGaugeLocX,subby_RubberGaugeLocY,subby_RubberGaugeSize," Rubber Used",false);
        if(sr_classicShowRubberValue)
            display_resource_value(subby_RubberGaugeLocX+subby_RubberGaugeSize,
                subby_RubberGaugeLocY+subby_RubberGaugeSize+.055f,.035f,subby_RubberGaugeSize*2,
                classicResourceValue(sg_rubberCycle-cycle.GetRubber(),sg_rubberCycle)+" left");
        if(gCycle::RubberMalusActive())
            GLmeter_subby(100/(1+cycle.GetRubberMalus()),100,
                         subby_RubberGaugeLocX,subby_RubberGaugeLocY,subby_RubberGaugeSize,"",true,false,1,.5,.5);
    }
    if(subby_ShowBrakeMeter) {
        GLmeter_subby(cycle.GetBrakingReservoir(),1.0,
                     subby_BrakeGaugeLocX,subby_BrakeGaugeLocY,subby_BrakeGaugeSize," Brakes",false);
        if(sr_classicShowBrakeValue)
            display_resource_value(subby_BrakeGaugeLocX+subby_BrakeGaugeSize,
                subby_BrakeGaugeLocY+subby_BrakeGaugeSize+.055f,.035f,subby_BrakeGaugeSize*2,
                classicResourceValue(cycle.GetBrakingReservoir(),1)+" left");
    }
    RenderEnd(true);
    viewport.Select();
}

// Remaining resources retain their identity at full charge and fade to red.
static void display_resource_bar(float x,float y,float width,float height,float remaining,
                                 float red,float green,float blue)
{
    const float amount=aaLightFraction(remaining);
    const float healthy=amount*amount*(3.f-2.f*amount);
    aaLightRect(x,y,x+width*amount,y+height,
        .98f+(red-.98f)*healthy,
        .24f+(green-.24f)*healthy,
        .28f+(blue-.28f)*healthy);
}

static void display_classic_riders(const ePlayerNetID* watched)
{
    static REAL fastestSpeed=0;
    static tString fastestName;
    static REAL lastGameTime=0;
    const REAL gameTime=se_GameTime();
    if(gameTime<0 && (gameTime> -1 || gameTime<lastGameTime))
    {
        fastestSpeed=0;
        fastestName.Clear();
    }
    lastGameTime=gameTime;

    int friends=0,enemies=0;
    for(int i=0;i<se_PlayerNetIDs.Len();++i)
    {
        const auto* rider=se_PlayerNetIDs(i);
        const auto* object=rider->Object();
        const auto* cycle=dynamic_cast<const gCycle*>(object);
        if(cycle && cycle->Speed()>fastestSpeed)
        {
            fastestSpeed=cycle->Speed();
            fastestName=rider->GetName();
        }
        if(subby_ShowAlivePeople && watched && object && object->Alive())
        {
            if(rider->CurrentTeam()==watched->CurrentTeam()) ++friends;
            else ++enemies;
        }
    }

    extern bool se_LightScoresShown();
    if(se_LightScoresShown()) return;
    const float x=.55f;
    if(subby_ShowSpeedFastest && fastestSpeed>0)
    {
        tString label;
        label<<"fastest: "<<fastestName<<"  "<<int(fastestSpeed)<<" m/s";
        float height=.027f;
        sr_LightFitText(label,height,.40f);
        aaLightText(x,-.693f,height,label,-1);
    }
    if(subby_ShowAlivePeople && watched)
    {
        tString label;
        label<<"enemies: "<<enemies<<"  friends: "<<friends;
        float height=.027f;
        sr_LightFitText(label,height,.40f);
        aaLightText(x,-.745f,height,label,-1);
    }
}

static std::string classicClockLabel(const tm& local,bool hours24)
{
    char label[32];
    if(hours24) snprintf(label,sizeof(label),"%02d:%02d",local.tm_hour,local.tm_min);
    else snprintf(label,sizeof(label),"%d:%02d %s",local.tm_hour%12?local.tm_hour%12:12,
                  local.tm_min,local.tm_hour>=12?"pm":"am");
    return label;
}
static void display_classic_corner()
{
    // Use one font size and one right edge. Fixed separate rows keep the two
    // labels aligned without moving either when its neighbour is hidden.
    const float right=.93f,height=.030f;
    rTextField::SetDefaultColor(tColor(.90f,.93f,.98f,1));
    rTextField::SetBlendColor(tColor(1,1,1,1));
    if(showTime) {
        const time_t now=time(nullptr);
        const tm* local=localtime(&now);
        if(local) {
            const auto label=classicClockLabel(*local,show24hour);
            DisplayTextAutoWidth(right,.93f,label.c_str(),height,1);
        }
    }
    if(sr_classicShowMenuHint) DisplayTextAutoWidth(right,.875f,"esc / menu",height,1);
    RenderEnd(true);
}
#endif

static void display_hud_subby( ePlayer* player,rViewport& playerViewport ){
    if ( !player )
        return;
    ePlayerNetID *me = player->netPlayer;
#if defined(AA_LIGHT_EDITION) && !defined(DEDICATED)
    if(!subby_ShowHUD || !se_mainGameTimer || uMenu::MenuActive() ||
       sr_LightRoundActive() || sr_LightLoadingActive()) return;
    const auto* cycle=classicHUDCycle(player->cam ? player->cam->Center() : nullptr,me);
    if(!me && !cycle) return;
    const auto* watched=cycle && cycle->Player() ? cycle->Player() : me;
    const float baseline=-.923f,valueY=baseline+.063f;
    if(subby_ShowSpeedMeter)
    {
        tString speed;
        if(cycle) speed<<int(cycle->Speed())<<" m/s";
        else speed<<"- m/s";
        aaLightText(-.90f,valueY,.049f,speed,-1);
    }
    const bool showPing=subby_ShowPing && watched;
    if(showPing || sr_FPSOut)
    {
        tString connection;
        if(showPing) connection<<int(watched->ping*1000)<<" ms";
        if(showPing && sr_FPSOut) connection<<"  /  ";
        if(sr_FPSOut) connection<<int(se_FPS()+.5f)<<" fps";
        aaLightText(-.90f,baseline,.028f,connection,-1);
    }

    if(sr_lightLegacyUI)
    {
        if(cycle) display_legacy_resource_meters(*cycle,playerViewport);
    }
    else
    {
        // Scale both meters together on one baseline. Their combined width stays
        // inside the centre lane, leaving speed and score columns unobstructed.
        const float scale=std::max(.5f,std::min(2.f,sr_lightHudScale));
        const float barY=baseline+.043f*scale;
        const float meterWidth=.18f*scale;
        const float gap=.08f;
        const float meterX=.02f-meterWidth-gap*.5f;
        if(subby_ShowRubberMeter)
        {
            const float rubber=cycle && sg_rubberCycle>0 ? aaLightFraction(1-cycle->GetRubber()/sg_rubberCycle) : 0;
            aaLightRect(meterX,barY,meterX+meterWidth,barY+.008f*scale,.15f,.19f,.25f);
            display_resource_bar(meterX,barY,meterWidth,.008f*scale,rubber,.28f,.82f,.52f);
            aaLightText(meterX,baseline,.028f*scale,tString("rubber"),-1);
            if(sr_classicShowRubberValue)
                display_resource_value(meterX+meterWidth,barY+.034f*scale,.030f*scale,meterWidth,
                    classicResourceValue(cycle?sg_rubberCycle-cycle->GetRubber():0,sg_rubberCycle,cycle!=nullptr));
        }
        if(subby_ShowBrakeMeter)
        {
            const float brake=cycle ? aaLightFraction(cycle->GetBrakingReservoir()) : 0;
            const float brakeX=meterX+meterWidth+gap;
            aaLightRect(brakeX,barY,brakeX+meterWidth,barY+.008f*scale,.15f,.19f,.25f);
            display_resource_bar(brakeX,barY,meterWidth,.008f*scale,brake,.42f,.57f,1.f);
            aaLightText(brakeX,baseline,.028f*scale,tString("brake"),-1);
            if(sr_classicShowBrakeValue)
                display_resource_value(brakeX+meterWidth,barY+.034f*scale,.030f*scale,meterWidth,
                    classicResourceValue(cycle?cycle->GetBrakingReservoir():0,1,cycle!=nullptr));
        }
    }
    if(subby_ShowScore && me)
    {
        const auto stats=sg_LightStats(me);
        const int values[]={me->TotalScore(),stats.kills,stats.deaths};
        const char* labels[]={"score","kills","deaths"};
        for(int i=0;i<3;++i)
        {
            const float x=.91f-(3-i)*.12f;
            tString value;value<<values[i];
            aaLightText(x,valueY,.049f,value,-1);
            aaLightText(x,baseline,.028f,tString(labels[i]),-1);
        }
    }
    display_classic_riders(watched);
    display_classic_corner();
    return;
#endif

    if (se_mainGameTimer &&
            se_mainGameTimer->speed > .9 &&
            se_mainGameTimer->speed < 1.1 &&
            se_mainGameTimer->IsSynced() )
    {
        Color(1,1,1);
        rTextField c(-.9,-.85);
        rTextField t(.6,.98);

        // t << "0xffffffGame Time:" << int (se_GameTime())<< " s";
        if(subby_ShowHUD){
            // static int max=0,lastmax=0;
            // static int imax=-1,lastimax=0;
            // static REAL imax=-1;
            char fasteststring[50];
            // REAL distance;
            static float maxmeterspeed= 50;
            float myping;
            static REAL max=max_player_speed;
            static tString name;
            static tString ultiname;
            // static bool  wrotefastest = false;
            // static bool wrote10 =false;
            static bool belowzero=false;
            static REAL ultimax=0;
            // static REAL timelast;
            static REAL myscore, topscore;
            // tString realname = ePlayer::PlayerConfig(0)->Name();

            // const tString& myname = me->name;

            if ( me )
                myscore = me->TotalScore();

            const eGameObject *ret = NULL;
            if(player->cam){
                ret = player->cam->Center();

                static bool firsttime =true;

                if(se_GameTime()<0||!firsttime){
                    firsttime=false;
                    if((se_GameTime()<0)){
                        belowzero=true;
                        if(se_GameTime()<-1){
                            tOutput message;
                            //  message<< "Last Game Fastest: " << name << " with a top speed of " << max << "\n";
                            //  con << "testcon";
                            //  sn_CenterMessage(message);
                        }else{
                            // timelast = se_GameTime();
                            max=0;
                            // wrotefastest = false;
                            // wrote10 =false;
                        }
                    }else if(se_GameTime()>0&&belowzero){
                        belowzero=false;
                    }
                }

                topscore =0;
                for(int i =0 ; i< se_PlayerNetIDs.Len(); i++){
                    ePlayerNetID *p = se_PlayerNetIDs[i];
                    p->TotalScore()>topscore?topscore=p->TotalScore():1;

                    if(gCycle *h = (gCycle*)(p->Object())){

                        // change player so we always see the gauges of the cycle that is watched
                        if ( h == ret )
                            me = p;

                        //   distance = h->distance;
                        //   c << p-> name << " " << int((h ->Speed())) << " ";
                        if (h->Speed()>max){
                            max =  (float) h->Speed();  // changed to float for more accuracy in reporting top speed
                            name = p->GetName();
                            // imax = i;

                        }
                        if( h->Speed()>ultimax){
                            ultimax = (float) h->Speed();
                            ultiname = p->GetName();
                        }
                    }
                }

                if (me!=NULL){
                    gCycle *h = dynamic_cast<gCycle *>(me->Object());
                    if (h && ( !player->netPlayer || !player->netPlayer->IsChatting()) && se_GameTime()>-2){
                        h->Speed()>maxmeterspeed?maxmeterspeed+=10:1;
                        // myscore=p->TotalScore();
                        myping = me->ping;

                        if(subby_ShowSpeedMeter)
                        {
                            static gGLMeter meter[MAX_PLAYERS];
                            meter[player->ID()].Display(h->Speed(),maxmeterspeed,subby_SpeedGaugeLocX,subby_SpeedGaugeLocY,subby_SpeedGaugeSize,"Speed");  // easy to use configurable meters
                        }
                        if(subby_ShowRubberMeter)
                        {
                            static gGLMeter meter[MAX_PLAYERS];
                            meter[player->ID()].Display(h->GetRubber(),sg_rubberCycle,subby_RubberGaugeLocX,subby_RubberGaugeLocY,subby_RubberGaugeSize," Rubber Used");
                            if ( gCycle::RubberMalusActive() )
                            {
                                static gGLMeter meter2[MAX_PLAYERS];
                                meter2[player->ID()].Display(100/(1+h->GetRubberMalus()),100,subby_RubberGaugeLocX,subby_RubberGaugeLocY,subby_RubberGaugeSize,"",true, false, 1,.5,.5);
                            }
                        }
                        if(subby_ShowBrakeMeter)
                        {
                            static gGLMeter meter[MAX_PLAYERS];
                            meter[player->ID()].Display(h->GetBrakingReservoir(), 1.0,subby_BrakeGaugeLocX,subby_BrakeGaugeLocY,subby_BrakeGaugeSize, " Brakes");
                        }

                        //  bool displayfastest = true;// put into global, set via menusytem... subby to do.make sr_DISPLAYFASTESTout

                        if(subby_ShowSpeedFastest)
                        {
                            static gTextCache cacheArray[MAX_PLAYERS];
                            gTextCache & cache = cacheArray[player->ID()];
                            if ( !cache.Call( max, 0 ) )
                            {
                                rDisplayListFiller filler( cache.list_ );

                                float size= subby_FastestSize;
                                tColoredString message,messageColor;
                                messageColor << "0xbf9d50";

                                snprintf( fasteststring, sizeof( fasteststring ), "%.1f", max );
                                message << "  Fastest: " << name << " " << fasteststring;
                                message.RemoveHex(); //cheers tank;
                                int length = message.Len();

                                rTextField speed_fastest(subby_FastestLocX-((.15*size*(length-1.5))/2.0),subby_FastestLocY,.15*size,.3*size);
                            /*   rTextField speed_fastest(.7-((.15*size*(length-1.5))/2.0),.65,.15*size,.3*size); */

                                speed_fastest << messageColor << message;
                            }
                        }

                        if(subby_ShowScore){
                            static gTextCache cacheArray[MAX_PLAYERS];
                            gTextCache & cache = cacheArray[player->ID()];
                            if ( !cache.Call( topscore, myscore ) )
                            {
                                rDisplayListFiller filler( cache.list_ );

                                tString colour;
                                if(myscore==topscore){
                                    colour = "0xff9d50";
                                }else if (myscore > topscore){
                                    colour = "0x11ff11";
                                }else{
                                    colour = "0x11ffff";
                                }

                                float size = subby_ScoreSize;
                                rTextField score(subby_ScoreLocX,subby_ScoreLocY,.15*size,.3*size);
                                score <<               " Scores\n";
                                score << "0xefefef" << "Me:  Top:\n";
                                score << colour << myscore << "     0xffff00" << topscore ;
                            }
                        }

                        if(subby_ShowAlivePeople){
                            static gTextCache cacheArray[MAX_PLAYERS];
                            gTextCache & cache = cacheArray[player->ID()];
                            if ( !cache.Call( alivepeople, alivemates ) )
                            {
                                rDisplayListFiller filler( cache.list_ );

                                tString message;
                                message << "Enemies: " << alivepeople << " Friends: " << alivemates;
                                int length = message.Len();
                                float size = subby_AlivePeopleSize;
                                rTextField enemies_alive(subby_AlivePeopleLocX-((.15*size*(length-1.5))/2.0),subby_AlivePeopleLocY,.15*size,.3*size);
                                enemies_alive << "0xfefefe" << message;
                            }
                        }

                        if(subby_ShowPing){
                            static gTextCache cacheArray[MAX_PLAYERS];
                            gTextCache & cache = cacheArray[player->ID()];
                            if ( !cache.Call( 0, myping ) )
                            {
                                rDisplayListFiller filler( cache.list_ );

                                tString message;
                                message << "Ping: " << int(myping * 1000) << " ms" ;
                                int length = message.Len();
                                float size = subby_PingSize;
                                rTextField ping(subby_PingLocX-((.15*size*(length-1.5))/2.0),subby_PingLocY,.15*size,.3*size);
                                ping << "0xfefefe" << message;
                            }
                        }
                    }
                }
            }
        }

    }
    tank_display_hud( me ); // call tank's version

}

#if defined(AA_TEST_DRIVER) && defined(AA_LIGHT_EDITION)
void aaTestClassicHUDOptions()
{
    ePlayer* player=ePlayer::PlayerConfig(0);
    const auto* local=player && player->netPlayer ?
        dynamic_cast<const gCycle*>(player->netPlayer->Object()) : nullptr;
    extern bool se_LightScoresShown();
    if(!local || !local->Alive() || !sr_glOut || !se_mainGameTimer || uMenu::MenuActive() ||
       se_LightScoresShown() || sr_LightRoundActive() ||
       sr_LightLoadingActive() || sr_screenWidth<320 || sr_screenHeight<240)
    {
        std::ofstream("hud-option-checks.txt")<<"FAIL: no live local cycle and HUD viewport.\n";
        std::exit(96);
    }

    aaTestClassicHUDSettings();
    struct Region {float left,bottom,right,top;};
    const Region corner={.40f,.82f,.99f,.99f};
    const Region connection={-.95f,-.99f,-.35f,-.915f};
    struct Toggle {bool& flag; const char* name; Region region; bool original;};
    Toggle controls[]={
        {subby_ShowSpeedMeter,"SHOW_SPEED",{-.95f,-.915f,-.55f,-.80f},subby_ShowSpeedMeter},
        {subby_ShowBrakeMeter,"SHOW_BRAKE",{.04f,-.98f,.28f,-.84f},subby_ShowBrakeMeter},
        {subby_ShowRubberMeter,"SHOW_RUBBER",{-.23f,-.98f,0.f,-.84f},subby_ShowRubberMeter},
        {subby_ShowScore,"SHOW_SCORE",{.51f,-.98f,.98f,-.80f},subby_ShowScore},
        {subby_ShowPing,"SHOW_PING",connection,subby_ShowPing},
        {sr_FPSOut,"SHOW_FPS",connection,sr_FPSOut},
        {subby_ShowSpeedFastest,"SHOW_FASTEST",{.51f,-.735f,.98f,-.65f},subby_ShowSpeedFastest},
        {subby_ShowAlivePeople,"SHOW_ALIVE",{.51f,-.792f,.98f,-.737f},subby_ShowAlivePeople},
        {showTime,"SHOW_TIME",corner,showTime},
        {sr_classicShowMenuHint,"RETROCYCLES_MENU_HINT",corner,sr_classicShowMenuHint}
    };
    const bool originalRubberValue=sr_classicShowRubberValue,originalBrakeValue=sr_classicShowBrakeValue;
    const bool originalShowHUD=subby_ShowHUD;
    const float originalScale=sr_lightHudScale;
    const bool originalLegacyUI=sr_lightLegacyUI;
    const tColor originalText=rTextField::GetDefaultColor();
    const tColor originalBlend=rTextField::GetBlendColor();
    const int width=sr_screenWidth,height=sr_screenHeight;

    RenderEnd(true);
    glPushAttrib(GL_ALL_ATTRIB_BITS);
    glPushClientAttrib(GL_CLIENT_PIXEL_STORE_BIT);
    GLint matrixMode;
    glGetIntegerv(GL_MATRIX_MODE,&matrixMode);
    ProjMatrix();glPushMatrix();glLoadIdentity();
    TexMatrix();glPushMatrix();glLoadIdentity();
    ModelMatrix();glPushMatrix();glLoadIdentity();
    glViewport(0,0,width,height);
    glReadBuffer(GL_BACK);
    glDrawBuffer(GL_BACK);
    glPixelStorei(GL_PACK_ALIGNMENT,1);
    glPixelStorei(GL_UNPACK_ALIGNMENT,1);
    glDisable(GL_SCISSOR_TEST);
    glDisable(GL_STENCIL_TEST);
    glDisable(GL_ALPHA_TEST);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    glDisable(GL_LIGHTING);
    glDisable(GL_FOG);
    glColorMask(GL_TRUE,GL_TRUE,GL_TRUE,GL_TRUE);
    glDepthMask(GL_FALSE);
    glClearColor(0,0,0,1);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);

    std::vector<unsigned char> originalFrame(width*height*4);
    glReadPixels(0,0,width,height,GL_RGBA,GL_UNSIGNED_BYTE,originalFrame.data());
    auto sample=[&](const Region& area)
    {
        glClear(GL_COLOR_BUFFER_BIT);
        display_hud_subby(player,rViewport::s_viewportFullscreen);
        RenderEnd(true);
        const int left=int((1+area.left)*width*.5f),right=int((1+area.right)*width*.5f);
        const int bottom=int((1+area.bottom)*height*.5f),top=int((1+area.top)*height*.5f);
        std::vector<unsigned char> pixels((right-left)*(top-bottom)*3);
        glReadPixels(left,bottom,right-left,top-bottom,GL_RGB,GL_UNSIGNED_BYTE,pixels.data());
        return pixels;
    };
    auto hasHudPixels=[](const std::vector<unsigned char>& pixels)
    {
        return std::any_of(pixels.begin(),pixels.end(),[](unsigned char channel){return channel!=0;});
    };

    sr_lightHudScale=1.f;
    sr_lightLegacyUI=false;
    subby_ShowHUD=false;
    for(auto& control:controls) control.flag=true;
    const char* failure=hasHudPixels(sample({-1,-1,1,1})) ? "SHOW_HUD" : nullptr;

    subby_ShowHUD=true;
    for(auto& control:controls) control.flag=false;
    for(auto& control:controls)
    {
        if(failure) break;
        const bool drawsWhenOff=hasHudPixels(sample(control.region));
        control.flag=true;
        const bool drawsWhenOn=hasHudPixels(sample(control.region));
        control.flag=false;
        if(drawsWhenOff || !drawsWhenOn) failure=control.name;
    }

    if(!failure)
    {
        subby_ShowPing=true;
        const auto ping=sample(connection);
        sr_FPSOut=true;
        const auto combined=sample(connection);
        subby_ShowPing=false;
        const auto fps=sample(connection);
        if(combined==ping || combined==fps || ping==fps) failure="independent ping/FPS values";
    }

    if(!failure)
    {
        for(auto& control:controls) control.flag=false;
        showTime=true;const auto clock=sample(corner);
        showTime=false;sr_classicShowMenuHint=true;const auto hint=sample(corner);
        showTime=true;const auto both=sample(corner);
        bool separate=true,combined=true;
        for(size_t i=0;i<clock.size();i+=3) {
            const bool clockPixel=clock[i] || clock[i+1] || clock[i+2];
            const bool hintPixel=hint[i] || hint[i+1] || hint[i+2];
            separate=separate && !(clockPixel && hintPixel);
            for(size_t channel=0;channel<3;++channel)
                combined=combined && both[i+channel]==std::max(clock[i+channel],hint[i+channel]);
        }
        const int regionWidth=int((1+corner.right)*width*.5f)-int((1+corner.left)*width*.5f);
        const auto rightmost=[&](const std::vector<unsigned char>& pixels) {
            int result=-1;
            for(size_t i=0;i<pixels.size();i+=3)
                if(pixels[i] || pixels[i+1] || pixels[i+2])result=std::max(result,int(i/3)%regionWidth);
            return result;
        };
        const int edgeTolerance=2+int(height*.030f*.15f);
        if(!separate || !combined || std::abs(rightmost(clock)-rightmost(hint))>edgeTolerance)
            failure="clock/menu hint pixels overlap or right edges differ";
        tm midnight={};midnight.tm_hour=0;midnight.tm_min=5;
        tm noon=midnight;noon.tm_hour=12;
        if(classicClockLabel(midnight,false)!="12:05 am" || classicClockLabel(noon,false)!="12:05 pm" ||
           classicClockLabel(midnight,true)!="00:05" || classicClockLabel(noon,true)!="12:05")
            failure="12/24 hour clock formatting";
    }

    if(!failure)
    {
        const Region whole={-1,-1,1,1};
        for(auto& control:controls) control.flag=true;
        subby_ShowBrakeMeter=false;
        subby_ShowRubberMeter=false;
        const auto withoutMeters=sample(whole);
        sr_lightLegacyUI=true;
        if(sample(whole)!=withoutMeters) failure="legacy ui changed non-meter HUD pixels";

        struct Meter {bool& show; const char* name;};
        Meter meters[]={{subby_ShowBrakeMeter,"legacy brake gauge"},
                        {subby_ShowRubberMeter,"legacy rubber gauge"}};
        for(auto& meter:meters)
        {
            if(failure) break;
            meter.show=true;
            sr_lightLegacyUI=false;
            const auto modern=sample(whole);
            sr_lightLegacyUI=true;
            const auto legacy=sample(whole);
            meter.show=false;
            if(modern==withoutMeters || legacy==withoutMeters || legacy==modern)
                failure=meter.name;
        }

        subby_ShowHUD=false;
        subby_ShowBrakeMeter=true;
        subby_ShowRubberMeter=true;
        if(!failure && hasHudPixels(sample(whole))) failure="SHOW_HUD with legacy ui";
    }

    if(!failure)
    {
        sr_classicShowRubberValue=sr_classicShowBrakeValue=true;
        const Region lowerHUD={-1,-.99f,1,-.72f};
        subby_ShowHUD=true;sr_lightLegacyUI=false;
        for(auto& control:controls)control.flag=true;
        showTime=false;sr_classicShowMenuHint=false;
        for(float size:{.75f,1.f,1.5f,2.f}) {
            sr_lightHudScale=size;
            subby_ShowBrakeMeter=false;subby_ShowRubberMeter=false;
            const auto background=sample(lowerHUD);
            subby_ShowRubberMeter=true;const auto rubberOnly=sample(lowerHUD);
            subby_ShowRubberMeter=false;subby_ShowBrakeMeter=true;const auto brakeOnly=sample(lowerHUD);
            subby_ShowRubberMeter=true;const auto both=sample(lowerHUD);
            struct Bounds {int left,right=-1,bottom,top=-1;};
            Bounds rubber={width,-1,height,-1},brake={width,-1,height,-1};
            bool separate=true,clearOfStats=true,combined=true;
            const auto include=[&](Bounds& bounds,size_t pixel) {
                const int x=int(pixel)%width,y=int(pixel)/width;
                bounds.left=std::min(bounds.left,x);bounds.right=std::max(bounds.right,x);
                bounds.bottom=std::min(bounds.bottom,y);bounds.top=std::max(bounds.top,y);
            };
            for(size_t i=0;i<background.size();i+=3) {
                bool rubberPixel=false,brakePixel=false;
                for(size_t c=0;c<3;++c) {
                    rubberPixel=rubberPixel || rubberOnly[i+c]!=background[i+c];
                    brakePixel=brakePixel || brakeOnly[i+c]!=background[i+c];
                }
                if(rubberPixel)include(rubber,i/3);
                if(brakePixel)include(brake,i/3);
                separate=separate && !(rubberPixel && brakePixel);
                if(rubberPixel || brakePixel) {
                    const int x=int(i/3)%width;
                    clearOfStats=clearOfStats && !background[i] && !background[i+1] && !background[i+2]
                        && x>int(.27f*width) && x<int(.73f*width);
                }
                for(size_t c=0;c<3;++c) {
                    const unsigned char expected=rubberPixel?rubberOnly[i+c]:brakeOnly[i+c];
                    combined=combined && both[i+c]==expected;
                }
            }
            if(rubber.right<0 || brake.right<0 || !separate || !combined || !clearOfStats ||
               rubber.right>=brake.left || std::abs(rubber.bottom-brake.bottom)>1 || rubber.top!=brake.top) {
                failure=size==1.5f?"large meters must stay aligned side by side, clear of speed/score":
                    "extra large meters must stay aligned side by side, clear of speed/score";
                break;
            }
        }
    }

    if(!failure) {
        if(classicResourceValue(7.5f,10)!="7.5 / 10" || classicResourceValue(.75f,1)!="0.75 / 1" ||
           classicResourceValue(-2,10)!="0 / 10" || classicResourceValue(12,10)!="10 / 10" ||
           classicResourceValue(0,0)!="- / -" || classicResourceValue(0,10,false)!="- / -")
            failure="remaining amount / maximum formatting and bounds";
        const Region whole={-1,-1,1,1};
        subby_ShowHUD=true;sr_lightHudScale=1;
        for(bool legacy:{false,true}) {
            sr_lightLegacyUI=legacy;
            subby_ShowRubberMeter=subby_ShowBrakeMeter=true;
            sr_classicShowRubberValue=sr_classicShowBrakeValue=false;
            const auto noValues=sample(whole);
            sr_classicShowRubberValue=true;const auto rubberValue=sample(whole);
            sr_classicShowRubberValue=false;sr_classicShowBrakeValue=true;const auto brakeValue=sample(whole);
            if(rubberValue==noValues || brakeValue==noValues || rubberValue==brakeValue)
                failure="separate live rubber/brake number pixels in both meter styles";
            subby_ShowRubberMeter=subby_ShowBrakeMeter=false;
            const auto hidden=sample(whole);
            sr_classicShowRubberValue=sr_classicShowBrakeValue=true;
            if(sample(whole)!=hidden)failure="hidden meters must hide numeric readouts";
        }
    }
    bool alternateChecked=false;
    if(!failure)
    {
        if(classicHUDCycle(nullptr,player->netPlayer)!=local) failure="local cycle fallback";
        for(int i=0;i<se_PlayerNetIDs.Len() && !failure;++i)
        {
            const auto* alternate=dynamic_cast<const gCycle*>(se_PlayerNetIDs(i)->Object());
            if(!alternate || alternate==local || !alternate->Alive()) continue;
            alternateChecked=true;
            if(classicHUDCycle(alternate,player->netPlayer)!=alternate ||
               classicHUDCycle(alternate,nullptr)!=alternate)
                failure="spectator cycle selection";
            break;
        }
    }

    for(const auto& control:controls) control.flag=control.original;
    sr_classicShowRubberValue=originalRubberValue;sr_classicShowBrakeValue=originalBrakeValue;
    subby_ShowHUD=originalShowHUD;
    sr_lightHudScale=originalScale;
    sr_lightLegacyUI=originalLegacyUI;
    rTextField::SetDefaultColor(originalText);
    rTextField::SetBlendColor(originalBlend);

    glDisable(GL_BLEND);
    glDisable(GL_TEXTURE_2D);
    glRasterPos2f(-1,-1);
    glDrawPixels(width,height,GL_RGBA,GL_UNSIGNED_BYTE,originalFrame.data());
    ModelMatrix();glPopMatrix();
    TexMatrix();glPopMatrix();
    ProjMatrix();glPopMatrix();
    if(matrixMode==GL_MODELVIEW) ModelMatrix();
    else if(matrixMode==GL_TEXTURE) TexMatrix();
    glPopClientAttrib();
    glPopAttrib();
    sr_LightFontViewport();

    if(failure)
    {
        std::ofstream("hud-option-checks.txt")<<"FAIL: "<<failure<<" did not match HUD behavior.\n";
        std::exit(96);
    }
    std::ofstream("hud-option-checks.txt")
        <<"PASS: remaining amount / maximum values, independent numeric toggles, hidden-meter suppression and both meter styles.\n"
        <<"PASS: native HUD master switch, speed, brake, rubber, score, ping, FPS, fastest/friends/enemies, clock and menu hint pixels.\n"
        <<"PASS: clock/menu hint render independently, do not overlap, share a right edge, and support 12/24 hour formatting.\n"
        <<"PASS: legacy brake and rubber pixels differ, respect visibility, and preserve the rest of the HUD.\n"
        <<"PASS: large and extra large meter pixels share a baseline, remain side by side, and do not overlap speed, score or one another.\n"
        <<(alternateChecked ? "PASS: alternate watched cycle and local fallback.\n" :
          "PASS: local cycle fallback; no alternate live rider in fixture.\n");
}
#endif

static void display_fps_subby()
{
    if (!(se_mainGameTimer &&
            se_mainGameTimer->speed > .9 &&
            se_mainGameTimer->speed < 1.1 &&
            se_mainGameTimer->IsSynced() ) )
        return;

    REAL newtime = tSysTimeFloat();
    int fps = se_FPS();

    static gTextCache cache;
    if ( cache.Call( fps, (int)tSysTimeFloat() ) )
    {
        return;
    }
    if ( tRecorder::IsRunning() )
    {
        cache.list_.Clear();
    }
    rDisplayListFiller filler( cache.list_ );

    float size =.15;
    rTextField c2(.9-.2*rTextField::AspectWidthMultiplier(),.85,.15*size*rTextField::AspectWidthMultiplier(), .3*size);

    if ( sr_RecordingTimeOut && tRecorder::IsRunning() )
    {
        std::stringstream time;
        time.precision( 5 );
        time << newtime;
        {
            c2 << "0xffffffT:" << time.str() << "\n";
        }
    }

    if(sr_FPSOut){
#ifndef AA_LIGHT_EDITION
        c2 << "0xffffffFPS: " <<fps;
#endif
    }
    // The Light HUD owns clock placement alongside its optional menu hint.
#ifndef AA_LIGHT_EDITION
    // Show the time
    if(showTime) {
        static int lastTime=0;
        static char theTime[13*3];
        float size =.15;
        struct tm* thisTime;
        time_t rawtime;

        time ( &rawtime );
        thisTime = localtime ( &rawtime );

        if(thisTime->tm_min != lastTime) {
            char h[13];
            char m[13];
            char ampm[13] = " ";

            lastTime = thisTime->tm_min;

            if(thisTime->tm_min < 10) {
                snprintf( m, sizeof( m ), "0%d", thisTime->tm_min );
            } else {
                snprintf( m, sizeof( m ), "%d", thisTime->tm_min );
            }

            if(show24hour) {
                snprintf( h, sizeof( h ), "%d", thisTime->tm_hour );
            } else {
                int newhour;

                if(thisTime->tm_hour > 12) {
                    newhour = thisTime->tm_hour-12;
                    snprintf( ampm, sizeof( ampm ), "%s", "PM" );
                } else {
                    newhour = thisTime->tm_hour;
                    if(newhour == 0) newhour = 12;
                    snprintf( ampm, sizeof( ampm ), "%s", "AM" );
                }
                snprintf( h, sizeof( h ), "%d", newhour );
            }

            snprintf( theTime, sizeof( theTime ), "%s:%s %s", h, m, ampm );
        }

        // float timesize = subby_ScoreSize; // -((.15*timesize*(10-1.5))/2.0)
        rTextField the_time(.9-.2*rTextField::AspectWidthMultiplier(),.9,.15*size*rTextField::AspectWidthMultiplier(), .3*size);

        the_time << "0xffffff" << theTime;
    }
#endif

}

static void display_hud_subby_all()
{
    sr_ResetRenderState(true);
    display_fps_subby();

    rViewportConfiguration* viewportConfiguration = rViewportConfiguration::CurrentViewportConfiguration();

    for ( int viewport = viewportConfiguration->num_viewports-1; viewport >= 0; --viewport )
    {
        // get the ID of the player in the viewport
        int playerID = sr_viewportBelongsToPlayer[ viewport ];

        // get the player
        ePlayer* player = ePlayer::PlayerConfig( playerID );

        rViewport& playerViewport=*viewportConfiguration->Port(viewport);
#ifdef AA_LIGHT_EDITION
        playerViewport.Select();
#else
        playerViewport.CorrectAspectBottom().Select();
#endif

        display_hud_subby(player,playerViewport);
    }
}

static rPerFrameTask dfps(&display_hud_subby_all);
#endif // DEDICATED
