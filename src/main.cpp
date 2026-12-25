#include <Arduino.h>
#include "display.h"
#include "speaker.h"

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
    speaker::begin();
    Serial.println("CLOCK READY");
}

void loop(){
    static int last=-2, state=-1;
    serialTime();
    int64_t ms=esp_timer_get_time()/1000;
    int sec=base<0?-1:((ms+base)%86400000)/1000;
    int mode=base<0?0:speaker::audible?4:speaker::connected?3:speaker::ready?2:1;
    if(state!=mode){
        const char *text[]={"SYNC TIME","BT STARTING","BT READY","BT CONNECTED","BT PLAYING"};
        panel::status_line(text[mode],mode==0?panel::GOLD:panel::MINT);
        state=mode;
    }
    if((sec<0?int(ms/1000):sec)!=last){
        panel::draw_time(sec);
        Serial.printf("TICK up=%lu sec=%d bt=%d hz=%u frames=%u nz=%u drop=%u gap=%u heap=%u\n",
            (unsigned long)ms,sec,mode,speaker::rate.load(),speaker::frames.load(),
            speaker::nonzero.load(),speaker::dropped.load(),speaker::starved.load(),ESP.getFreeHeap());
        last=sec<0?int(ms/1000):sec;
    }
    delay(10);
}
