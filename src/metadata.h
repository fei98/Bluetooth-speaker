#pragma once
#include <esp_avrc_api.h>
#include <atomic>

// Only copy callback-owned data here. All rendering runs on the Arduino loop.
namespace media {
constexpr size_t capacity=384;
struct Field {
    char text[capacity];
    uint32_t revision;
};
static Field fields[3]={};
static portMUX_TYPE guard=portMUX_INITIALIZER_UNLOCKED;
static std::atomic<bool> online{false},request{false},reset{false};
static std::atomic<uint32_t> notifications{0},responses{0};
static void subscribe(){
    esp_avrc_ct_send_register_notification_cmd(1,ESP_AVRC_RN_TRACK_CHANGE,0);
}
static void callback(esp_avrc_ct_cb_event_t event,esp_avrc_ct_cb_param_t *param){
    switch(event){
    case ESP_AVRC_CT_CONNECTION_STATE_EVT:{
        online=param->conn_stat.connected;
        portENTER_CRITICAL(&guard);
        memset(fields,0,sizeof(fields));
        portEXIT_CRITICAL(&guard);
        reset=true;
        Serial.printf("AVRCP connected=%d\n",int(online.load()));
        if(online){
            esp_avrc_ct_send_get_rn_capabilities_cmd(0);
            request=true;
        }
        break;
    }
    case ESP_AVRC_CT_GET_RN_CAPABILITIES_RSP_EVT:{
        auto caps=param->get_rn_caps_rsp.evt_set;
        bool tracks=esp_avrc_rn_evt_bit_mask_operation(ESP_AVRC_BIT_MASK_OP_TEST,&caps,ESP_AVRC_RN_TRACK_CHANGE);
        Serial.printf("AVRCP notify=%d\n",tracks);
        if(tracks)subscribe();
        break;
    }
    case ESP_AVRC_CT_CHANGE_NOTIFY_EVT:
        if(param->change_ntf.event_id==ESP_AVRC_RN_TRACK_CHANGE){
            ++notifications;
            request=true;
            subscribe();
        }
        break;
    case ESP_AVRC_CT_METADATA_RSP_EVT:{
        const auto &data=param->meta_rsp;
        int idx=data.attr_id==ESP_AVRC_MD_ATTR_TITLE?0:data.attr_id==ESP_AVRC_MD_ATTR_ARTIST?1:data.attr_id==ESP_AVRC_MD_ATTR_ALBUM?2:-1;
        if(idx<0 || data.attr_length<0 || (!data.attr_text&&data.attr_length))break;
        size_t n=std::min<size_t>(capacity-1,data.attr_length);
        while(n && !data.attr_text[n-1])--n;
        portENTER_CRITICAL(&guard);
        Field &f=fields[idx];
        if(strlen(f.text)!=n || (n && memcmp(f.text,data.attr_text,n)!=0)){
            if(n)memcpy(f.text,data.attr_text,n);
            f.text[n]=0;
            ++f.revision;
        }
        portEXIT_CRITICAL(&guard);
        ++responses;
        break;
    }
    default: break;
    }
}
static void begin(){
    ESP_ERROR_CHECK(esp_avrc_ct_init());
    ESP_ERROR_CHECK(esp_avrc_ct_register_callback(callback));
}
static Field shown[3]={};
static int focus=0;
static bool update(bool playing){
    static uint32_t last=0,changedAt[3]={};
    static uint8_t transaction=2;
    static bool wasPlaying=false;
    uint32_t now=millis();
    bool dirty=reset.exchange(false);
    if(dirty){
        memset(shown,0,sizeof(shown));
        memset(changedAt,0,sizeof(changedAt));
        focus=0;
    }
    if(online && (request.exchange(false) || (playing && (!wasPlaying || now-last>=750)))){
        last=now;
        auto err=esp_avrc_ct_send_metadata_cmd(transaction,ESP_AVRC_MD_ATTR_TITLE|ESP_AVRC_MD_ATTR_ARTIST|ESP_AVRC_MD_ATTR_ALBUM);
        transaction=transaction==15?2:transaction+1;
        if(err!=ESP_OK)Serial.printf("AVRCP request error=%d\n",int(err));
    }
    wasPlaying=playing;
    bool changed[3]={};
    for(int i=0;i<3;i++){
        portENTER_CRITICAL(&guard);
        if(shown[i].revision!=fields[i].revision){
            shown[i]=fields[i];
            changed[i]=true;
        }
        portEXIT_CRITICAL(&guard);
    }
    for(int i=0;i<3;i++){
        if(!changed[i])continue;
        dirty=true;
        Serial.printf("META field=%d bytes=%u changes=%u events=%u responses=%u\n",
                      i,unsigned(strlen(shown[i].text)),shown[i].revision,notifications.load(),responses.load());
        if(i==0 || (!changed[0] && changedAt[i] && now-changedAt[i]<16000 && shown[i].text[0]))focus=i;
        changedAt[i]=now;
    }
    if(!shown[focus].text[0])focus=shown[0].text[0]?0:shown[1].text[0]?1:2;
    return dirty;
}
}
