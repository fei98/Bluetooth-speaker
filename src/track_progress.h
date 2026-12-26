#pragma once
#include <stdint.h>
namespace media {
struct TrackProgress {
    static constexpr uint32_t unknown=0xffffffffu;
    uint32_t duration=0,position=unknown;
    uint32_t waitingSince=0;
    bool waiting=false,haveLength=false;
    void clear(){*this=TrackProgress{};}
    void boundary(uint32_t now){
        // A new lyric can trigger the same notification as a song change.
        if(!waiting){waiting=true;waitingSince=now;haveLength=false;}
    }
    void setDuration(uint32_t value){
        if(!value||value==unknown)return;
        // If the new length arrived first, the previous position belongs to the old song.
        if(waiting&&duration&&value!=duration)position=unknown;
        duration=value;
        haveLength=true;
    }
    void setPosition(uint32_t value){
        if(value==unknown)return;
        position=value;
        waiting=false;
    }
    void expire(uint32_t now){
        // Bound stale progress when a new source supplies no position notifications.
        if(waiting&&int32_t(now-waitingSince)>=5000){
            if(!haveLength)duration=0;
            position=unknown;
            waiting=false;
        }
    }
    bool valid()const{return duration&&position<=duration;}
};
}
