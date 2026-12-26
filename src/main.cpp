#include <Arduino.h>
#include <algorithm>
#include "display.h"
#include "orbit.h"
#include "speaker.h"
#include "music.h"

#include "net_clock.h"
static protocol::Clock wallClock;
#include "portal.h"
#include "album_http.h"
#include "album_player.h"
#include "controls.h"
#include "setup_resume.h"

static void serialTime(){
    static char line[200];
    static size_t n=0;
    while(Serial.available()){
        char c=Serial.read();
        if(c!='\n'){
            if(n<sizeof(line))line[n++]=c;
            continue;
        }
        int ms=protocol::parseTime(line,n);
        int64_t epoch=protocol::parseEpoch(line,n);
        if(epoch>=0){
            wallClock.setDateTime(epoch/protocol::day,epoch%protocol::day,esp_timer_get_time()/1000);
            Serial.printf("SYNC UTC+08 date=%d\n",int(epoch/protocol::day));
        }else if(ms>=0){
            wallClock.set(ms,esp_timer_get_time()/1000);
            Serial.printf("SYNC UTC+08 ms=%d\n",ms);
        }else if(n==5 && !memcmp(line,"SHOP?",5)){
            netClock::identify();
        }else if(portal::busy()||portal::restartPending){
            Serial.println("WIFI fail=portal");
        }else if(n==4 && !memcmp(line,"SCAN",4)){
            netClock::requestScan(speaker::streaming);
        }else if(n==6 && !memcmp(line,"FORGET",6)){
            netClock::forget();
        }else if(n && line[0]=='W'){
            protocol::Network candidate={};
            if(speaker::streaming)Serial.println("WIFI fail=playing");
            else if(protocol::parseNetwork(line,n,candidate))netClock::configure(candidate);
            else Serial.println("WIFI fail=format");
        }
        memset(line,0,sizeof(line));
        n=0;
    }
}

void setup(){
    panel::safeBoot();
    Serial.begin(115200);
    Serial.printf("BOOT reason=%d\n",esp_reset_reason());
    esp_register_shutdown_handler(speaker::mute);
    panel::begin();
    bool restored=setupResume::restore();
    prefs::begin();
    Serial.printf("MUSIC mode=%u\n",unsigned(prefs::opts.mode));
    panel::brightness.set(prefs::opts.brightness);
    orbit::enter(controls::displayTime(wallClock.seconds(esp_timer_get_time()/1000)),false,false);
    controls::begin();
    alarms::load();
    gallery::begin();
    speaker::begin();
    netClock::begin();
    if(restored)setupResume::resultPage();
    Serial.println("CLOCK READY");
}

void loop(){
    static int last=-2;
    serialTime();
    reconnect::tick(speaker::ready);
    if(phoneClock::inbox)phoneClock::tick(wallClock);
    setupResume::finish();
    if(!portal::busy())netClock::tick(wallClock,speaker::streaming);
    int64_t ms=esp_timer_get_time()/1000;
    int sec=wallClock.seconds(ms);
    int day=wallClock.dayNumber(ms);
    static int lastDay=-1;
    if(day!=lastDay){
        auto d=alarms::date(day);
        Serial.printf("DATE local=%04d-%02d-%02d weekday=%d\n",d.year,d.month,d.day,alarms::weekday(day)+1);
        lastDay=day;
    }
    alarms::update(day,sec);
    int mode=sec<0?0:speaker::audible?4:speaker::connected?3:speaker::ready?2:1;
    bool playing=speaker::audible;
    bool dirty=media::update(playing);
    static bool showing=false;
    bool show=prefs::opts.mode!=musicMode::Clock&&speaker::connected&&speaker::musicVisible;
    bool covered=controls::tick(sec);
    if(!covered){
        bool enter=show!=showing||controls::redraw;
        controls::redraw=false;
        if(show!=showing)Serial.printf("VIEW music=%d\n",int(show));
        showing=show;
        if(show)controls::musicPage(enter,dirty);
        else{
            int t=controls::displayTime(sec);
            const bool bt=speaker::connected.load(),wifi=netClock::connected();
            static int lastLinks=-1;
            int links=int(bt)*2+int(wifi);
            if(links!=lastLinks){
                Serial.printf("CLOCK icons bt=%d wifi=%d\n",int(bt),int(wifi));
                lastLinks=links;
            }
            if(enter||controls::calendarChanged()){
                orbit::enter(t,bt,wifi);
                controls::calendarBar();
            }
            orbit::setDayPart(prefs::opts.twelve&&sec>=0?int(sec>=43200):-1);
            orbit::update(millis(),bt,wifi);
            orbit::timeChanged(t);
        }
    }
    if((sec<0?int(ms/1000):sec)!=last){
        if(!show&&!covered){
            Serial.printf("ORBIT frames=%u pixels=%u overflow=%u\n",orbit::frames,orbit::lastPixels,orbit::overflows);
        }
        if(show&&!covered&&prefs::opts.mode==musicMode::Vinyl)Serial.printf("VINYL frames=%u\n",unsigned(vinyl::frames));
        if(show&&!covered&&prefs::opts.mode==musicMode::Cat)Serial.printf("DANCE poses=%u stride=%u\n",music::draws,music::level);
        Serial.printf("TICK up=%lu sec=%d bt=%d hz=%u frames=%u nz=%u drop=%u gap=%u heap=%u\n",
            (unsigned long)ms,sec,mode,speaker::rate.load(),speaker::frames.load(),
            speaker::nonzero.load(),speaker::dropped.load(),speaker::starved.load(),ESP.getFreeHeap());
        last=sec<0?int(ms/1000):sec;
    }
    delay(10);
}
