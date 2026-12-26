#pragma once
#include <stdint.h>

namespace musicMode {
// Keep the existing numeric IDs for the default page, simple view, clock and album.
enum : uint8_t { Vinyl=0, Simple=1, Clock=2, Album=3, Cat=4 };
inline uint8_t next(uint8_t current,bool hasPhotos){
    switch(current){
        case Vinyl:return Cat;
        case Cat:return Simple;
        case Simple:return Clock;
        case Clock:return hasPhotos?Album:Vinyl;
        default:return Vinyl;
    }
}
inline const char *title(uint8_t mode){
    switch(mode){
        case Cat:return "小猫动画";
        case Simple:return "简洁音乐";
        case Clock:return "保持时钟";
        case Album:return "全屏相册";
        default:return "琥珀黑胶";
    }
}
}
