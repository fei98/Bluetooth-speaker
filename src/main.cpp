#include <Arduino.h>
#include <algorithm>
#include "display.h"
#include "orbit.h"
#include "speaker.h"
#include "music.h"

static int64_t base=-1;
static void serialTime(){
    static int n=-1;
    static int value=0;
    while(Serial.available()){
        int c=Serial.read();
        if(c=='T'){n=0;value=0;}
        else if(n>=0&&n<8&&c>='0'&&c<='9'){value=value*10+c-'0';n++;}
        else{
            if(n==8&&c=='\n'&&value<86400000){
                base=(value-esp_timer_get_time()/1000%86400000+86400000)%86400000;
                Serial.printf("SYNC UTC+08 ms=%d\n",value);
            }
            n=-1;
        }
    }
}

void setup(){
    panel::safeBoot();
    Serial.begin(115200);
    Serial.printf("BOOT reason=%d\n",esp_reset_reason());
    esp_register_shutdown_handler(speaker::mute);
    panel::begin();
    orbit::enter(-1,false);
    digitalWrite(panel::BL,HIGH);
    speaker::begin();
    Serial.println("CLOCK READY");
}

void loop(){
    static int last=-2;
    serialTime();
    int64_t ms=esp_timer_get_time()/1000;
    int sec=base<0?-1:((ms+base)%86400000)/1000;
    int mode=base<0?0:speaker::audible?4:speaker::connected?3:speaker::ready?2:1;
    bool playing=speaker::audible;
    bool dirty=media::update(playing);
    static bool showing=false;
    static uint32_t lastSound=0;
    if(playing)lastSound=millis();
    bool show=playing||(showing && speaker::connected && millis()-lastSound<1800);
    if(show!=showing){
        showing=show;
        if(show)music::enter();
        else orbit::enter(sec,speaker::connected);
    }else if(show && dirty)music::text();
    if(show)music::meters();
    if(!show)orbit::update(millis(),speaker::connected);
    if((sec<0?int(ms/1000):sec)!=last){
        if(!show){
            orbit::timeChanged(sec);
            Serial.printf("ORBIT frames=%u pixels=%u overflow=%u\n",orbit::frames,orbit::lastPixels,orbit::overflows);
        }
        if(show)Serial.printf("DANCE poses=%u stride=%u\n",music::draws,music::level);
        Serial.printf("TICK up=%lu sec=%d bt=%d hz=%u frames=%u nz=%u drop=%u gap=%u heap=%u\n",
            (unsigned long)ms,sec,mode,speaker::rate.load(),speaker::frames.load(),
            speaker::nonzero.load(),speaker::dropped.load(),speaker::starved.load(),ESP.getFreeHeap());
        last=sec<0?int(ms/1000):sec;
    }
    delay(10);
}
