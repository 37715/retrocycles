// Native, immediately applied pointer/keyboard slider. GPL-2.0-or-later.
#ifndef AA_LIGHT_SLIDER_H
#define AA_LIGHT_SLIDER_H
#if defined(AA_LIGHT_EDITION) && !defined(DEDICATED)
#include "uMenu.h"
#include "rLightTheme.h"
#include "rLightFont.h"
#include "rScreen.h"
#include "rSDL.h"
#include <algorithm>
#include <functional>
#include <sstream>
#include <iomanip>
#include <cmath>
#include <utility>
class uLightSlider:public uMenuItem {
    std::string title;
    float low,high,step,left=0,right=0;
    int precision;
    std::function<float()> get;
    std::function<void(float)> set;
    bool dragging=false;

    void update(float value) {
        value=std::max(low,std::min(high,value));
        value=low+std::round((value-low)/step)*step;
        set(std::max(low,std::min(high,value)));
    }
    void pointer(float x) {update(low+(high-low)*(x-left)/(right-left));}
public:
    uLightSlider(uMenu* menu,const char* label,const char* help,float minimum,float maximum,float increment,int decimals,
                 std::function<float()> read,std::function<void(float)> write):
        uMenuItem(menu,tOutput(help)),title(label),low(minimum),high(maximum),step(increment),precision(decimals),
        get(std::move(read)),set(std::move(write)) {}
    void LeftRight(int direction) override {update(get()+direction*step);}
    bool CapturesPointer() const override {return dragging;}
    bool Event(SDL_Event& event) override {
        if(event.type==SDL_MOUSEBUTTONDOWN && event.button.button==SDL_BUTTON_LEFT) {
            const float x=2.f*event.button.x/sr_screenWidth-1;
            if(right<=left || x<left-.025f || x>right+.025f)return false;
            dragging=true;
            pointer(x);
            return true;
        }
        if(event.type==SDL_MOUSEMOTION && dragging) {pointer(2.f*event.motion.x/sr_screenWidth-1);return true;}
        if(event.type==SDL_MOUSEBUTTONUP && event.button.button==SDL_BUTTON_LEFT && dragging) {
            pointer(2.f*event.button.x/sr_screenWidth-1);
            dragging=false;
            return true;
        }
        return false;
    }
    void Render(REAL x,REAL y,REAL alpha,bool selected) override {
        DisplayText(x,y,title.c_str(),selected,alpha);
        float origin=pointerLeft+.010f,a=rTextField::AspectWidthMultiplier();
        left=origin+.52f*a;right=origin+1.15f*a;
        const float value=get();
        const float t=std::max(0.f,std::min(1.f,(value-low)/(high-low)));
        const float knob=left+(right-left)*t;
        const float thickness=2.f/sr_screenHeight;
        aaLightRect(left,y-thickness,right,y+thickness,.22f,.28f,.39f,alpha);
        aaLightRect(left,y-thickness,knob,y+thickness,.42f,.57f,.80f,alpha);
        aaLightRect(knob-4.f/sr_screenWidth,y-.012f,knob+4.f/sr_screenWidth,y+.012f,.83f,.90f,.98f,alpha);
        std::ostringstream number;number<<std::fixed<<std::setprecision(precision)<<value;
        rTextField::SetDefaultColor(tColor(.82f,.87f,.95f,alpha));
        ::DisplayTextAutoWidth(right+.055f*a,y,number.str().c_str(),.061f,-1);
        PointerBounds(left-.025f*a,y-.035f,right+.025f*a,y+.035f);
    }
};
#endif
#endif
