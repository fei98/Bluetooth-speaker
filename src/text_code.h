#pragma once
#include "hangul.h"

namespace music {
inline unsigned readScalar(const char *&s){
    unsigned a=uint8_t(*s++);
    if(a<128)return a<32?' ':a;
    if(a<194||a>244)return '?';
    int n=a<224?1:a<240?2:3;
    unsigned code=a&(63>>n);
    for(int j=0;j<n;j++){
        unsigned b=uint8_t(*s);
        if((b&192)!=128)return '?';
        ++s;
        code=(code<<6)|(b&63);
    }
    return code<65536?code:'?';
}
inline unsigned next(const char *&s){
    unsigned cp=readScalar(s);
    // Accept both precomposed Hangul and decomposed modern Jamo sequences.
    if(cp>=0x1100&&cp<=0x1112){
        const char *p=s;
        unsigned v=*p?readScalar(p):0;
        if(v>=0x1161&&v<=0x1175){
            s=p;
            unsigned t=*p?readScalar(p):0;
            if(t>=0x11a8&&t<=0x11c2){s=p;t-=0x11a7;}else t=0;
            return hangul::compose(cp-0x1100,v-0x1161,t);
        }
        return 0x3131+hangul::initialMap[cp-0x1100];
    }
    if(cp>=0x1161&&cp<=0x1175)return 0x314f+cp-0x1161;
    if(cp>=0x11a8&&cp<=0x11c2)return 0x3131+hangul::tailMap[cp-0x11a7];
    if(cp>=0xac00&&cp<=0xd7a3&&(cp-0xac00)%28==0&&*s){
        const char *p=s;
        unsigned t=readScalar(p);
        if(t>=0x11a8&&t<=0x11c2){s=p;cp+=t-0x11a7;}
    }
    return cp;
}
}
