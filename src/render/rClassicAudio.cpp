// Preview 30 audio choices for the original engine. GPL-2.0-or-later.
#if defined(AA_LIGHT_EDITION) && !defined(DEDICATED)
#include "rClassicAudio.h"
#include "rLightSettings.h"
#include "eSound.h"
#include "uMenu.h"
#include "tConfiguration.h"
#include "tException.h"
#include <atomic>
#include <cstring>
#include <memory>
#ifdef AA_TEST_DRIVER
#include <algorithm>
#include <fstream>
#include <sstream>
#include <cstdlib>
#endif

namespace {
int style=0;
std::atomic<bool> modernAudio(true);
// Samples and voices stay alive while the style changes. The audio lock also
// protects Reset/End and the global-player list from the device callback.
struct Feedback {
    eWavData focus{"classic-audio/focus.wav"}, activate{"classic-audio/activate.wav"}, death{"classic-audio/hitmarker.wav"};
    std::unique_ptr<eSoundPlayer> focusVoice,activateVoice,deathVoices[4];
    unsigned next=0;
    void play(std::unique_ptr<eSoundPlayer>& voice,eWavData& wav) {
        if(!voice) {voice.reset(new eSoundPlayer(wav));voice->End();voice->MakeGlobal();}
        voice->Reset();
    }
    void stopDeaths() {for(auto& voice:deathVoices)if(voice)voice->End();}
    void stop() {stopDeaths();if(focusVoice)focusVoice->End();if(activateVoice)activateVoice->End();}
};
Feedback* feedback=nullptr;
// Construct after all global lists, so voices are destroyed before those lists.
Feedback& bank() {static Feedback sound;feedback=&sound;return sound;}
class StyleConfig:public tConfItem<int> {
public:
    StyleConfig():tConfItemBase("RETROCYCLES_SOUND_STYLE"),tConfItem<int>("RETROCYCLES_SOUND_STYLE",style){}
    void ReadVal(std::istream& in) override {tConfItem<int>::ReadVal(in);sr_ClassicSetSoundStyle(style);}
} styleConfig;
class StyleItem:public uMenuItemSelection<int> {
    void current() {select=style;}
public:
    explicit StyleItem(uMenu* menu):uMenuItemSelection<int>(menu,tOutput("sound style"),
        tOutput("modern: preview 30 natural sounds. legacy: original 0.2.9.3.1 sounds."),style) {
        NewChoice("modern","preview 30 natural sounds",0);
        NewChoice("legacy","original 0.2.9.3.1 sounds",1);
        current();
    }
    void LeftRight(int direction) override {
        current();uMenuItemSelection<int>::LeftRight(direction);
        sr_ClassicSetSoundStyle(style);sr_ClassicSaveImportedOverrides();
    }
    void Enter() override {sr_ClassicSetSoundStyle(style?0:1);current();sr_ClassicSaveImportedOverrides();}
    void Render(REAL x,REAL y,REAL alpha=1,bool selected=false) override {current();uMenuItemSelection<int>::Render(x,y,alpha,selected);}
};
}
bool sr_ClassicModernAudio() {return modernAudio.load(std::memory_order_relaxed);}
void sr_ClassicSetSoundStyle(int value) {
    eSoundLocker lock;
    style=value==1?1:0;
    modernAudio.store(style==0,std::memory_order_relaxed);
    if(feedback)feedback->stop();
}
uMenuItem* sr_ClassicSoundStyleItem(uMenu* menu) {return new StyleItem(menu);}
const char* sr_ClassicModernSample(const char* original) {
    if(!std::strcmp(original,"moviesounds/engine.wav"))return "classic-audio/cyclrun.wav";
    if(!std::strcmp(original,"moviesounds/cycturn.wav"))return "classic-audio/turn.wav";
    if(!std::strcmp(original,"sound/expl.wav"))return "classic-audio/scrape.wav";
    if(!std::strcmp(original,"moviesounds/dietron.wav"))return "classic-audio/crash.wav";
    return nullptr;
}
void sr_ClassicMenuSound(bool activate) {
    if(!sr_ClassicModernAudio())return;
    eSoundLocker lock;
    try {auto& sound=bank();sound.play(activate?sound.activateVoice:sound.focusVoice,activate?sound.activate:sound.focus);}
    catch(tException const&) {} // Optional feedback must not interrupt a menu.
}
void sr_ClassicDeathSound() {
    if(!sr_ClassicModernAudio())return;
    eSoundLocker lock;
    try {auto& sound=bank();sound.play(sound.deathVoices[sound.next++%4],sound.death);}
    catch(tException const&) {}
}
void sr_ClassicStopDeathSounds() {eSoundLocker lock;if(feedback)feedback->stopDeaths();}

