// Test-only: include from smoke.cpp and call aaTestStereoAudio15() after
// se_SoundInit(). Exercises the real loader/mixer without emitting test audio.
#ifndef DETACHED_AUDIO15_TEST_H
#define DETACHED_AUDIO15_TEST_H

#include "eSound.h"
#include "tDirectories.h"
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <fstream>
#include <string>
#include <vector>

static void aaAudio15Require(bool condition, const char* name, const char* check,
                             std::ofstream& report) {
    if(condition) return;
    report<<"FAIL: "<<name<<": "<<check<<std::endl;
    std::_Exit(179);
}

static void aaTestStereoAudio15() {
    std::ofstream report("ui15-stereo-audio.txt");
    aaAudio15Require(SDL_GetAudioStatus()!=SDL_AUDIO_STOPPED,"device","audio must be initialized",report);
    const char* names[]={"focus","activate","turn","crash","scrape","cyclrun"};
    eSoundLocker lock;
    for(const char* name:names) {
        std::string relative=std::string("sound/")+name+".wav";
        tString resolved=tDirectories::Data().GetReadPath(relative.c_str());
        SDL_AudioSpec spec={};Uint8* raw=nullptr;Uint32 bytes=0;
        SDL_RWops* input=SDL_RWFromFile(resolved,"rb");
        aaAudio15Require(input!=nullptr,name,"staged asset exists",report);
        aaAudio15Require(SDL_LoadWAV_RW(input,1,&spec,&raw,&bytes)!=nullptr,name,"SDL WAV decode",report);
        aaAudio15Require(spec.channels==2 && spec.format==AUDIO_S16SYS && spec.freq==44100,
                         name,"stereo 16-bit 44100 Hz PCM",report);
        const Uint32 sourceFrames=bytes/4;
        aaAudio15Require(sourceFrames>1000,name,"nonempty PCM",report);
        SDL_FreeWAV(raw);

        eWavData wav(relative.c_str());wav.Load();eAudioPos position;
        const bool propulsion=std::string(name)=="cyclrun";
        const REAL speed=std::string(name)=="scrape"?4:1;
        double energy[2]={0,0},difference=0,peak=0;bool ended=false;
        unsigned blocks=0;
        // Repeated 512-frame callbacks exercise position carry and resampling.
        // The upper bound accommodates all assets at audio device rates up to
        // 192 kHz and fails a non-advancing voice instead of hanging the smoke.
        while(!ended && blocks++<1024) {
            short output[1024]={};
            ended=wav.Mix(reinterpret_cast<Uint8*>(output),sizeof(output),position,.25,.25,speed,false);
            for(unsigned frame=0;frame<512;++frame) {
                double left=output[frame*2]/32768.,right=output[frame*2+1]/32768.;
                energy[0]+=left*left;energy[1]+=right*right;
                difference+=(left-right)*(left-right);
                peak=std::max(peak,std::max(std::abs(left),std::abs(right)));
            }
        }
        aaAudio15Require(ended,name,"one-shot reaches end",report);
        aaAudio15Require(std::isfinite(energy[0]) && std::isfinite(energy[1]) && energy[0]>.00001 && energy[1]>.00001,
                         name,"nonzero finite left and right output",report);
        aaAudio15Require(difference/(energy[0]+energy[1])>.005,name,"real stereo detail survives the mixer",report);
        aaAudio15Require(peak<.225,name,"mixer output retains source headroom at 0.25 gain",report);

        // Source width must still obey the game's conventional directional
        // volume controls: silence each output independently, through Mix.
        for(int muted=0;muted<2;++muted) {
            short output[4096]={};eAudioPos panPosition;
            wav.Mix(reinterpret_cast<Uint8*>(output),sizeof(output),panPosition,
                    muted==1?0:.25,muted==0?0:.25,speed,false);
            long long silent=0,audible=0;
            for(unsigned frame=0;frame<2048;++frame) {
                silent+=std::abs(int(output[frame*2+muted]));
                audible+=std::abs(int(output[frame*2+1-muted]));
            }
            aaAudio15Require(silent==0 && audible>0,name,"positional gains route to the requested output",report);
        }

        if(propulsion) {
            // Begin just before the wrap and use one-frame callbacks to locate
            // the actual seam even when the device resamples at another rate.
            eAudioPos seamPosition;seamPosition.pos=sourceFrames-16;
            short previous[2]={};bool havePrevious=false,crossed=false;
            double largestSeam=0;
            for(unsigned frame=0;frame<256;++frame) {
                short sample[2]={};Uint32 before=seamPosition.pos;
                bool stopped=wav.Mix(reinterpret_cast<Uint8*>(sample),sizeof(sample),seamPosition,.25,.25,1,true);
                aaAudio15Require(!stopped,name,"loop voice remains active",report);
                if(havePrevious && before<16) {
                    for(int channel=0;channel<2;++channel)
                        largestSeam=std::max(largestSeam,std::abs(int(sample[channel])-int(previous[channel]))/32768.);
                }
                if(seamPosition.pos<before) crossed=true;
                previous[0]=sample[0];previous[1]=sample[1];havePrevious=true;
            }
            aaAudio15Require(crossed && largestSeam<.02,name,"loop wraps without a discontinuity in either channel",report);
            report<<name<<": loop seam peak step="<<largestSeam<<"; ";
        }
        report<<name<<": PASS; peak="<<peak<<", stereo difference ratio="<<difference/(energy[0]+energy[1])
              <<", positional gains verified"<<std::endl;
    }
    report<<"PASS: six staged stereo WAVs decoded and mixed; panning and propulsion wrap verified."<<std::endl;
}

#endif
