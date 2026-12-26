#pragma once
#include <stdint.h>
#include <stddef.h>
#include <string.h>

namespace media {
constexpr size_t capacity=384;
struct Field {
    char text[capacity];
    uint32_t revision;
};

// Normalize empty AVRCP payloads, including ideographic spaces and zero-width padding.
inline bool blankText(const uint8_t *p,size_t n){
    while(n){
        size_t skip=0;
        if(*p<=32)skip=1;
        else if(n>=2&&p[0]==0xc2&&p[1]==0xa0)skip=2;
        else if(n>=3&&((p[0]==0xe3&&p[1]==0x80&&p[2]==0x80)||
                     (p[0]==0xe2&&p[1]==0x80&&p[2]>=0x80&&p[2]<=0x8b)||
                     (p[0]==0xef&&p[1]==0xbb&&p[2]==0xbf)))skip=3;
        if(!skip)return false;
        n-=skip;p+=skip;
    }
    return true;
}

struct Captions {
    Field shown[3]={};
    int focus=0;
    bool holding=false;
    uint32_t gapStart=0,changedAt[3]={};
    uint8_t seen=0;
    // Compare consecutive nonempty samples without retaining another text buffer.
    struct History {
        uint32_t tag=0,at=0;
        bool valid=false;
        bool changed(uint32_t now,const char *text){
            if(!*text)return false;
            uint32_t value=5381;
            for(auto s=text;*s;++s)value=value*33u+uint8_t(*s);
            bool dynamic=valid&&value!=tag&&now-at>=600&&now-at<16000;
            if(!valid||value!=tag||now-at>=16000)at=now;
            tag=value;valid=true;
            return dynamic;
        }
    } alternate[2];

    const char *primary()const{return shown[focus].text;}
    const char *secondary()const{
        const char *s=shown[focus==0?1:0].text;
        return *primary()&&strcmp(s,primary())?s:"";
    }
    bool clear(){
        bool dirty=*primary()!=0;
        for(auto &f:shown)f.text[0]=0;
        focus=0;holding=false;seen=0;
        return dirty;
    }
    bool expire(uint32_t now){
        if(!holding||now-gapStart<2000u)return false;
        return clear();
    }
    // Some players send a track notification for each lyric line.
    // Avoid promoting fixed artist and album fields during a lyric gap.
    bool accept(uint32_t now,const Field (&incoming)[3],uint8_t changed,bool boundary,bool hard){
        if(hard){alternate[0]={};alternate[1]={};}
        bool dirty=hard&&clear();
        if(boundary)seen=0;
        int next=boundary?0:focus;
        if(!incoming[0].text[0]){
            // A single artist or album in a partial response is insufficient.
            bool artist=(changed&2)&&alternate[0].changed(now,incoming[1].text);
            bool album=(changed&4)&&alternate[1].changed(now,incoming[2].text);
            if(artist!=album)next=artist?1:2;
            else if(boundary||shown[0].text[0]||holding)next=0;
        }else if(changed&1){
            alternate[0]={};alternate[1]={};
            next=0;
        }
        else if(!holding&&incoming[0].text[0]&&(changed==2||changed==4)){
            // Preserve support for a changing lyric field under a fixed title.
            for(int i=1;i<3;i++){
                if((changed&(1<<i))&&(seen&(1<<i))&&now-changedAt[i]<16000u&&
                   incoming[i].text[0]&&now-changedAt[0]>=750u)next=i;
            }
        }
        for(int i=0;i<3;++i)if(changed&(1<<i)){
            changedAt[i]=now;seen|=1<<i;
        }
        if(!incoming[next].text[0]){
            if(!holding&&*primary()){gapStart=now;holding=true;}
            return expire(now)||dirty;
        }
        holding=false;
        if(strcmp(primary(),incoming[next].text)||
           strcmp(shown[focus==0?1:0].text,incoming[next==0?1:0].text))dirty=true;
        focus=next;
        memcpy(shown,incoming,sizeof(shown));
        return dirty;
    }
};
static Captions captions;
}
