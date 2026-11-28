#ifndef AA_LIGHT_HUD_H
#define AA_LIGHT_HUD_H
#if defined(AA_LIGHT_EDITION) && !defined(DEDICATED)
#include "gLightStats.h"
class ePlayerNetID;class gCycle;class tString;class eCoord;
void sg_LightSession(bool active);
bool sg_LightSessionActive();
void sg_LightRecording(bool active);
void sg_LightLifeCreated(gCycle* cycle);
void sg_LightLifeEnded(gCycle* cycle);
void sg_LightDeath(gCycle* cycle,ePlayerNetID* killer=0,bool teamkill=false,const eCoord* deathPosition=0,int points=0);
void sg_LightMatchReset();
void sg_LightKillEffects();
void sg_LightForgetPlayer(ePlayerNetID* player);
lightstats::Totals sg_LightStats(ePlayerNetID* player);
void sg_LightConsoleLine(const tString& text);
void sg_LightConsoleOutput(const tString& text);
void sg_LightFeed();
void sg_LightScoreboard();
#endif
#endif
