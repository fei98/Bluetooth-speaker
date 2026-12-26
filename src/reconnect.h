#pragma once
#include <nvs.h>
#include "link_policy.h"

namespace reconnect {
struct Event {
    esp_a2d_connection_state_t state;
    esp_bd_addr_t address;
    bool lost;
};
static QueueHandle_t events;
static esp_bd_addr_t target = {};
static bool known = false, started = false, established = false;
static esp_a2d_connection_state_t state = ESP_A2D_CONNECTION_STATE_DISCONNECTED;
static ReconnectPlan plan;
static esp_bd_addr_t active={},nextPeer={};
static bool switching=false,pairing=false,localDrop=false,rejectOld=false;
static uint32_t deadline, nextAttempt;
static bool pausedForSetup=false,resumeLink=false;
static int resumeOverride=-1;
static int visibility=-1;
static char activeName[40]={};
struct Name { esp_bd_addr_t addr;char label[40]; };
static QueueHandle_t names;
static void keyFor(const uint8_t* a,char *key){
    snprintf(key,15,"n%02x%02x%02x%02x%02x%02x",a[0],a[1],a[2],a[3],a[4],a[5]);
}
static void lookup(const uint8_t* addr,char *label){
    char key[15];keyFor(addr,key);
    nvs_handle_t h;
    size_t n=40;
    if(nvs_open("shop",NVS_READONLY,&h)==ESP_OK){
        bool ok=nvs_get_str(h,key,label,&n)==ESP_OK&&label[0];
        nvs_close(h);
        if(ok)return;
    }
    snprintf(label,40,"BT %02X%02X%02X",addr[3],addr[4],addr[5]);
}
static void gotName(esp_bt_gap_cb_param_t *p){
    auto &r=p->read_rmt_name;
    if(r.stat!=ESP_BT_STATUS_SUCCESS||!r.rmt_name[0])return;
    Name name={};
    memcpy(name.addr,r.bda,6);
    snprintf(name.label,sizeof(name.label),"%.39s",reinterpret_cast<char*>(r.rmt_name));
    xQueueSend(names,&name,0);
}

static bool bonded(const uint8_t *address) {
    int n=esp_bt_gap_get_bond_device_num();
    esp_bd_addr_t peers[16];
    if(n<1 || n>16 || esp_bt_gap_get_bond_device_list(&n,peers)!=ESP_OK) return false;
    for(int i=0;i<n;i++) if(!memcmp(address,peers[i],6)) return true;
    return false;
}
static void begin(){
    names=xQueueCreate(2,sizeof(Name));
    if(!names)abort();
    events=xQueueCreate(12,sizeof(Event));
    if(!events) abort();
}
static void onLink(const esp_a2d_cb_param_t *p){
    Event e={};
    e.state=p->conn_stat.state;
    e.lost=e.state==ESP_A2D_CONNECTION_STATE_DISCONNECTED &&
           p->conn_stat.disc_rsn==ESP_A2D_DISC_RSN_ABNORMAL;
    memcpy(e.address,p->conn_stat.remote_bda,6);
    if(xQueueSend(events,&e,0)!=pdTRUE) Serial.println("RECONNECT event overflow");
}
static void remember(const uint8_t *address){
    if(known && !memcmp(target,address,6)) return;
    memcpy(target,address,6);
    known=true;
    nvs_handle_t h;
    esp_err_t err=nvs_open("shop",NVS_READWRITE,&h);
    if(err==ESP_OK){
        err=nvs_set_blob(h,"peer",target,6);
        if(err==ESP_OK)err=nvs_commit(h);
        nvs_close(h);
    }
    Serial.printf("RECONNECT remember=%d\n",int(err));
}
static void load(){
    nvs_handle_t h;
    size_t size=6;
    if(nvs_open("shop",NVS_READONLY,&h)==ESP_OK){
        known=nvs_get_blob(h,"peer",target,&size)==ESP_OK && size==6;
        nvs_close(h);
    }
    if(known && !bonded(target))known=false;
    const int count=esp_bt_gap_get_bond_device_num();
    if(!known && count==1){
        int n=1;
        esp_bd_addr_t previous[1];
        if(esp_bt_gap_get_bond_device_list(&n,previous)==ESP_OK && n==1) remember(previous[0]);
    }
    Serial.printf("RECONNECT bonds=%d target=%d\n",count,int(known));
    bool reconnectNow=resumeOverride<0?bool(prefs::opts.automatic):resumeOverride!=0;
    if(known&&reconnectNow)plan.arm(millis());
    resumeOverride=-1;
    if(count==0){pairing=true;deadline=millis()+120000;}
}
static void disconnect(){
    plan.linked();switching=false;pairing=false;
    if(state!=ESP_A2D_CONNECTION_STATE_DISCONNECTED)
        localDrop=esp_a2d_sink_disconnect(active)==ESP_OK;
}
static void suspendForSetup(){
    resumeLink=known&&(established||plan.active||state==ESP_A2D_CONNECTION_STATE_CONNECTING);
    pausedForSetup=true;
    disconnect();
    visibility=-1;
}
static void resumeAfterSetup(){
    pausedForSetup=false;
    if(resumeLink&&known)plan.arm(millis());
    resumeLink=false;
    visibility=-1;
}
static void pair(){
    rejectOld=established;
    disconnect();
    pairing=true;
    deadline=millis()+120000;
}
static void selectPeer(const uint8_t *addr){
    disconnect();
    memcpy(nextPeer,addr,6);
    switching=true;nextAttempt=millis();deadline=millis()+15000;
}
static void forget(esp_bd_addr_t addr){
    if(!memcmp(addr,active,6))disconnect();
    char key[15];keyFor(addr,key);
    nvs_handle_t h;
    if(nvs_open("shop",NVS_READWRITE,&h)==ESP_OK){
        nvs_erase_key(h,key);
        if(!memcmp(addr,target,6)){known=false;plan.linked();nvs_erase_key(h,"peer");}
        nvs_commit(h);nvs_close(h);
    }
    esp_bt_gap_remove_bond_device(addr);
}
static void tick(bool ready){
    if(!ready)return;
    if(!started){started=true;load();}
    Name name;
    while(xQueueReceive(names,&name,0)==pdTRUE){
        if(memcmp(name.addr,active,6)||!bonded(name.addr)||!strcmp(activeName,name.label))continue;
        strcpy(activeName,name.label);
        char key[15];keyFor(active,key);
        nvs_handle_t h;
        if(nvs_open("shop",NVS_READWRITE,&h)==ESP_OK){
            nvs_set_str(h,key,activeName);nvs_commit(h);nvs_close(h);
        }
    }
    Event e;
    while(xQueueReceive(events,&e,0)==pdTRUE){
        state=e.state;
        memcpy(active,e.address,6);
        visibility=-1;
        if(state==ESP_A2D_CONNECTION_STATE_CONNECTED){
            if(pausedForSetup||(switching&&memcmp(e.address,nextPeer,6))||(pairing&&rejectOld&&known&&!memcmp(e.address,target,6))){
                esp_a2d_sink_disconnect(active);
                continue;
            }
            localDrop=false;
            switching=pairing=false;
            lookup(active,activeName);
            esp_bt_gap_read_remote_name(active);
            established=true;
            plan.linked();
            remember(e.address);
        }else if(state==ESP_A2D_CONNECTION_STATE_DISCONNECTED){
            plan.disconnected(millis(),established,e.lost&&!localDrop&&!pausedForSetup&&prefs::opts.automatic&&!switching&&!pairing);
            localDrop=false;
            activeName[0]=0;
            Serial.printf("RECONNECT lost=%d pending=%d\n",int(e.lost),int(plan.active));
            established=false;
        }
    }
    if((pairing||switching)&&int32_t(millis()-deadline)>=0)pairing=switching=false;
    bool free=state==ESP_A2D_CONNECTION_STATE_DISCONNECTED;
    int want=pausedForSetup||!free||switching?0:pairing?2:1;
    if(visibility!=want && esp_bt_gap_set_scan_mode(want?ESP_BT_CONNECTABLE:ESP_BT_NON_CONNECTABLE,
        want==2?ESP_BT_GENERAL_DISCOVERABLE:ESP_BT_NON_DISCOVERABLE)==ESP_OK)visibility=want;
    if(pausedForSetup)return;
    if(free&&switching&&int32_t(millis()-nextAttempt)>=0){
        nextAttempt=millis()+5000;
        memcpy(active,nextPeer,6);
        if(esp_a2d_sink_connect(nextPeer)==ESP_OK)state=ESP_A2D_CONNECTION_STATE_CONNECTING;
        else switching=false;
    }
    if(known && !switching && !pairing && state==ESP_A2D_CONNECTION_STATE_DISCONNECTED && plan.take(millis())){
        if(!bonded(target)){plan.linked();return;}
        memcpy(active,target,6);
        auto err=esp_a2d_sink_connect(target);
        Serial.printf("RECONNECT attempt=%u result=%d\n",plan.attempts,int(err));
    }
}
}
