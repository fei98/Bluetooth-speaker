#pragma once
#include <stdint.h>

// Driven by the audio task. UI redraw latency must not change the timing.
struct MusicGate {
    uint32_t previous=0, quietSince=0, activeMs=0;
    bool sound=false,visible=false,started=false;
    bool tick(uint32_t now,bool connected,bool audio,bool enabled){
        if(!connected||!enabled){
            *this=MusicGate{};
            return false;
        }
        if(!started){started=true;previous=quietSince=now;}
        if(sound){
            if(activeMs<1500)activeMs+=now-previous;
            if(!audio)quietSince=now;
        }else{
            uint32_t silence=now-quietSince;
            if(silence>=350)activeMs=0;
            if(silence>=1800)visible=false;
        }
        sound=audio;
        previous=now;
        if(audio&&activeMs>=1500)visible=true;
        return visible;
    }
};

// Half-width units. Keep the two lines close in length without clipping wide glyphs.
inline int lyricLimit(int units){
    return units<=28||units>54?28:((units+3)/4)*2;
}

// Keep the existing 20% output ceiling and provide finer control at the bottom.
inline int gainTarget(int level){
    return level*(40+level*60/100);
}
inline int dialVolume(int level,int turns){
    while(turns>0&&level<100){level+=level<20?1:2;--turns;}
    while(turns<0&&level>0){level-=level<=20?1:2;++turns;}
    return level>100?100:level;
}