#ifdef AA_TEST_DRIVER
void aaTestClassicAudio() {
    eSoundLocker lock;
    const int previous=style;
    const bool previousMute=sr_RetroMuted();
    bool ok=true;
    const char* originals[]={"moviesounds/engine.wav","moviesounds/cycturn.wav","sound/expl.wav","moviesounds/dietron.wav"};
    const char* legacyFiles[]={"sound/cyclrun.wav","sound/expl.wav","sound/expl.wav","sound/expl.wav"};
    short actual[256]={},expected[256]={},modernPCM[256]={};
    for(int sample=0;sample<4;++sample) {
        eWavData routed(originals[sample],legacyFiles[sample]);
        eWavData modern(sr_ClassicModernSample(originals[sample])),legacy(legacyFiles[sample]);
        routed.Load();modern.Load();legacy.Load();
        for(int mode=0;mode<2;++mode) {
            sr_ClassicSetSoundStyle(mode);
            eAudioPos actualPos,expectedPos;
            std::memset(actual,0,sizeof(actual));std::memset(expected,0,sizeof(expected));
            routed.Mix(reinterpret_cast<Uint8*>(actual),sizeof(actual),actualPos,.2,.2,1,true);
            (mode?legacy:modern).Mix(reinterpret_cast<Uint8*>(expected),sizeof(expected),expectedPos,.2,.2,1,true);
            ok=ok && std::memcmp(actual,expected,sizeof(actual))==0;
            ok=ok && std::any_of(actual,actual+256,[](short value){return value!=0;});
            if(!mode)std::memcpy(modernPCM,actual,sizeof(actual));
            else ok=ok && std::memcmp(actual,modernPCM,sizeof(actual))!=0;
            sr_RetroSetMuted(true);sr_RetroFilterAudio(reinterpret_cast<Uint8*>(actual),sizeof(actual));
            ok=ok && std::all_of(actual,actual+256,[](short value){return value==0;});
            sr_RetroSetMuted(false);
        }
    }
    // A live looping voice switches repeatedly without freeing either bank.
    eWavData routed("moviesounds/engine.wav","sound/cyclrun.wav");
    eSoundPlayer live(routed,true);
    for(int i=0;i<200;++i) {
        sr_ClassicSetSoundStyle(i%2);
        std::memset(actual,0,sizeof(actual));
        ok=live.Mix(reinterpret_cast<Uint8*>(actual),sizeof(actual),0,.2,.2,1) && ok;
    }
    sr_ClassicSetSoundStyle(0);sr_ClassicMenuSound(false);sr_ClassicMenuSound(true);
    for(int i=0;i<6;++i)sr_ClassicDeathSound();
    ok=ok && feedback && feedback->focusVoice && feedback->activateVoice;
    if(feedback)for(auto& voice:feedback->deathVoices)ok=ok && bool(voice);
    sr_ClassicSetSoundStyle(1);
    if(feedback) {
        for(auto& voice:feedback->deathVoices)if(voice)
            ok=!voice->Mix(reinterpret_cast<Uint8*>(actual),sizeof(actual),0,.2,.2,1) && ok;
        if(feedback->focusVoice)ok=!feedback->focusVoice->Mix(reinterpret_cast<Uint8*>(actual),sizeof(actual),0,.2,.2,1) && ok;
        if(feedback->activateVoice)ok=!feedback->activateVoice->Mix(reinterpret_cast<Uint8*>(actual),sizeof(actual),0,.2,.2,1) && ok;
    }
    std::istringstream legacyConfig("1");styleConfig.ReadVal(legacyConfig);ok=ok && !sr_ClassicModernAudio();
    std::istringstream modernConfig("0");styleConfig.ReadVal(modernConfig);ok=ok && sr_ClassicModernAudio();
    sr_ClassicSetSoundStyle(previous);sr_RetroSetMuted(previousMute);
    std::ofstream("audio-style-checks.txt")<<(ok?"PASS":"FAIL")<<": exact engine/turn/scrape/crash PCM, distinct banks, live-loop switching, four death voices, legacy feedback stop, independent mute, config reload.\n";
    if(!ok)std::exit(107);
}
#endif
#endif
