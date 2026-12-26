#pragma once
#include <stdint.h>
#include <stddef.h>

namespace alarms {
constexpr int count=5;
constexpr uint32_t snoozeMs=300000, ringMs=120000;
struct Date { int year,month,day; };
inline int length(int year,int month){
    static const uint8_t days[]={31,28,31,30,31,30,31,31,30,31,30,31};
    return month>=1&&month<=12?days[month-1]+(month==2&&year%4==0):0;
}
inline int serial(Date d){
    if(d.year<2000||d.year>2099||d.day<1||d.day>length(d.year,d.month))return -1;
    int n=d.year-2000;
    int v=10957+365*n+(n+3)/4;
    for(int i=1;i<d.month;++i)v+=length(d.year,i);
    return v+d.day-1;
}
inline bool valid(int dayNo){return dayNo>=10957 && dayNo<=47481;}
inline Date date(int dayNo){
    if(!valid(dayNo))return {0,0,0};
    int y=2000,m=1,left=dayNo-10957;
    while(left>=365+(y%4==0)){left-=365+(y%4==0);++y;}
    while(left>=length(y,m)){left-=length(y,m);++m;}
    return {y,m,left+1};
}
inline int weekday(int dayNo){return (dayNo+3)%7;}
struct Rule {
    uint8_t hour=7,minute=0,mask=31,enabled=0,volume=35,reserved=0;
    uint16_t firedDay=0;
    bool sane()const{return hour<24&&minute<60&&mask<=127&&enabled<=1&&volume>=5&&volume<=100;}
};
struct Scheduler {
    Rule rules[count];
    int active=-1;
    uint32_t started=0,due[count]={};
    uint8_t pending=0;
    bool dirty=false;
    void cancel(int id){pending&=~(1<<id);}
    void stop(uint32_t now,bool snooze){
        if(active<0)return;
        if(snooze){pending|=1<<active;due[active]=now+snoozeMs;}
        active=-1;
    }
    bool tick(int dayNo,int sec,uint32_t now){
        if(active>=0&&now-started>=ringMs)stop(now,false);
        bool fresh=false;
        for(int i=0;i<count;i++){
            Rule &r=rules[i];
            bool repeat=(pending&(1<<i))&&int32_t(now-due[i])>=0;
            bool scheduled=valid(dayNo)&&sec>=0&&sec<86400&&r.enabled&&r.firedDay!=dayNo&&
                (r.mask==0||(r.mask&(1<<weekday(dayNo))))&&sec/60==r.hour*60+r.minute;
            if(!scheduled&&!repeat)continue;
            if(scheduled){
                r.firedDay=dayNo;
                if(!r.mask)r.enabled=0;
                dirty=true;
            }
            cancel(i);
            // Coalesce overlapping reminders without retriggering a dismissed minute.
            if(active<0){active=i;started=now;fresh=true;}
        }
        return fresh;
    }
};
static Scheduler schedule;

// A single pulsed tone with a soft envelope. No sampled audio or extra files.
struct Beeper {
    uint32_t sample=0;
    void fill(int16_t *out,int frames,uint32_t hz,int volume){
        for(int i=0;i<frames;i++,sample++){
            uint32_t t=sample%hz;
            int edge=int(hz/4)-int(t);
            int fade=edge>0?(int(t)<edge?int(t):edge):0;
            if(fade>int(hz/100))fade=hz/100;
            int phase=(t*880u%hz)*1024u/hz;
            int wave=(phase<512?phase:1023-phase)-256;
            int limit=10+int(sample*90u/(hz*12u));
            if(limit>100)limit=100;
            int amp=volume*limit*fade/(hz/100);
            out[2*i]=out[2*i+1]=int16_t(wave*amp/500);
        }
    }
};
}
