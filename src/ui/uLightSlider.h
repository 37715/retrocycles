// Native, immediately applied pointer/keyboard slider. GPL-2.0-or-later.
#ifndef AA_LIGHT_SLIDER_H
#define AA_LIGHT_SLIDER_H
#if defined(AA_LIGHT_EDITION) && !defined(DEDICATED)
#include "uMenu.h"
#include "rLightTheme.h"
#include "rLightFont.h"
#include "rScreen.h"
#include "rSDL.h"
#include <functional>
#include <sstream>
#include <iomanip>
#include <cmath>
class uLightSlider:public uMenuItem {
    std::string title;float low,high,step,left=0,right=0;int precision;
    std::function<float()> get;std::function<void(float)> set;bool dragging=false;
    void update(float value) {value=std::max(low,std::min(high,value));set(std::round(value/step)*step);}
    void pointer(int px) {float x=2.f*px/sr_screenWidth-1;update(low+(high-low)*std::max(0.f,std::min(1.f,(x-left)/(right-left))));}
public:
    uLightSlider(uMenu* menu,const char* label,const char* help,float minimum,float maximum,float increment,int decimals,
                 std::function<float()> read,std::function<void(float)> write):
        uMenuItem(menu,tOutput(help)),title(label),low(minimum),high(maximum),step(increment),precision(decimals),get(read),set(write) {}
    void LeftRight(int direction) override {update(get()+direction*step);}
    bool CapturesPointer() const override {return dragging;}
    bool Event(SDL_Event& event) override {
        if(event.type==SDL_MOUSEBUTTONDOWN && event.button.button==SDL_BUTTON_LEFT) {
            float x=2.f*event.button.x/sr_screenWidth-1;
            if(x>=left-.025f && x<=right+.025f) {dragging=true;pointer(event.button.x);}
            return true;
        }
        if(event.type==SDL_MOUSEMOTION && dragging) {pointer(event.motion.x);return true;}
        if(event.type==SDL_MOUSEBUTTONUP && event.button.button==SDL_BUTTON_LEFT && dragging) {pointer(event.button.x);dragging=false;return true;}
        return false;
    }
    void Render(REAL x,REAL y,REAL alpha,bool selected) override {
        DisplayText(x,y,title.c_str(),selected,alpha);
        float origin=pointerLeft+.010f,a=rTextField::AspectWidthMultiplier();
        left=origin+.52f*a;right=origin+1.15f*a;
        const float t=std::max(0.f,std::min(1.f,(get()-low)/(high-low))),knob=left+(right-left)*t;
        RenderEnd(true);glDisable(GL_TEXTURE_2D);
        const float thickness=2.f/sr_screenHeight;
        aaLightRect(left,y-thickness,right,y+thickness,.73f,.78f,.83f,alpha);
        aaLightRect(left,y-thickness,knob,y+thickness,.31f,.49f,.74f,alpha);
        aaLightRect(knob-3.f/sr_screenWidth,y-.010f,knob+3.f/sr_screenWidth,y+.010f,.25f,.39f,.68f,alpha);
        std::ostringstream number;number<<std::fixed<<std::setprecision(precision)<<get();
        rTextField::SetDefaultColor(tColor(.135f,.145f,.165f,alpha));
        ::DisplayText(right+.055f*a,y,.025f*a,.05f,number.str().c_str(),-1);
        PointerBounds(left-.025f*a,y-.035f,right+.025f*a,y+.035f);
    }
};
#endif
#endif
