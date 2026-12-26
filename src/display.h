#pragma once
#include <SPI.h>
#include "panel_init.h"
#include "pixel_level.h"
namespace panel {
constexpr int LOAD=22, LAMP=17, MUTE=21, BL=16, CS=13, DC=14, RST=26;

static void output(int pin,int level){
    gpio_set_level((gpio_num_t)pin,level);
    // Select GPIO on the JTAG pads too. Direction alone leaves MTCK/MTMS active.
    pinMode(pin,OUTPUT);
}
static void safeBoot(){
    output(LOAD,0);
    output(MUTE,1);
    output(LAMP,0);
    output(BL,0);
    for(int pin:{CS,DC,RST,18,23,25,33,32,4})output(pin,0);
}
static void command(uint8_t c,const uint8_t *data=nullptr,int len=0){
    digitalWrite(CS,LOW);
    digitalWrite(DC,LOW);
    SPI.write(c);
    digitalWrite(DC,HIGH);
    if(len)SPI.writeBytes(data,len);
    digitalWrite(CS,HIGH);
}
static void window(int x,int y,int w,int h){
    uint8_t col[]={uint8_t(x>>8),uint8_t(x),uint8_t((x+w-1)>>8),uint8_t(x+w-1)};
    uint8_t row[]={uint8_t(y>>8),uint8_t(y),uint8_t((y+h-1)>>8),uint8_t(y+h-1)};
    command(0x2a,col,4);
    command(0x2b,row,4);
    digitalWrite(CS,LOW);
    digitalWrite(DC,LOW);
    SPI.write(0x2c);
    digitalWrite(DC,HIGH);
}
static PixelLevel brightness;
static void writePixels(const uint16_t *pixels,int count){
    if(brightness.level==100){
        SPI.writePixels(pixels,2*count);
        return;
    }
    // Keep the original line buffer intact for animation difference checks.
    static uint16_t out[128] __attribute__((aligned(4)));
    while(count){
        int n=count>128?128:count;
        for(int i=0;i<n;++i)out[i]=brightness.apply(pixels[i]);
        SPI.writePixels(out,2*n);
        pixels+=n;count-=n;
    }
}
static void blit(int x,int y,int w,int h,const uint16_t *pixels){
    window(x,y,w,h);
    writePixels(pixels,w*h);
    digitalWrite(CS,HIGH);
}
static void rect(int x,int y,int w,int h,int color){
    window(x,y,w,h);
    color=brightness.apply(color);
    uint8_t pair[]={uint8_t(color>>8),uint8_t(color)};
    SPI.writePattern(pair,2,w*h);
    digitalWrite(CS,HIGH);
}

static void begin(){
    delay(160);
    digitalWrite(LOAD,HIGH);
    delay(15);
    digitalWrite(CS,HIGH);
    digitalWrite(4,HIGH);
    delay(115);
    digitalWrite(RST,HIGH);
    delay(150);
    SPI.begin(18,19,23,-1);
    // This display is the sole owner of VSPI.
    SPI.beginTransaction(SPISettings(8000000,MSBFIRST,SPI_MODE0));
    const uint8_t *p=panel_init;
    while(*p){
        uint8_t c=*p++, n=*p++;
        if(c==255)delay(*p);
        else command(c,p,n);
        p+=n;
    }
    delay(105);
    const uint8_t orientation=0xe8;
    command(0x36,&orientation,1);
    delay(2);
}
}
