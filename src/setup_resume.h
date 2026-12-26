#pragma once
#ifdef ARDUINO_ARCH_ESP32
#include <soc/esp32/rtc.h>
#endif

// After SoftAP shutdown a warm restart restores the radio and audio clocks.
// Keep only timing and UI state in RTC RAM, never network credentials.
namespace setupResume {
struct Snapshot {
    uint32_t marker;
    int timeMs,dayNo;
    uint32_t snooze[alarms::count];
    uint8_t pending;
    int64_t rtcMs;
    int lastSync;
    int result;
    uint32_t nextSync;
    int reconnect;
};
constexpr uint32_t marker=0x53503133;
RTC_NOINIT_ATTR static Snapshot saved;
static int64_t rtc(){return esp_rtc_get_time_us()/1000;}
static bool restore(){
    if(esp_reset_reason()!=ESP_RST_SW||saved.marker!=marker){
        saved.marker=0;
        return false;
    }
    saved.marker=0;
    int64_t elapsed=rtc()-saved.rtcMs;
    if(saved.timeMs>=0&&elapsed>=0&&elapsed<30000){
        int64_t local=saved.timeMs+elapsed,now=esp_timer_get_time()/1000;
        if(saved.dayNo>=0)wallClock.setDateTime(saved.dayNo+local/protocol::day,local%protocol::day,now);
        else wallClock.set(local%protocol::day,now);
    }
    if(elapsed>=0&&elapsed<30000){
        alarms::schedule.pending=saved.pending;
        for(int i=0;i<alarms::count;i++)alarms::schedule.due[i]=millis()+
            uint32_t(std::max<int64_t>(0,int64_t(saved.snooze[i])-elapsed));
    }
    reconnect::resumeOverride=saved.reconnect;
    netClock::lastSync=saved.lastSync;
    Serial.printf("PORTAL resumed elapsed=%ld clock=%d reconnect=%d\n",
                  long(elapsed),int(wallClock.offset>=0),saved.reconnect);
    return true;
}
static void resultPage(){
    // Preserve the existing sync interval. Let A2DP resume before another Wi-Fi attempt.
    if(wallClock.offset>=0)netClock::due=millis()+saved.nextSync;
    if(saved.result<0)return;
    netClock::result=netClock::Result(saved.result);
    controls::group=2;controls::item=0;
    controls::show(controls::Result);
}
static void finish(){
    if(alarms::schedule.active>=0||!portal::restartPending||netClock::pending||netClock::phase!=netClock::Phase::Idle)return;
    bool submitted=controls::page==controls::Result;
    const char *reason=submitted?controls::status():controls::page==controls::Note?controls::message:"已退出配网";
    screen::box(0,0,480,320,screen::p.bg);
    screen::center(106,reason,24,screen::p.ink);
    screen::center(172,"正在重启并恢复时钟",22,screen::p.accent);
    prefs::save(true);
    speaker::mute();
    delay(850);
    int64_t now=esp_timer_get_time()/1000;
    saved.timeMs=wallClock.offset<0?-1:int((wallClock.offset+now)%protocol::day);
    saved.rtcMs=rtc();
    saved.dayNo=wallClock.dayNumber(now);
    saved.pending=alarms::schedule.pending;
    for(int i=0;i<alarms::count;i++)
        saved.snooze[i]=std::max(0,int32_t(alarms::schedule.due[i]-millis()));
    saved.lastSync=netClock::lastSync;
    int32_t remaining=int32_t(netClock::due-millis());
    saved.nextSync=remaining>60000?uint32_t(remaining):60000u;
    saved.result=submitted?int(netClock::result):-1;
    saved.reconnect=reconnect::resumeLink?1:0;
    saved.marker=marker;
    Serial.println("PORTAL restarting");
    Serial.flush();
    ESP.restart();
}
}
