#pragma once
#include "alarms.h"
#include <nvs.h>
#include <atomic>
namespace alarms {
static std::atomic<int> tone{0};
static std::atomic<uint32_t> samples{0};
static bool storeError=false;
static uint32_t lastTry=0;
static bool save(){
    lastTry=millis();
    nvs_handle_t h;
    esp_err_t e=nvs_open("shop",NVS_READWRITE,&h);
    if(e==ESP_OK){
        e=nvs_set_blob(h,"alarms1",schedule.rules,sizeof(schedule.rules));
        if(e==ESP_OK)e=nvs_commit(h);
        nvs_close(h);
    }
    storeError=e!=ESP_OK;
    schedule.dirty=storeError;
    Serial.printf("ALARM store=%d\n",int(e));
    return !storeError;
}
static void load(){
    nvs_handle_t h;
    if(nvs_open("shop",NVS_READONLY,&h)!=ESP_OK)return;
    Rule stored[count];
    size_t size=sizeof(stored);
    if(nvs_get_blob(h,"alarms1",stored,&size)==ESP_OK&&size==sizeof(stored)){
        for(int i=0;i<count;i++)if(stored[i].sane())schedule.rules[i]=stored[i];
    }
    nvs_close(h);
    int enabled=0;
    for(auto &r:schedule.rules)enabled+=r.enabled;
    Serial.printf("ALARM enabled=%d\n",enabled);
}
static void update(int day,int seconds){
    uint32_t now=millis();
    int old=schedule.active;
    bool fresh=schedule.tick(day,seconds,now);
    if(fresh||old!=schedule.active){
        int id=schedule.active;
        tone=id<0?0:int(schedule.rules[id].volume);
        Serial.printf("ALARM active=%d stream_frames=%u\n",id,unsigned(samples.load()));
    }
    if(schedule.dirty&&(fresh||now-lastTry>=30000))save();
}
static void dismiss(bool snooze){
    tone=0;
    schedule.stop(millis(),snooze);
    Serial.printf("ALARM dismissed snooze=%d ring_frames=%u\n",int(snooze),unsigned(samples.load()));
}
}
