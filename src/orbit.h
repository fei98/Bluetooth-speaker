#pragma once
#include <stdint.h>
#include <math.h>
#include <string.h>
#ifdef ARDUINO_ARCH_ESP32
#include <esp32/rom/miniz.h>
#endif

// The panel adapter copies one RGB565 rectangle before returning.
namespace orbit {
struct Ray { float x,y,q,depth; uint8_t r,g,b; };
#include "../local/orbit.h"
static_assert(sizeof(sky)==480*320*2+1 && sizeof(occlusion)==480*320/8+1,"Invalid background");
static_assert(sizeof(big)==11*68*112+1 && sizeof(small)==11*42*72+1,"Invalid type atlas");

constexpr unsigned cols=30,rows=40;
constexpr int area=16*8;
struct Sample { uint16_t prev,ink; uint8_t offset; };
// Only the main loop draws. The clock and lyrics never need this RAM together.
struct TileData {
    uint16_t heads[cols*rows];
    Sample lights[1600];
};
static union {
    TileData tiles;
#ifdef ARDUINO_ARCH_ESP32
    tinfl_decompressor decoder;
#endif
} workspace;
static auto &heads=workspace.tiles.heads;
static auto &lights=workspace.tiles.lights;
static uint16_t used;
static uint32_t frames,overflows,previous;
static unsigned lastPixels;
static uint8_t digits[6];
static bool synced,btConnected,wifiConnected;
constexpr int statusX=400,iconSize=32;
constexpr uint16_t offlineInk=0x8410,btInk=0x46df,wifiInk=0x4ff6;
static_assert(sizeof(wifiIcon)==iconSize*iconSize+1&&sizeof(btIcon)==sizeof(wifiIcon),"Invalid status masks");
static bool inStatus(int x,int y){
    return x>=statusX&&x<statusX+2*iconSize&&y<iconSize;
}
static int dayPart=-1;
static bool hasCalendar=false;
static uint16_t buffer[480] __attribute__((aligned(4)));

inline uint16_t color(unsigned r,unsigned g,unsigned b){
    return ((r>>3)<<11)|((g>>2)<<5)|(b>>3);
}
inline uint16_t blend(uint16_t a,uint16_t b,unsigned f){
    unsigned v=256-f;
    return ((((a>>11)*v+(b>>11)*f)>>8)<<11) |
           (((((a>>5)&63)*v+((b>>5)&63)*f)>>8)<<5) |
           (((a&31)*v+(b&31)*f)>>8);
}
inline uint16_t brighten(uint16_t a,uint16_t b){
    unsigned r=(a>>11)+(b>>11),g=((a>>5)&63)+((b>>5)&63),blue=(a&31)+(b&31);
    return ((r>31?31:r)<<11)|((g>63?63:g)<<5)|(blue>31?31:blue);
}
static uint8_t coverage(int x,int y){
    if(x<46||x>=430||y<30||y>=142)return 0;
    int row=y-30;
    if(x<182)return big[(digits[x<114?0:1]*112+row)*68+x-(x<114?46:114)];
    if(x<206)return colon[row*24+x-182];
    if(x<342)return big[(digits[x<274?2:3]*112+row)*68+x-(x<274?206:274)];
    if(x<346||y<70)return 0;
    return small[(digits[x<388?4:5]*72+y-70)*42+x-(x<388?346:388)];
}
static uint16_t base(int x,int y){
    int pos=(y*480+x)*2;
    uint16_t c=uint8_t(sky[pos])|(uint16_t(uint8_t(sky[pos+1]))<<8);
    if(!synced && x>=168&&x<312&&y>=4&&y<28)
        return blend(c,0xff0d,uint8_t(hint[(y-4)*144+x-168]));
    if(inStatus(x,y)){
        bool wifi=x<statusX+iconSize;
        int i=y*iconSize+(x-statusX)%iconSize;
        if(wifi?wifiIcon[i]:btIcon[i])
            return wifi?(wifiConnected?wifiInk:offlineInk):(btConnected?btInk:offlineInk);
        // Dim background stars so they cannot look like active indicators.
        return blend(c,0x0865,178);
    }
    if(dayPart>=0&&x>=16&&x<42&&y>=10&&y<24){
        static const uint8_t font[3][7]={
            {14,17,17,31,17,17,17},{30,17,17,30,16,16,16},{17,27,21,21,17,17,17}
        };
        int u=(x-16)/2;
        if(u%7<5&&(font[u<7?dayPart:2][(y-10)/2]&(16>>(u%7))))return 0x77ff;
    }
    uint8_t alpha=coverage(x,y);
    if(alpha==0)return c;
    if(alpha<64)return brighten(c,color(alpha,alpha*3/2,alpha*3));
    if(alpha<128)return blend(c,0x0850,(alpha-64)*3);
    unsigned v=y>44?y-44:0;
    uint16_t ink=x<342?color(255-7*v/8,255-v/3,255):color(131,248,255);
    return blend(0x18b1,ink,(alpha-127)*2);
}
static void patch(int x,int y,int w,int h){
    for(int j=y;j<y+h;++j){
        for(int i=0;i<w;i++)buffer[i]=base(x+i,j);
        panel::blit(x,j,w,1,buffer);
    }
}
static void setDayPart(int part){
    if(part==dayPart)return;
    dayPart=part;
    patch(16,10,26,14);
}
static void timeChanged(int sec,bool full=false){
    bool valid=sec>=0;
    bool old=synced;
    synced=valid;
    if(!full && old!=synced)patch(168,4,144,24);
    const int x[]={46,114,206,274,346,388};
    int v[]={sec/36000,sec/3600%10,sec/600%6,sec/60%10,sec/10%6,sec%10};
    for(int i=0;i<6;i++){
        int next=valid?v[i]:10;
        if(!full && digits[i]==next)continue;
        digits[i]=next;
        if(!full)patch(x[i],i<4?30:70,i<4?68:42,i<4?112:72);
    }
}
static void enter(int sec,bool bt,bool wifi){
    workspace.tiles.heads[0]=0;
    memset(heads,0,sizeof(heads));
    timeChanged(sec,true);
    btConnected=bt;wifiConnected=wifi;
    patch(0,0,480,320);
    previous=0;
}
static void plot(int x,int y,uint16_t c,bool foreground=false){
    if(unsigned(x)>=480 || unsigned(y)>=320)return;
    if(hasCalendar&&y<32&&x>=48&&x<432)return;
    if(dayPart>=0&&x>=16&&x<42&&y>=10&&y<24)return;
    if(inStatus(x,y)||(!synced&&y<28&&x>=168&&x<312))return;
    unsigned i=y*480+x;
    if(!foreground && (occlusion[i>>3]&(128>>(i&7))))return;
    uint8_t cover=coverage(x,y);
    if(cover>=64)return;
    if(used>=sizeof(lights)/sizeof(lights[0])){++overflows;return;}
    unsigned tile=(y/8)*cols+x/16;
    auto &s=lights[used];
    s.prev=heads[tile];
    s.ink=cover?blend(c,0,cover*3):c;
    s.offset=(y%8)*16+x%16;
    heads[tile]=used++;
}
static void starfield(float t){
    for(const auto& ray:rays){
        float p=t*2+ray.q;
        p-=int(p);
        float radius=32+266*p*p*(.7f+.3f*p);
        float scale=p*p*p*ray.depth*8;
        float strength=fminf(1.f,fminf((1.f-p)*11,p*1.5f));
        int n=1+int(scale);
        for(int j=0;j<n;j++){
            float f=strength*(1-j/float(n));
            int x=int(240+ray.x*(radius-j)),y=int(220+ray.y*(radius-j));
            uint16_t c=color(ray.r*f,ray.g*f,ray.b*f);
            plot(x,y,c);
            if(j==0&&ray.depth>4)plot(x,y+1,c);
        }
    }
    // The satellite disappears behind the disk and crosses in front of the rings.
    float a=t*6.2831853f,cs=cosf(a),sn=sinf(a);
    int x=int(248+191*cs),y=int(249+40*sn-49*cs);
    for(int j=-9;j<=9;j++)for(int i=-9;i<=9;i++){
        int rr=i*i+j*j;
        if(rr>81)continue;
        int v=rr<10 || (!i && abs(j)<8) || (!j && abs(i)<6)?255:1100/(rr+6);
        plot(x+i,y+j,color(v,v*95/100,v*81/100),sn>=0);
    }
}
static void update(uint32_t ms,bool bt,bool wifi){
    if(btConnected!=bt){
        btConnected=bt;
        patch(statusX+iconSize,0,iconSize,iconSize);
    }
    if(wifiConnected!=wifi){
        wifiConnected=wifi;
        patch(statusX,0,iconSize,iconSize);
    }
    if(ms-previous<90)return;
    previous=ms;
    // Head 0 is clean, 1 restores a previous tile, 2 and above are linked samples.
    for(auto& h:heads)if(h)h=1;
    used=2;
    starfield((ms%8000)*.000125f);
    lastPixels=0;
    for(unsigned tile=0;tile<cols*rows;tile++){
        auto h=heads[tile];
        if(!h)continue;
        int x=(tile%cols)*16,y=(tile/cols)*8;
        for(int i=0;i<area;i++)buffer[i]=base(x+i%16,y+i/16);
        while(h>=2){
            const auto& s=lights[h];
            buffer[s.offset]=brighten(buffer[s.offset],s.ink);
            h=s.prev;
        }
        if(heads[tile]==1)heads[tile]=0;
        panel::blit(x,y,16,8,buffer);
        lastPixels+=area;
    }
    ++frames;
}
}
