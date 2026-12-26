#pragma once
#include <atomic>
#include <esp_wifi.h>
#include <esp_event.h>
#include <esp_netif.h>
#include <esp_sntp.h>
#include <sys/time.h>
#include <nvs.h>
#include "clock_protocol.h"

namespace netClock {
static protocol::Network saved={},candidate={};
static bool pending=false,initialized=false,running=false;
static uint32_t due=0,deadline=0;
static unsigned failures=0;
static std::atomic<bool> timed{false};
static esp_netif_t *station=nullptr;
enum class Phase { Idle, Joining, Query, Scanning };
static Phase phase=Phase::Idle;
static std::atomic<int> scanStatus{-1};
static bool scanRequested=false;
enum class Result {None,Working,Connected,Synced,JoinError,TimeError,StorageError};
static Result result=Result::None;
static int lastSync=-1;
static uint32_t syncCount=0;

static void onScan(void*,esp_event_base_t,int32_t,void* data){
    const auto *event=static_cast<const wifi_event_sta_scan_done_t*>(data);
    scanStatus=event && !event->status?0:1;
}
// A saved SSID or an earlier successful time sync is not a live connection.
static bool connected(){
    if(!running||!station||phase!=Phase::Query||!esp_netif_is_netif_up(station))return false;
    esp_netif_ip_info_t ip={};
    return esp_netif_get_ip_info(station,&ip)==ESP_OK&&ip.ip.addr!=0;
}
static void identify(){
    Serial.printf("PBSETUP 1 configured=%d\n",int(saved.ssid[0]!=0));
}
static void requestScan(bool playing){
    if(playing){Serial.println("SCAN fail=playing");return;}
    if(phase==Phase::Scanning || scanRequested){Serial.println("SCAN fail=busy");return;}
    scanRequested=true;
    if(phase!=Phase::Idle || pending)Serial.println("SCAN waiting");
}

static bool store(const protocol::Network *network){
    nvs_handle_t h;
    if(nvs_open("shop",NVS_READWRITE,&h)!=ESP_OK)return false;
    auto err=network?nvs_set_blob(h,"wifi",network,sizeof(*network)):nvs_erase_key(h,"wifi");
    if(!network && err==ESP_ERR_NVS_NOT_FOUND)err=ESP_OK;
    if(err==ESP_OK)err=nvs_commit(h);
    nvs_close(h);
    return err==ESP_OK;
}
static void begin(){
    nvs_handle_t h;
    if(nvs_open("shop",NVS_READONLY,&h)==ESP_OK){
        size_t n=sizeof(saved);
        if(nvs_get_blob(h,"wifi",&saved,&n)!=ESP_OK || n!=sizeof(saved))saved={};
        nvs_close(h);
    }
    due=millis()+4200;
    Serial.printf("WIFI configured=%d\n",int(saved.ssid[0]!=0));
}
static void stop(){
    if(phase==Phase::Scanning){
        if(scanStatus<0)esp_wifi_scan_stop();
        esp_wifi_clear_ap_list();
    }
    if(phase==Phase::Query)esp_sntp_stop();
    if(running){
        esp_wifi_stop();
        // Let queued Wi-Fi events drain before the driver releases its resources.
        delay(80);
        esp_wifi_deinit();
        running=false;
    }
    phase=Phase::Idle;
}
static void retry(const char *reason){
    result=!strcmp(reason,"ntp")||!strcmp(reason,"date")?Result::TimeError:
           !strcmp(reason,"storage")?Result::StorageError:Result::JoinError;
    stop();
    if(pending){candidate={};pending=false;}
    uint32_t wait=failures==0?30000:failures==1?120000:900000;
    if(failures<3)failures++;
    due=millis()+wait;
    Serial.printf("WIFI fail=%s retry=%u heap=%u\n",reason,wait/1000,ESP.getFreeHeap());
}
static void configure(const protocol::Network &network){
    scanRequested=false;
    if(phase==Phase::Scanning)Serial.println("SCAN fail=cancelled");
    stop();
    result=Result::Working;
    candidate=network;
    pending=true;
    failures=0;
    due=millis();
    Serial.println("WIFI testing");
}
static void forget(){
    scanRequested=false;
    if(phase==Phase::Scanning)Serial.println("SCAN fail=cancelled");
    stop();
    pending=false;
    candidate={};
    result=Result::None;
    if(store(nullptr)){saved={};Serial.println("WIFI cleared");}
    else Serial.println("WIFI fail=storage");
}
static esp_err_t startRadio(bool forScan){
    if(!initialized){
        esp_err_t err=esp_netif_init();
        if(err!=ESP_OK)return err;
        err=esp_event_loop_create_default();
        if(err!=ESP_OK && err!=ESP_ERR_INVALID_STATE)return err;
        err=esp_event_handler_register(WIFI_EVENT,WIFI_EVENT_SCAN_DONE,onScan,nullptr);
        if(err!=ESP_OK)return err;
        station=esp_netif_create_default_wifi_sta();
        if(!station)return ESP_ERR_NO_MEM;
        initialized=true;
    }
    wifi_init_config_t init=WIFI_INIT_CONFIG_DEFAULT();
    init.static_rx_buf_num=3;
    init.dynamic_rx_buf_num=8;
    init.dynamic_tx_buf_num=8;
    // Limit the transmit cache on the WROOM board without PSRAM.
    init.cache_tx_buf_num=2;
    init.mgmt_sbuf_num=6;
    init.rx_ba_win=3;
    init.ampdu_tx_enable=0;
    init.ampdu_rx_enable=0;
    init.tx_buf_type=1;
    init.static_tx_buf_num=0;
    init.nvs_enable=0;
    esp_err_t err=esp_wifi_init(&init);
    if(err!=ESP_OK)return err;
    running=true;
    Serial.printf("WIFI initialized heap=%u\n",ESP.getFreeHeap());
    const auto &net=pending?candidate:saved;
    wifi_config_t config={};
    memcpy(config.sta.ssid,net.ssid,32);
    memcpy(config.sta.password,net.password,64);
    config.sta.threshold.authmode=net.password[0]?WIFI_AUTH_WPA2_PSK:WIFI_AUTH_OPEN;
    config.sta.pmf_cfg.capable=true;
    if((err=esp_wifi_set_storage(WIFI_STORAGE_RAM))!=ESP_OK)return err;
    if((err=esp_wifi_set_mode(WIFI_MODE_STA))!=ESP_OK)return err;
    if(forScan)return esp_wifi_start();
    if((err=esp_wifi_set_config(WIFI_IF_STA,&config))!=ESP_OK)return err;
    if((err=esp_wifi_start())!=ESP_OK)return err;
    return esp_wifi_connect();
}
static void startScan(){
    scanRequested=false;
    Serial.println("SCAN begin");
    esp_err_t err=startRadio(true);
    if(err==ESP_OK){
        wifi_scan_config_t config={};
        config.scan_type=WIFI_SCAN_TYPE_ACTIVE;
        config.scan_time.active.min=45;
        config.scan_time.active.max=130;
        config.show_hidden=false;
        scanStatus=-1;
        err=esp_wifi_scan_start(&config,false);
    }
    if(err!=ESP_OK){
        stop();
        Serial.printf("SCAN fail=%s\n",esp_err_to_name(err));
        return;
    }
    phase=Phase::Scanning;
    deadline=millis()+12000;
}
static void finishScan(){
    uint16_t count=0;
    auto err=esp_wifi_scan_get_ap_num(&count);
    // The SDK returns the strongest APs first. Bound RAM in crowded areas.
    if(count>48)count=48;
    auto *records=count?static_cast<wifi_ap_record_t*>(calloc(count,sizeof(wifi_ap_record_t))):nullptr;
    if(count && !records)err=ESP_ERR_NO_MEM;
    if(count && err==ESP_OK)err=esp_wifi_scan_get_ap_records(&count,records);
    unsigned sent=0;
    if(err==ESP_OK){
        constexpr char hex[]="0123456789abcdef";
        for(int i=0;i<count;i++){
            const auto &ap=records[i];
            size_t n=strnlen(reinterpret_cast<const char*>(ap.ssid),32);
            if(!n)continue;
            char name[65]={};
            for(size_t k=0;k<n;k++){
                name[2*k]=hex[ap.ssid[k]>>4];
                name[2*k+1]=hex[ap.ssid[k]&15];
            }
            Serial.printf("PBAP %s %d %d\n",name,int(ap.rssi),int(ap.authmode));
            ++sent;
        }
    }
    free(records);
    Serial.flush();
    if(count && err==ESP_OK)phase=Phase::Idle;
    stop();
    if(err==ESP_OK)Serial.printf("SCAN done=%u\n",sent);
    else Serial.printf("SCAN fail=%s\n",esp_err_to_name(err));
}
static void tick(protocol::Clock &clock,bool playing){
    uint32_t now=millis();
    if(phase==Phase::Scanning){
        if(playing || scanStatus>0 || int32_t(now-deadline)>=0){
            stop();
            Serial.println(playing?"SCAN fail=playing":"SCAN fail=timeout");
        }else if(scanStatus==0)finishScan();
        return;
    }
    if(phase==Phase::Idle){
        if(scanRequested && !pending){
            if(playing){scanRequested=false;Serial.println("SCAN fail=playing");}
            else startScan();
            return;
        }
        if(!pending && !saved.ssid[0])return;
        if(playing || int32_t(now-due)<0)return;
        result=Result::Working;
        Serial.printf("WIFI joining heap=%u largest=%u\n",ESP.getFreeHeap(),ESP.getMaxAllocHeap());
        esp_err_t err=startRadio(false);
        if(err!=ESP_OK){retry(esp_err_to_name(err));return;}
        phase=Phase::Joining;
        deadline=millis()+18000;
        return;
    }
    if(phase==Phase::Joining){
        esp_netif_ip_info_t ip={};
        if(esp_netif_is_netif_up(station)&&esp_netif_get_ip_info(station,&ip)==ESP_OK&&ip.ip.addr){
            if(pending){
                if(!store(&candidate)){retry("storage");return;}
                saved=candidate;
                candidate={};
                pending=false;
                Serial.println("WIFI saved");
            }
            Serial.printf("WIFI connected heap=%u\n",ESP.getFreeHeap());
            result=Result::Connected;
            timed=false;
            esp_sntp_setoperatingmode(ESP_SNTP_OPMODE_POLL);
            esp_sntp_setservername(0,"ntp.aliyun.com");
            esp_sntp_setservername(1,"ntp.tencent.com");
            esp_sntp_setservername(2,"cn.pool.ntp.org");
            esp_sntp_set_time_sync_notification_cb([](timeval*){timed=true;});
            esp_sntp_init();
            phase=Phase::Query;
            deadline=now+22000;
        }else if(int32_t(now-deadline)>=0)retry("join");
    }else if(timed){
        timeval tv={};
        gettimeofday(&tv,nullptr);
        if(tv.tv_sec<1704067200){retry("date");return;}
        int ms=((int64_t(tv.tv_sec)+28800)%86400)*1000+tv.tv_usec/1000;
        clock.setDateTime(int((int64_t(tv.tv_sec)+28800)/86400),ms,esp_timer_get_time()/1000);
        result=Result::Synced;lastSync=ms/1000;++syncCount;
        failures=0;
        due=now+21600000;
        stop();
        Serial.printf("TIME source=NTP UTC+08 heap=%u\n",ESP.getFreeHeap());
    }else if(int32_t(now-deadline)>=0)retry("ntp");
}
}
