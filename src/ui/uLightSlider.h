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
#include <locale>
class uLightSlider:public uMenuItem {
    std::string title;
    float low,high,step,left=0,right=0,valueLeft=0,valueRight=0,rowY=0;
    int precision;
    std::function<float()> get;
    std::function<void(float)> set;
    bool dragging=false;
    bool editing=false,replaceText=false,invalid=false;
    int finishingKey=-1;
    std::string input;
    std::size_t cursor=0;

    std::string formatted(float value) const {
        std::ostringstream number;number.imbue(std::locale::classic());
        number<<std::fixed<<std::setprecision(precision)<<value;
        return number.str();
    }
    void finishEdit() {
        std::istringstream stream(input);stream.imbue(std::locale::classic());
        float value=0;
        if(!(stream>>value) || !std::isfinite(value) || value<low || value>high) {invalid=true;return;}
        stream>>std::ws;
        if(!stream.eof()) {invalid=true;return;}
        set(value);editing=false;invalid=false;
    }

    void update(float value) {
        value=std::max(low,std::min(high,value));
        value=low+std::round((value-low)/step)*step;
        set(std::max(low,std::min(high,value)));
    }
    void pointer(float x) {update(low+(high-low)*(x-left)/(right-left));}
public:
    uLightSlider(uMenu* menu,const char* label,const char* help,float minimum,float maximum,float increment,int decimals,
                 std::function<float()> read,std::function<void(float)> write):
        uMenuItem(menu,tOutput((std::string(help)+" click the value or press enter to type; enter saves, escape cancels.").c_str())),
        title(label),low(minimum),high(maximum),step(increment),precision(decimals),
        get(std::move(read)),set(std::move(write)) {}
    void LeftRight(int direction) override {update(get()+direction*step);}
    void Enter() override {
        if(editing) {finishEdit();return;}
        dragging=false;editing=true;invalid=false;replaceText=true;
        input=formatted(get());cursor=input.size();
    }
    bool CapturesPointer() const override {return dragging || editing;}
    bool Event(SDL_Event& event) override {
        // The menu synthesizes repeated keydowns. A held finishing key must not
        // reopen the editor or turn an edit cancellation into a menu exit.
        if((event.type==SDL_KEYDOWN || event.type==SDL_KEYUP) && event.key.keysym.sym==finishingKey) {
            if(event.type==SDL_KEYUP)finishingKey=-1;
            return true;
        }
        if(editing && (event.type==SDL_KEYDOWN || event.type==SDL_KEYUP)) {
            // Text and releases stay inside this editor, including keys bound to driving.
            if(event.type==SDL_KEYUP)return true;
            const SDL_keysym& key=event.key.keysym;
            if(key.sym==SDLK_ESCAPE) {editing=false;invalid=false;finishingKey=key.sym;return true;}
            if(key.sym==SDLK_RETURN || key.sym==SDLK_KP_ENTER) {
                finishEdit();if(!editing)finishingKey=key.sym;return true;
            }
            if((key.mod&KMOD_CTRL) && key.sym==SDLK_a) {replaceText=true;return true;}
            if(key.sym==SDLK_LEFT || key.sym==SDLK_RIGHT || key.sym==SDLK_HOME || key.sym==SDLK_END) {
                if(key.sym==SDLK_HOME)cursor=0;
                else if(key.sym==SDLK_END)cursor=input.size();
                else if(key.sym==SDLK_LEFT) {if(replaceText)cursor=0;else if(cursor) --cursor;}
                else {if(replaceText)cursor=input.size();else if(cursor<input.size()) ++cursor;}
                replaceText=false;return true;
            }
            if(key.sym==SDLK_BACKSPACE || key.sym==SDLK_DELETE) {
                if(replaceText) {input.clear();cursor=0;}
                else if(key.sym==SDLK_BACKSPACE && cursor)input.erase(--cursor,1);
                else if(key.sym==SDLK_DELETE && cursor<input.size())input.erase(cursor,1);
                replaceText=false;invalid=false;return true;
            }
            if(!(key.mod&(KMOD_CTRL|KMOD_ALT|KMOD_META)) && key.unicode>=32 && key.unicode<127) {
                if(replaceText) {input.clear();cursor=0;replaceText=false;}
                if(input.size()<24)input.insert(cursor++,1,static_cast<char>(key.unicode));
                invalid=false;
            }
            return true;
        }
        if(event.type==SDL_MOUSEBUTTONDOWN && event.button.button==SDL_BUTTON_LEFT) {
            const float x=2.f*event.button.x/sr_screenWidth-1;
            const float y=1-2.f*event.button.y/sr_screenHeight;
            if(x>=valueLeft && x<=valueRight && std::abs(y-rowY)<=.035f) {
                if(!editing)Enter();
                return true;
            }
            if(editing) {
                editing=false;invalid=false;
                if(std::abs(y-rowY)>.035f || x<left-.025f || x>right+.025f)return true;
            }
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
        valueLeft=right+.035f*a;valueRight=valueLeft+.27f*a;rowY=y;
        const float value=get();
        const float t=std::max(0.f,std::min(1.f,(value-low)/(high-low)));
        const float knob=left+(right-left)*t;
        const float thickness=2.f/sr_screenHeight;
        aaLightRect(left,y-thickness,right,y+thickness,.22f,.28f,.39f,alpha);
        aaLightRect(left,y-thickness,knob,y+thickness,.42f,.57f,.80f,alpha);
        aaLightRect(knob-4.f/sr_screenWidth,y-.012f,knob+4.f/sr_screenWidth,y+.012f,.83f,.90f,.98f,alpha);
        if(editing)aaLightRect(valueLeft,y-.032f,valueRight,y+.032f,
            invalid?.32f:.13f,invalid?.09f:.19f,invalid?.10f:.29f,alpha);
        rTextField::SetDefaultColor(tColor(invalid?1.f:.82f,invalid?.48f:.87f,invalid?.48f:.95f,alpha));
        std::string shown=editing?input:formatted(value);
        if(editing)shown.insert(cursor,"|");
        float textHeight=editing?.049f:.061f;
        sr_LightFitText(shown.c_str(),textHeight,valueRight-valueLeft-.025f*a,false);
        ::DisplayTextAutoWidth(right+.055f*a,y,shown.c_str(),textHeight,-1);
        PointerBounds(left-.025f*a,y-.035f,valueRight,y+.035f);
    }
};
#endif
#endif
