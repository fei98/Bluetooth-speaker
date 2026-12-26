#pragma once
#include <atomic>
#include <nvs.h>
#include "music_mode.h"

namespace prefs {
struct Options {
    uint8_t version=1,volume=35,limit=50,brightness=100;
    uint8_t bluetooth=1,automatic=1,mode=musicMode::Vinyl,lyrics=1,night=0,theme=0,reverse=0;
    uint8_t twelve=0,sleep=0,notice=1,shortcuts=1;
};
static Options opts;
static char deviceName[25]="Pixel Bakery";
static bool renameDevice(const char *name){
    nvs_handle_t h;
    if(!*name||nvs_open("shop",NVS_READWRITE,&h)!=ESP_OK)return false;
    bool ok=nvs_set_str(h,"deviceName",name)==ESP_OK&&nvs_commit(h)==ESP_OK;
    nvs_close(h);
    if(ok)snprintf(deviceName,sizeof(deviceName),"%s",name);
    return ok;
}
static std::atomic<int> gain{35};
static bool dirty=false;
static uint32_t modified;
static void change(){
    dirty=true;
    modified=millis();
}
static void save(bool force=false){
    if(!dirty||(!force&&millis()-modified<1800))return;
    modified=millis();
    nvs_handle_t h;
    if(nvs_open("shop",NVS_READWRITE,&h)!=ESP_OK)return;
    dirty=nvs_set_blob(h,"options",&opts,sizeof(opts))!=ESP_OK||nvs_commit(h)!=ESP_OK;
    nvs_close(h);
    if(dirty)Serial.println("Options write failed");
}
static void begin(){
    nvs_handle_t h;
    if(nvs_open("shop",NVS_READONLY,&h)==ESP_OK){
        size_t len=sizeof(deviceName);
        if(nvs_get_str(h,"deviceName",deviceName,&len)!=ESP_OK||!deviceName[0])strcpy(deviceName,"Pixel Bakery");
        len=sizeof(opts);
        if(nvs_get_blob(h,"options",&opts,&len)!=ESP_OK||len!=sizeof(opts)||opts.version!=1||
           opts.limit>100||opts.volume>100||opts.brightness>100||opts.brightness<5||opts.mode>musicMode::Cat)opts=Options{};
        nvs_close(h);
    }
    gain=std::min(opts.volume,opts.limit);
}
}
