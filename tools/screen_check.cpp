// Host adapter for the exact LCD drawing primitives. Input: uncompressed glyph atlas.
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef NDEBUG
#undef NDEBUG
#endif
#include <assert.h>
namespace panel {
static uint16_t lcd[320][480];
static void rect(int x,int y,int w,int h,int color){
    assert(x>=0&&y>=0&&w>0&&h>0&&x+w<=480&&y+h<=320);
    for(int j=y;j<y+h;++j)for(int i=x;i<x+w;++i)lcd[j][i]=color;
}
static void blit(int x,int y,int w,int h,const uint16_t *pix){
    assert(x>=0&&y>=0&&w>0&&h>0&&x+w<=480&&y+h<=320);
    for(int j=y;j<y+h;++j){memcpy(lcd[j]+x,pix,2*w);pix+=w;}
}
}
#include "../src/orbit.h"
namespace music {
static FILE *atlas;
static uint16_t ids[10000];
static int count;
static void decodeGlyph(int i,uint8_t *dst){
    fseek(atlas,2+2*count+i*128,SEEK_SET);assert(fread(dst,128,1,atlas)==1);
}
static int findGlyph(int c){
    for(int i=0;i<count;i++)if(ids[i]==c)return i;
    fprintf(stderr,"Missing codepoint %d\n",c);abort();
}
static int next(const char *&s){
    int c=uint8_t(*s++);
    if(c<128)return c;
    int v=c&15;
    v=v*64+(uint8_t(*s++)&63);return v*64+(uint8_t(*s++)&63);
}
}
#include "../src/screen.h"
static void dump(const char *name){
    char path[128];snprintf(path,sizeof(path),"local/%s.ppm",name);
    auto f=fopen(path,"wb");assert(f);
    fprintf(f,"P6\n480 320\n255\n");
    for(auto &line:panel::lcd)for(auto pixel:line){
        fputc((pixel>>11)*255/31,f);fputc(((pixel>>5)&63)*255/63,f);fputc((pixel&31)*255/31,f);
    }
    fclose(f);
}
static void openAtlas(){
    music::atlas=fopen("local/menu.glyphs","rb");assert(music::atlas);
    fread(&music::count,2,1,music::atlas);assert(music::count<10000);
    fread(music::ids,2,music::count,music::atlas);
}

#ifndef CONTROL_CHECK
int main(){
    using namespace screen;
    openAtlas();
    grid(0,"14:26");dump("menu-night");
    for(int i=0;i<6;++i)cell(i,i==2);
    box(0,0,480,320,p.bg);header(titles[0],"1 / 2");
    row(0,"蓝牙","开启",false);row(1,"当前设备","Pixel 8",false);row(2,"连接新设备",">",true);
    row(3,"历史设备","2",false);row(4,"自动回连","开启",false);footer();dump("menu-bluetooth");
    level("屏幕亮度",65);dump("menu-brightness");
    p=cream;grid(2,"14:26");dump("menu-cream");toast("已连接手机");
    fclose(music::atlas);
    puts("PASS: menu bounds and glyphs");
}
#endif
