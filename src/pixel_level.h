#pragma once
#include <stdint.h>

// Scale channels independently so dimming cannot carry bits between RGB565 fields.
struct PixelLevel {
    uint8_t level=100;
    uint8_t rb[32]={},green[64]={};
    bool set(int percent){
        if(percent<5)percent=5;
        if(percent>100)percent=100;
        if(level==percent)return false;
        level=percent;
        for(int i=0;i<64;i++){
            green[i]=(i*level+50)/100;
            if(i<32)rb[i]=green[i];
        }
        return true;
    }
    uint16_t apply(uint16_t pixel)const{
        if(level==100)return pixel;
        return (uint16_t(rb[pixel>>11])<<11)|
               (uint16_t(green[(pixel>>5)&63])<<5)|rb[pixel&31];
    }
};
