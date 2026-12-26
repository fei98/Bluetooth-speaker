#pragma once
#include <algorithm>
#include <math.h>
#include <stdint.h>

// The deck is drawn once, then only the rotating label and VU columns change.
namespace vinyl {
constexpr int cx=240,cy=91,columns=22;
constexpr uint16_t paper=0x1082,ivory=0xff59,amber=0xfe70;
static uint32_t lastMs,phaseMs,frames;
static uint8_t heights[2][columns];
static float envelope;

static uint16_t brass(int strength){
    return orbit::blend(0x7a86,ivory,std::min(256,std::max(0,strength)));
}
static uint16_t wood(int x,int y){
    int dx=x-cx,dy=y-cy;
    int distance=dx*dx+2*dy*dy;
    int light=232*12500/(12500+distance);
    int grain=(y*73+y*y*13)%9;
    uint16_t c=orbit::blend(0x0863,0x9a85,light+grain);
    return y>175?orbit::blend(c,paper,(y-175)*32):c;
}
static uint16_t deckPixel(int x,int y){
    int u=abs(x-cx),v=abs(y-cy);
    uint16_t color=wood(x,y);
    if(v==52&&u>=122&&u<=198&&abs(u-139)>4)return brass(42);
    if(v>=20&&v<52&&u==70+v)return brass(42);
    if(abs(u-139)+abs(v-52)<=4)return amber;
    if(v<=12&&(u==208||u==216||u==224))return brass(94);
    if(v==0&&u>=109&&u<=211)return brass(31);
    return color;
}
// Highlights follow the two fixed light sources above the platter.
static uint16_t groove(int x,int y,int rr){
    if(rr<32*32)return rr<=31*31?amber:0x1062;
    float inv=1.f/rr;
    float a=.51f*x-.86f*y,b=.98f*x+.21f*y;
    float broad=a*a*inv,narrow=b*b*inv;
    if(rr>83*83)return brass(30+int(broad*208));
    float shine=broad*broad*broad*broad+.55f*narrow*narrow;
    if(rr>80*80)return orbit::blend(0x10a4,0x7309,int(shine*200));
    if(rr<35*35)return 0x0842;
    float r=sqrtf(float(rr));
    if(fabsf(r-79)<.55f)return 0x9389;
    if(fabsf(r-71)<.68f||fabsf(r-60)<.68f||fabsf(r-49)<.68f||fabsf(r-39)<.68f)return 0x0842;
    float stripe=cosf(2.2f*r);
    int value=int(23+12*stripe+shine*(55+14*stripe));
    return orbit::color(value+1,value+3,value+10);
}
static void armRow(uint16_t *line,int y){
    int dy=y-28;
    if(abs(dy)<=14){
        for(int x=-14;x<=14;x++){
            int r=x*x+dy*dy;
            if(r<=196)line[338+x]=r>144?0xb48c:r>81?paper:r>36?amber:r>9?0x82e8:ivory;
        }
    }
    if(y<28||y>126)return;
    if(y<=119){
        int mid=y<=68?343-(y-28)*29/40:y<=104?314-(y-68)*6/36:308-(y-104)*17/15;
        for(int j=-2;j<=6;j++)
            line[mid+j]=j>3?0x0863:j>1?0x9368:j==0?0xfffd:amber;
    }
    if(y>=108){
        int x=297-(y-113);
        int radius=std::min(7,1+std::min(y-108,126-y)*2);
        for(int j=-radius;j<=radius;j++)line[x+j]=abs(j)==2?amber:0x1063;
    }
}
static void label(float angle){
    float co=cosf(angle),si=sinf(angle);
    for(int y=-29;y<=29;y++){
        int half=int(sqrtf(float(29*29-y*y)));
        for(int x=-half;x<=half;x++){
            int rr=x*x+y*y;
            float along=x*co+y*si,across=y*co-x*si;
            uint16_t c=0x8944;
            if(rr<25*25)c=orbit::blend(0x89c5,0xf408,128+int(along*5));
            if(rr>=22*22&&rr<23*23)c=amber;
            if(rr>7*7&&rr<20*20){
                // cos(6a) from cos(2a), avoiding per-pixel trigonometry.
                float t=2.f*along*along/rr-1.f;
                float petal=12.5f+5.5f*t*(4*t*t-3);
                if(fabsf(sqrtf(float(rr))-petal)<1.1f)c=ivory;
            }
            if(rr<=36)c=rr>9?0x3923:rr>1?amber:0xffff;
            if(fabsf(along-26)+fabsf(across)<2.3f)c=0xffff;
            orbit::buffer[x+half]=c;
        }
        panel::blit(cx-half,cy+y,2*half+1,1,orbit::buffer);
    }
}
static void bars(){
    for(int side=0;side<2;side++){
        for(int i=0;i<columns;i++){
            int x=cx+(side?1:-1)*(101+i*5);
            float wave=phaseMs*.0062831853f+(side?1:-1)*i*.49f;
            float shape=sinf((i+1)*.131f)*(.68f+.23f*cosf(wave)+.09f*sinf(wave*2.f));
            int h=1+int(35*envelope*shape);
            int old=heights[side][i];
            if(old==h)continue;
            int extent=std::max(old,h)+4;
            for(int j=-extent;j<=extent;j++){
                int a=abs(j),idx=(j+extent)*2;
                auto c=deckPixel(x,cy+j);
                orbit::buffer[idx]=a<=h?orbit::blend(ivory,0xfc89,a*6):a==h+4?0xce2f:c;
                orbit::buffer[idx+1]=a<=h?amber:deckPixel(x+1,cy+j);
            }
            panel::blit(x,cy-extent,2,extent*2+1,orbit::buffer);
            heights[side][i]=h;
        }
    }
}
static void glints(){
    // Rebuild only these small patches so the fine brass inlay remains intact.
    static const uint16_t marks[][2]={
        {39,159},{55,151},{80,164},{89,144},{120,156},{142,141},
        {344,159},{368,166},{394,153},{420,162},{431,147},{448,154}
    };
    int i=0;
    for(auto &m:marks){
        float wave=.5f+.5f*sinf(phaseMs*.00157079633f*(1+i%2)+i*2.73f);
        int strength=40+int(200*wave);
        for(int j=0;j<8;j++)for(int k=0;k<8;k++){
            int dx=abs(k-3),dy=abs(j-3);
            int f=strength/(1+dx*dx+dy*dy);
            if(!dx||!dy)f=std::max(f,strength-(dx+dy)*(i%3==2?60:95));
            uint16_t base=deckPixel(m[0]+k-3,m[1]+j-3);
            orbit::buffer[j*8+k]=orbit::blend(base,ivory,f);
        }
        panel::blit(m[0]-3,m[1]-3,8,8,orbit::buffer);
        ++i;
    }
}
static void start(){
    for(int y=0;y<184;y++){
        int dy=y-cy;
        for(int x=0;x<480;x++){
            int dx=x-cx,r=dx*dx+dy*dy;
            orbit::buffer[x]=r<=7330?groove(dx,dy,r):deckPixel(x,y);
        }
        armRow(orbit::buffer,y);
        panel::blit(0,y,480,1,orbit::buffer);
    }
    panel::rect(0,184,480,136,paper);
    std::fill_n(heights[0],columns,0);
    std::fill_n(heights[1],columns,0);
    envelope=0;
    phaseMs=0;
    label(0);
    bars();
    glints();
}
static void update(uint32_t now,unsigned peak,bool playing){
    uint32_t elapsed=now-lastMs;
    lastMs=now;
    if(playing)phaseMs=(phaseMs+elapsed%4000)%4000;
    float target=playing?std::min(1.f,sqrtf(float(peak))*.028f):0.f;
    envelope+=(target-envelope)*(target>envelope?.78f:.32f);
    if(playing){label(phaseMs*.00157079633f);glints();}
    bars();
    ++frames;
}
}
