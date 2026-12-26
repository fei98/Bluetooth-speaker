#pragma once
#include <algorithm>
#include <stdio.h>
#include <string.h>
// Shared by the panel and the host preview. All coordinates are physical pixels.
namespace screen {
using Color=uint16_t;
struct Palette {Color bg,tile,edge,ink,muted,accent,focus,shadow;};
static const Palette night={0x0865,0x194b,0x3292,0xf7bf,0x9d59,0x5f9a,0xff0b,0x0003};
static const Palette cream={0xff56,0xffdc,0xe56f,0x49c6,0x92e8,0x03ef,0xfaa6,0xccad};
static Palette p=night;
static const char *const titles[]={"蓝牙设置","音乐设置","Wi-Fi 设置","时钟设置","显示设置","系统设置"};
static void box(int x,int y,int w,int h,Color c){
    if(w>0&&h>0)panel::rect(x,y,w,h,c);
}
static void tile(int x,int y,int w,int h,Color c,int r=5){
    box(x+r,y,w-2*r,h,c);
    box(x,y+r,r,h-2*r,c);
    box(x+w-r,y+r,r,h-2*r,c);
}
static int width(const char *s,int size){
    int len=0;
    while(*s)len+=music::next(s)<128?size/2:size;
    return len;
}
// A single glyph fits on the loop stack; no full-screen frame buffer is needed.
static void label(int x,int y,const char *s,int size,Color fg,Color bg,int maxw=480,int align=0){
    int n=std::min(width(s,size),maxw);
    x-=align*n/2;
    int end=std::min(480,x+maxw);
    uint8_t bits[128];
    static uint16_t pixels[32*32] __attribute__((aligned(4)));
    while(*s){
        unsigned code=music::next(s);
        int w=code<128?size/2:size;
        if(x+w>end)break;
        music::decodeGlyph(music::findGlyph(code),bits);
        for(int j=0;j<size;j++)for(int i=0;i<w;i++){
            int count=0;
            for(int b=0;b<2;b++)for(int a=0;a<2;a++){
                int sx=(4*i+1+2*a)*8/size,sy=(4*j+1+2*b)*8/size;
                count+=!!(bits[sy*4+sx/8]&(128>>(sx%8)));
            }
            pixels[j*w+i]=orbit::blend(bg,fg,count*64);
        }
        panel::blit(x,y,w,size,pixels);
        x+=w;
    }
}
static void formatTime(char (&out)[16],uint32_t ms){
    unsigned s=ms/1000;
    if(ms==0xffffffffu)strcpy(out,"--:--");
    else if(s>=3600)snprintf(out,sizeof(out),"%u:%02u:%02u",s/3600,s/60%60,s%60);
    else snprintf(out,sizeof(out),"%02u:%02u",s/60,s%60);
}
// Reserve the two ends for timestamps. Never clear the filled part before drawing.
static void progressBar(int y,uint32_t pos,uint32_t length,Color bg,Color fg,int frame=0,int photos=0,const Palette &colors=p){
    bool valid=length&&pos<=length;
    int start=0,span=0;
    constexpr int left=76,track=328;
    Color accent=photos?0x77fa:colors.accent;
    if(valid)span=uint64_t(track)*pos/length;
    else if(photos){span=track/photos;start=span*frame;}
    for(int row=0;row<11;row++){
        auto *line=orbit::buffer;
        std::fill_n(line,track+10,bg);
        if(row>=3&&row<8){
            std::fill_n(line+5,track,photos?0x2949:colors.edge);
            std::fill_n(line+5+start,span,accent);
        }
        if(valid&&!photos){
            int inset=row<2||row>=9?2:0;
            std::fill_n(line+span+inset,10-2*inset,colors.focus);
        }
        panel::blit(left-5,y-5+row,track+10,1,line);
    }
    for(int side=0;side<2;side++){
        char text[16];
        formatTime(text,side?(length?length:0xffffffffu):(valid?pos:0xffffffffu));
        int size=strlen(text)<=5?20:strlen(text)<=7?16:14;
        int w=int(strlen(text))*size/2;
        int x=side?409:0,dx=(71-w)/2;
        box(x,y-10,dx,20,bg);box(x+dx+w,y-10,71-dx-w,20,bg);
        box(x+dx,y-10,w,10-size/2,bg);box(x+dx,y+size/2,w,10-size/2,bg);
        label(x+dx,y-size/2,text,size,side?fg:accent,bg,w);
    }
}
static void center(int y,const char* s,int size,Color c){
    label(240,y,s,size,c,p.bg,452,1);
}
static const uint16_t shapes[][16]={
    {0x0100,0x0180,0x01c0,0x11e0,0x19b0,0x0db0,0x07e0,0x03c0,0x03c0,0x07e0,0x0db0,0x19b0,0x11e0,0x01c0,0x0180,0x0100},
    {0,0x001e,0x00fe,0x07fe,0x07fe,0x07e6,0x0606,0x0606,0x0606,0x063e,0x067e,0x3e7e,0x7e3c,0x7e00,0x3c00,0},
    {0,0,0x07e0,0x1ff8,0x781e,0xe007,0x47e2,0x0ff0,0x1c38,0x0810,0x03c0,0x07e0,0x0240,0x0180,0x0180,0},
    {0x07e0,0x1ff8,0x381c,0x6186,0x6186,0xc183,0xc183,0xc183,0xc1c3,0xc0e3,0xc073,0x6026,0x6006,0x381c,0x1ff8,0x07e0},
    {0x0180,0x0180,0x318c,0x1818,0x07e0,0x0ff0,0x0ff0,0xeff7,0xeff7,0x0ff0,0x0ff0,0x07e0,0x1818,0x318c,0x0180,0x0180},
    {0x03c0,0x03c0,0x37ec,0x7ffe,0x7ffe,0x3c3c,0x381c,0xf81f,0xf81f,0x381c,0x3c3c,0x7ffe,0x7ffe,0x37ec,0x03c0,0x03c0}
};
static void icon(int x,int y,int id,int s,Color ink){
    for(int j=0;j<16;j++){
        unsigned mask=shapes[id][j];
        for(int i=0;i<16;){
            if(!(mask&(0x8000>>i))){++i;continue;}
            int start=i++;
            while(i<16&&(mask&(0x8000>>i)))++i;
            box(x+start*s,y+j*s,(i-start)*s,s,ink);
        }
    }
}
static void header(const char *name,const char *right){
    box(0,0,480,44,p.bg);
    // Striped bakery awning.
    for(int i=0;i<6;i++)box(16+i*5,10,5,10+(i%2)*3,i%2?p.focus:p.accent);
    box(18,22,26,10,p.ink);box(23,22,6,6,p.bg);box(35,24,5,8,p.bg);
    label(58,8,name,26,p.ink,p.bg,270);
    label(464,10,right,22,p.accent,p.bg,132,2);
    box(16,42,448,2,p.edge);
}
static void footer(const char *tip="旋转选择     单击确认     长按返回"){
    box(0,282,480,38,p.bg);box(16,282,448,2,p.edge);center(291,tip,20,p.muted);
}
static void cell(int i,bool chosen){
    int x=15+153*(i%3),y=52+113*(i/3);
    Color colors[]={0x45ff,0xfaaf,0x26f3,0xfdd0,0xfe45,0xb4df};
    Color warm[]={0x03df,0xe9ca,0x046f,0xbac3,0xe3c0,0x7a36};
    Color c=(p.bg==night.bg?colors:warm)[i];
    box(x-1,y-1,146,110,p.bg);
    tile(x,y+4,144,104,p.shadow);
    tile(x,y,144,104,chosen?p.focus:p.edge);
    int b=chosen?4:2;
    tile(x+b,y+b,144-2*b,104-2*b,p.tile,4);
    icon(x+48,y+12,i,3,c);
    label(x+72,y+68,titles[i],24,p.ink,p.tile,134,1);
    if(chosen){
        box(x+10,y+10,10,4,p.focus);box(x+10,y+14,4,6,p.focus);
        box(x+124,y+90,10,4,p.focus);box(x+130,y+84,4,6,p.focus);
    }
}
static void grid(int selection,const char *time){
    box(0,0,480,320,p.bg);
    header("设备设置",time);
    for(int i=0;i<6;i++)cell(i,i==selection);
    footer();
}
static void row(int i,const char* name,const char* value,bool chosen){
    int y=49+i*46;
    Color bg=chosen?p.tile:p.bg;
    box(12,y,456,44,p.bg);
    if(chosen){tile(12,y,456,44,bg);box(14,y+9,5,26,p.focus);}
    label(29,y+10,name,24,chosen?p.focus:p.ink,bg,206);
    label(451,y+11,value,22,chosen?p.ink:p.accent,bg,205,2);
}
static void meter(int amount,int y,int x=57,int w=366){
    for(int i=0;i<25;i++)box(x+i*w/25,y,w/25-2,20,i*4<amount?p.accent:p.edge);
}
static void level(const char *name,int amount){
    char num[16];snprintf(num,sizeof(num),"%d%%",amount);
    box(0,0,480,320,p.bg);header(name,"");
    icon(216,74,!strcmp(name,"屏幕亮度")?4:1,3,p.focus);
    center(144,num,32,p.ink);meter(amount,202);
    footer("旋转调节     单击保存     长按取消");
}
static void toast(const char *s){
    tile(51,232,378,62,p.edge);
    tile(54,235,372,56,p.tile);
    label(240,250,s,24,p.ink,p.tile,356,1);
}
}
