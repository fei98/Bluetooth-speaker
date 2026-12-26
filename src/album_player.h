#pragma once
#include "screen.h"

namespace gallery {
using namespace screen;
using namespace albums;
constexpr int top=204,bottom=292;
static_assert((bottom-top)*60<=sizeof(music::rowBits),"Caption mask exceeds shared scratch space");
static uint8_t *const mask=reinterpret_cast<uint8_t*>(music::rowBits);
static bool full=false,failed=false;
static size_t more=0;
static uint32_t textDue=0,slideDue=0;
static int frame=-1;
static void stamp(const music::Row &row,int y,int sz){
    uint8_t glyph[128];
    int x=(480-row.width)/2;
    for(int i=0;i<row.count;i++){
        music::decodeGlyph(row.glyph[i],glyph);
        for(int j=0;j<sz;++j)for(int k=0;k<row.widths[i];++k){
            int sx=k*32/sz,sy=j*32/sz;
            if(glyph[sy*4+sx/8]&(128>>(sx%8)))
                mask[(y-top+j)*60+(x+k)/8]|=128>>((x+k)%8);
        }
        x+=row.widths[i];
    }
}
static void caption(bool advance){
    memset(mask,0,sizeof(music::rowBits));
    const char *base=prefs::opts.lyrics?media::captions.primary():"";
    const char *s=base;
    if(advance&&more<strlen(s))s+=more;
    const char *sub=prefs::opts.lyrics?media::captions.secondary():"";
    music::Row a,b,c;
    a.set(s,28,false);b.set(s,28,false);c.set(sub,20,true);
    more=*s?size_t(s-base):0;textDue=millis()+3200;
    stamp(a,b.count?204:228,28);
    if(b.count)stamp(b,235,28);
    stamp(c,271,20);
}
static void paint(const uint8_t *rgb,int x,int y,int w,int h){
    if(!full&&(y+h<=top||y>=bottom))return;
    uint16_t out[256] __attribute__((aligned(4)));
    int start=full?0:std::max(0,top-y);
    int stop=full?h:std::min(h,bottom-y);
    for(int j=start;j<stop;j++){
        int py=y+j;
        int shade=std::min(222,std::max(0,(py-140)*2));
        for(int i=0;i<w;i++){
            const uint8_t *v=rgb+(j*w+i)*3;
            int px=x+i;
            auto color=orbit::blend(orbit::color(v[0],v[1],v[2]),0x0024,shade);
            if(py>=top&&py<bottom){
                int offset=(py-top)*60+px/8;
                uint8_t bit=128>>(px%8);
                if(mask[offset]&bit)color=py>=271?0x7ffb:0xffff;
                else if(py>top&&(mask[offset-60]&bit))color=0;
            }
            out[(j-start)*w+i]=color;
        }
    }
    panel::blit(x,y+start,w,stop-start,out);
}
static bool musicPage(bool enter,bool dirty,const char *time){
    static char shownTime[16]="";
    static uint32_t progress=0,total=0,pulse=0;
    static int heights[6]={};
    if(!store.ready||!store.count())return false;
    if(enter)failed=false;
    if(failed)return false;
    uint32_t now=millis();
    auto interval=store.index.interval;
    bool advance=frame>=0&&interval&&store.count()>1&&int32_t(now-slideDue)>=0;
    full=enter||advance||frame<0;
    if(frame<0||frame>=store.count()||!interval)frame=store.index.selected;
    else if(advance)frame=(frame+1)%store.count();
    bool paging=more&&!media::captions.holding&&int32_t(now-textDue)>=0;
    if(full||dirty||paging){
        caption(paging&&!dirty&&!full);
        Photo photo=store.index.photos[frame];
        if((full&&!store.check(photo))||!decode(photo,paint)){
            failed=true;
            if(!enter)music::enter();
            return false;
        }
        if(full){
            slideDue=millis()+interval*1000;
            tile(12,10,112,32,0x0864);
            tile(394,10,74,32,0x0864);
            memset(heights,0,sizeof(heights));
            Serial.printf("ALBUM display=%d ms=%u heap=%u\n",frame,unsigned(millis()-now),ESP.getFreeHeap());
        }
    }
    if(full||strcmp(time,shownTime)){
        snprintf(shownTime,sizeof(shownTime),"%s",time);
        box(17,15,102,22,0x0864);
        label(68,15,time,22,0xffff,0x0864,100,1);
    }
    if(full||now-pulse>=110){
        pulse=now;
        int power=std::min(6,int(sqrtf(float(speaker::peak.exchange(0)))*.17f));
        for(int i=0;i<6;i++){
            int n=std::max(heights[i]-1,1+power*(4+int((i*3+now/115)%5))/8);
            if(n!=heights[i]){
                box(404+10*i,15,6,22,0x0864);
                box(404+10*i,37-3*n,6,3*n,0x67ba);
                heights[i]=n;
            }
        }
    }
    unsigned d=media::duration,pos=media::position;
    if(full||pos!=progress||d!=total){
        total=d;progress=pos;
        if(full)box(0,292,480,28,0x0024);
        progressBar(306,pos,d,0x0024,0xffff,frame,store.count());
    }
    return true;
}
}
