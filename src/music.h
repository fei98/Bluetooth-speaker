#pragma once
#include <esp32/rom/miniz.h>

namespace music {
#include "../local/glyphs.h"
#include "../local/dance.h"
static_assert(sizeof(blockOffsets)/4==(sizeof(codes)/2+7)/8+1,"Invalid font");
static_assert(sizeof(poseOffsets)/sizeof(poseOffsets[0])==48,"Invalid pose count");
constexpr uint16_t bg=0x20c6,mainInk=0xff32,detailInk=0x7f3a;
static uint16_t line[480] __attribute__((aligned(4)));
static void start(int x,int y,int w,int h){
    uint8_t col[]={uint8_t(x>>8),uint8_t(x),uint8_t((x+w-1)>>8),uint8_t(x+w-1)};
    uint8_t row[]={uint8_t(y>>8),uint8_t(y),uint8_t((y+h-1)>>8),uint8_t(y+h-1)};
    panel::command(0x2a,col,4);
    panel::command(0x2b,row,4);
    digitalWrite(panel::CS,LOW);
    digitalWrite(panel::DC,LOW);
    SPI.write(0x2c);
    digitalWrite(panel::DC,HIGH);
}
static void finish(){digitalWrite(panel::CS,HIGH);}
static uint16_t findGlyph(uint16_t code){
    constexpr size_t total=sizeof(codes)/sizeof(codes[0]);
    auto it=std::lower_bound(codes,codes+total,code);
    if(it==codes+total||*it!=code)it=std::lower_bound(codes,codes+total,uint16_t('?'));
    return it-codes;
}
static void decodeGlyph(uint16_t id,uint8_t *dst){
    auto &decoder=orbit::workspace.decoder;
    static uint8_t block[1024];
    static int loaded=-1;
    const int group=id/8;
    if(loaded!=group){
        size_t in=blockOffsets[group+1]-blockOffsets[group],out=sizeof(block);
        orbit::workspace.decoder.m_state=0;
        auto rc=tinfl_decompress(&decoder,reinterpret_cast<const uint8_t*>(compressedFont)+blockOffsets[group],
                                 &in,block,block,&out,TINFL_FLAG_USING_NON_WRAPPING_OUTPUT_BUF);
        if(rc!=TINFL_STATUS_DONE || out!=std::min<size_t>(1024,(sizeof(codes)/2-group*8)*128)){
            loaded=-1;
            memset(dst,0,128);
            Serial.println("FONT decode failed");
            return;
        }
        loaded=group;
    }
    memcpy(dst,block+128*(id%8),128);
}
static unsigned next(const char *&s){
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
struct Row{
    uint16_t glyph[42];
    uint8_t widths[42];
    int count=0,width=0;
    void set(const char *&s,int size,bool ellipsis,int maximum=456){
        while(*s && count<42){
            const char *prev=s;
            unsigned code=next(s);
            int w=code<128?size/2:size;
            if(width+w>maximum){
                s=prev;
                if(ellipsis){
                    while(count && width+size>maximum)width-=widths[--count];
                    glyph[count]=findGlyph(0x2026);
                    widths[count++]=size;
                    width+=size;
                }
                break;
            }
            widths[count]=w;
            width+=w;
            glyph[count++]=findGlyph(code);
        }
    }
    void draw(int top,int size,uint16_t color) const{
        static uint8_t rowBits[42][128];
        for(int i=0;i<count;i++)decodeGlyph(glyph[i],rowBits[i]);
        start(0,top,480,size);
        for(int y=0;y<size;y++){
            std::fill_n(line,480,bg);
            int dx=(480-width)/2;
            for(int i=0;i<count;i++){
                const uint8_t *p=rowBits[i]+(y*32/size)*4;
                for(int x=0;x<widths[i];x++){
                    int sx=x*32/size;
                    if(p[sx/8]&(128>>(sx%8)))line[dx+x]=color;
                }
                dx+=widths[i];
            }
            panel::writePixels(line,480);
        }
        finish();
    }
};
static size_t nextOffset=0;
static uint32_t turnAt=0;
static void text(bool advance=false){
    int primary=media::focus;
    const char *s=prefs::opts.lyrics?media::shown[primary].text:"";
    if(!*s)s="♪  MUSIC  ♪";
    const char *sub=prefs::opts.lyrics?media::shown[primary==0?1:0].text:media::shown[1].text;
    if(!*sub || !strcmp(sub,s))sub="PIXEL BAKERY";
    if(advance&&nextOffset<strlen(s))s+=nextOffset;
    Row a,b,c;
    int units=0;
    const char *scan=s;
    while(*scan&&units<=54)units+=next(scan)<128?1:2;
    a.set(s,32,false,16*lyricLimit(units));
    b.set(s,32,false);
    nextOffset=*s?size_t(s-media::shown[primary].text):0;
    turnAt=millis()+3200;
    c.set(sub,24,true);
    if(b.count){
        a.draw(190,32,mainInk);
        panel::rect(0,222,480,6,bg);
        b.draw(228,32,mainInk);
    }else{
        panel::rect(0,190,480,19,bg);
        a.draw(209,32,mainInk);
        panel::rect(0,241,480,19,bg);
    }
    c.draw(277,24,detailInk);
}
static int bars[2][10];
static int current=-1;
static unsigned level=0,step=0,draws=0;
static uint32_t lastStep=0;
static void unpack(const uint8_t *&p,uint16_t *dst,int width){
    // The asset compiler verifies that each run ends inside its row.
    for(int x=0;x<width;){
        int n=*p++;
        uint16_t color=(uint16_t(p[0])<<8)|p[1];
        p+=2;
        std::fill_n(dst+x,n,color);
        x+=n;
    }
}
static void pose(int index){
    if(current>=0 && poseOffsets[current]==poseOffsets[index])return;
    const auto *data=reinterpret_cast<const uint8_t*>(graphics);
    const auto *nextRow=data+poseOffsets[index];
    const auto *oldRow=current<0?nullptr:data+poseOffsets[current];
    static uint16_t prevRow[220];
    if(!oldRow)std::fill_n(prevRow,220,bg);
    for(int y=0;y<184;y++){
        unpack(nextRow,line,220);
        if(oldRow)unpack(oldRow,prevRow,220);
        int l=0,r=220;
        while(l<r && line[l]==prevRow[l])++l;
        if(l==r)continue;
        while(line[r-1]==prevRow[r-1])--r;
        l&=~1;
        r=(r+1)&~1;
        start(130+l,y,r-l,1);
        panel::writePixels(line+l,r-l);
        finish();
    }
    current=index;
    ++draws;
}
static void enter(){
    const auto *p=reinterpret_cast<const uint8_t*>(graphics);
    start(0,0,480,184);
    for(int y=0;y<184;y++){
        unpack(p,line,480);
        panel::writePixels(line,480);
    }
    finish();
    panel::rect(0,184,480,136,bg);
    memset(bars,0,sizeof(bars));
    current=-1;
    level=2;
    step=0;
    pose(32);
    text();
    lastStep=millis();
}
static void meters(){
    if(nextOffset&&int32_t(millis()-turnAt)>=0)text(true);
    unsigned now=millis();
    if(now-lastStep<100)return;
    lastStep=now;
    unsigned peak=speaker::peak.exchange(0);
    int power=std::min(10,int(sqrtf(peak)*0.19f));
    // Keep the planted leg stable by changing stride at a weight transfer.
    static unsigned accent=0;
    accent=std::max(accent,peak);
    step=(step+1)%16;
    if(step%4==0){
        level=accent<60?0:accent<430?1:2;
        accent=0;
    }
    if(speaker::audible)pose(16*level+step);
    for(int i=0;i<10;i++){
        int n=1+(power*(6+int(4*sinf(i*1.44f+now*0.009f))))/10;
        for(int side=0;side<2;side++){
            int x=20+10*i;
            if(side)x=480-x-7;
            int old=bars[side][i];
            int height=std::max(n,old-2);
            for(int j=std::min(old,height);j<std::max(old,height);j++){
                uint16_t color=j>=height?bg:j<5?0x76f9:j<8?0xfdb0:0xfbb2;
                panel::rect(x,152-j*6,7,4,color);
            }
            bars[side][i]=height;
        }
    }
}
}
