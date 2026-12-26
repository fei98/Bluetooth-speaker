// Render decoded test blocks through the firmware photo and lyrics compositor.
#define CONTROL_CHECK
#include "screen_check.cpp"
#include <atomic>
#include "../src/album_store.h"
namespace music {
#include "../src/music_line.h"
using Row=LineLayout;
static void enter(){abort();}
}
static uint32_t timeNow=3000;
static uint32_t millis(){return timeNow;}
struct {int getFreeHeap(){return 0;}} ESP;
struct {void printf(const char*,...){} } Serial;
namespace prefs {
static const char *deviceName="Pixel Bakery";
struct {bool lyrics=true;} opts;
}
#include "../src/captions.h"
namespace media {
static unsigned duration=180000,position=75000;
}
namespace speaker {static std::atomic<int> peak{540};}
namespace albums {
struct {
    bool ready=true;
    Index index={};
    int count(){return 2;}
    bool check(Photo){return true;}
} store;
static uint8_t rgba[320][480][4];
static bool decode(Photo,void(*paint)(const uint8_t*,int,int,int,int)){
    uint8_t tile[16*16*3];
    for(int y=0;y<320;y+=16)for(int x=0;x<480;x+=16){
        for(int r=0;r<16;r++)for(int c=0;c<16;c++)
            memcpy(tile+(r*16+c)*3,rgba[y+r][x+c],3);
        paint(tile,x,y,16,16);
    }
    return true;
}
}
#include "../src/album_player.h"
int main(){
    openAtlas();
    FILE *f=fopen("local/album-check/sample.rgba","rb");assert(f);
    assert(fread(albums::rgba,sizeof(albums::rgba),1,f)==1);fclose(f);
    albums::store.index.interval=10;
    media::Field fields[3]={{"像素小店的午后",1},{"相册预览",1},{}};
    assert(media::captions.accept(timeNow,fields,3,false,false));
    assert(gallery::musicPage(true,true,"17:46"));
    dump("menu-album");
    strcpy(fields[0].text,"안녕하세요 · 你好");
    strcpy(fields[1].text,"한글 표시 테스트");
    assert(media::captions.accept(timeNow,fields,3,false,false));
    assert(gallery::musicPage(false,true,"17:46"));
    dump("menu-korean-album");
    uint16_t pixel=panel::lcd[95][200];
    assert(panel::lcd[308][94]==0x77fa);
    media::Field gap[3]={};
    assert(!media::captions.accept(timeNow,gap,0,true,false));
    assert(!media::captions.expire(timeNow+1999));
    timeNow+=2000;
    assert(media::captions.expire(timeNow));
    assert(gallery::musicPage(false,true,"17:46"));
    assert(panel::lcd[308][94]==0x77fa);
    for(size_t k=0;k<sizeof(music::rowBits);k++)assert(gallery::mask[k]==0);
    strcpy(fields[0].text,"一二三四五六七八九十一二三四五六七八九十一二三四五六七八九十一二三四五");
    assert(media::captions.accept(timeNow,fields,1,false,false));
    assert(gallery::musicPage(false,true,"17:46")&&gallery::more);
    timeNow+=3400;
    assert(gallery::musicPage(false,false,"17:46")&&!gallery::more);
    assert(panel::lcd[95][200]==pixel);
    timeNow+=6800;
    assert(gallery::musicPage(false,false,"17:46")&&gallery::frame==1);
    assert(panel::lcd[308][94]==0x77fa);
    media::position=0;assert(gallery::musicPage(false,false,"17:46"));
    assert(panel::lcd[308][94]==0x2949);
    media::position=media::duration;assert(gallery::musicPage(false,false,"17:46"));
    assert(panel::lcd[308][403]==0x77fa);
    fclose(music::atlas);
    puts("PASS: photo, captions, pagination and slideshow");
}
