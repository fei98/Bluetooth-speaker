#pragma once
#include <esp_avrc_api.h>
#include <atomic>
#include "captions.h"
#include "track_progress.h"

// Only copy callback-owned data here. All rendering runs on the Arduino loop.
namespace media {
static Field fields[3]={};
static uint8_t changedMask=0;
static bool linePending=false,clearPending=false;
static portMUX_TYPE guard=portMUX_INITIALIZER_UNLOCKED;
static std::atomic<bool> online{false},request{false};
static TrackProgress timeline;
// Only the display loop reads these two values, copied together in update().
static uint32_t duration=0,position=TrackProgress::unknown;
static void invalidate(bool hard){
    uint32_t now=millis();
    portENTER_CRITICAL(&guard);
    memset(fields,0,sizeof(fields));
    changedMask=0;
    linePending=true;
    clearPending|=hard;
    if(hard)timeline.clear();
    else timeline.boundary(now);
    portEXIT_CRITICAL(&guard);
}
static std::atomic<uint32_t> notifications{0},responses{0};
static std::atomic<bool> watching{false};
static std::atomic<int> incoming{-1},playState{-1};
static void reportVolume(esp_avrc_rn_rsp_t type){
    esp_avrc_rn_param_t value={};
    value.volume=(prefs::gain.load()*127+50)/100;
    esp_avrc_tg_send_rn_rsp(ESP_AVRC_RN_VOLUME_CHANGE,type,&value);
}
static void volume(int percent,bool local=true){
    percent=std::max(0,std::min(100,percent));
    prefs::gain=percent;
    prefs::opts.volume=percent;
    prefs::change();
    if(local){
        bool sync=watching.exchange(false);
        if(sync)reportVolume(ESP_AVRC_RN_RSP_CHANGED);
        Serial.printf("VOLUME local=%d notify=%d\n",percent,sync);
    }
}
static void target(esp_avrc_tg_cb_event_t e,esp_avrc_tg_cb_param_t *p){
    if(e==ESP_AVRC_TG_CONNECTION_STATE_EVT){watching=false;incoming=-1;}
    if(e==ESP_AVRC_TG_SET_ABSOLUTE_VOLUME_CMD_EVT){
        incoming=(p->set_abs_vol.volume*100+63)/127;
        Serial.printf("VOLUME remote=%d\n",incoming.load());
    }
    if(e==ESP_AVRC_TG_REGISTER_NOTIFICATION_EVT&&p->reg_ntf.event_id==ESP_AVRC_RN_VOLUME_CHANGE){
        watching=true;
        reportVolume(ESP_AVRC_RN_RSP_INTERIM);
    }
}
static bool press(int key){
    if(!online)return false;
    if(esp_avrc_ct_send_passthrough_cmd(12,key,ESP_AVRC_PT_CMD_STATE_PRESSED)!=ESP_OK)return false;
    if(key==ESP_AVRC_PT_CMD_FORWARD||key==ESP_AVRC_PT_CMD_BACKWARD){
        invalidate(true);
        request=true;
    }
    return esp_avrc_ct_send_passthrough_cmd(13,key,ESP_AVRC_PT_CMD_STATE_RELEASED)==ESP_OK;
}
static void subscribe(){
    esp_avrc_ct_send_register_notification_cmd(1,ESP_AVRC_RN_TRACK_CHANGE,0);
}
static void callback(esp_avrc_ct_cb_event_t event,esp_avrc_ct_cb_param_t *param){
    switch(event){
    case ESP_AVRC_CT_PASSTHROUGH_RSP_EVT:
        Serial.printf("CONTROL key=%u state=%u\n",param->psth_rsp.key_code,param->psth_rsp.key_state);
        break;
    case ESP_AVRC_CT_CONNECTION_STATE_EVT:{
        online=param->conn_stat.connected;
        playState=-1;
        invalidate(true);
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
        if(esp_avrc_rn_evt_bit_mask_operation(ESP_AVRC_BIT_MASK_OP_TEST,&caps,ESP_AVRC_RN_PLAY_STATUS_CHANGE))
            esp_avrc_ct_send_register_notification_cmd(14,ESP_AVRC_RN_PLAY_STATUS_CHANGE,0);
        if(esp_avrc_rn_evt_bit_mask_operation(ESP_AVRC_BIT_MASK_OP_TEST,&caps,ESP_AVRC_RN_PLAY_POS_CHANGED))
            esp_avrc_ct_send_register_notification_cmd(15,ESP_AVRC_RN_PLAY_POS_CHANGED,1);
        break;
    }
    case ESP_AVRC_CT_CHANGE_NOTIFY_EVT:
        if(param->change_ntf.event_id==ESP_AVRC_RN_TRACK_CHANGE){
            invalidate(false);
            ++notifications;
            request=true;
            subscribe();
        }else if(param->change_ntf.event_id==ESP_AVRC_RN_PLAY_STATUS_CHANGE){
            playState=param->change_ntf.event_parameter.playback;
            if(playState==ESP_AVRC_PLAYBACK_PLAYING)request=true;
            esp_avrc_ct_send_register_notification_cmd(14,ESP_AVRC_RN_PLAY_STATUS_CHANGE,0);
        }else if(param->change_ntf.event_id==ESP_AVRC_RN_PLAY_POS_CHANGED){
            if(!online)break;
            portENTER_CRITICAL(&guard);
            timeline.setPosition(param->change_ntf.event_parameter.play_pos);
            portEXIT_CRITICAL(&guard);
            esp_avrc_ct_send_register_notification_cmd(15,ESP_AVRC_RN_PLAY_POS_CHANGED,1);
        }
        break;
    case ESP_AVRC_CT_METADATA_RSP_EVT:{
        if(!online)break;
        const auto &data=param->meta_rsp;
        if(data.attr_id==ESP_AVRC_MD_ATTR_PLAYING_TIME && data.attr_text && data.attr_length>0 && data.attr_length<=9){
            uint32_t n=0;
            for(int i=0;i<data.attr_length;++i){
                if(data.attr_text[i]<'0'||data.attr_text[i]>'9'){n=0;break;}
                n=n*10+data.attr_text[i]-'0';
            }
            portENTER_CRITICAL(&guard);
            timeline.setDuration(n);
            portEXIT_CRITICAL(&guard);
            break;
        }
        int idx=data.attr_id==ESP_AVRC_MD_ATTR_TITLE?0:data.attr_id==ESP_AVRC_MD_ATTR_ARTIST?1:data.attr_id==ESP_AVRC_MD_ATTR_ALBUM?2:-1;
        if(idx<0 || data.attr_length<0 || (!data.attr_text&&data.attr_length))break;
        size_t n=std::min<size_t>(capacity-1,data.attr_length);
        while(n && !data.attr_text[n-1])--n;
        if(blankText(data.attr_text,n))n=0;
        portENTER_CRITICAL(&guard);
        Field &f=fields[idx];
        if(strlen(f.text)!=n || (n && memcmp(f.text,data.attr_text,n)!=0)){
            if(n)memcpy(f.text,data.attr_text,n);
            f.text[n]=0;
            ++f.revision;
            changedMask|=1<<idx;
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
    ESP_ERROR_CHECK(esp_avrc_tg_init());
    ESP_ERROR_CHECK(esp_avrc_tg_register_callback(target));
    esp_avrc_rn_evt_cap_mask_t events={};
    esp_avrc_rn_evt_bit_mask_operation(ESP_AVRC_BIT_MASK_OP_SET,&events,ESP_AVRC_RN_VOLUME_CHANGE);
    esp_avrc_tg_set_rn_evt_cap(&events);
    ESP_ERROR_CHECK(esp_avrc_ct_register_callback(callback));
}
static bool update(bool playing){
    static uint32_t last=0;
    static uint8_t transaction=2;
    static bool wasPlaying=false;
    uint32_t now=millis();
    static uint32_t lastText=0,lastReport=0;
    static unsigned polls=0;
    bool notified=online&&request.exchange(false);
    if(online && (notified || (playing && (!wasPlaying || now-last>=750)))){
        last=now;
        // Retry the text attributes alone when the player stops updating.
        bool textOnly=!notified&&playing&&now-lastText>=6000&&(polls%3==2);
        uint8_t attrs=ESP_AVRC_MD_ATTR_TITLE|ESP_AVRC_MD_ATTR_ARTIST|ESP_AVRC_MD_ATTR_ALBUM;
        if(!textOnly)attrs|=ESP_AVRC_MD_ATTR_PLAYING_TIME;
        ++polls;
        auto err=esp_avrc_ct_send_metadata_cmd(transaction,attrs);
        transaction=transaction==11?2:transaction+1;
        if(err!=ESP_OK)Serial.printf("AVRCP request error=%d\n",int(err));
    }
    wasPlaying=playing;
    // Snapshot the callback fields and the boundary together. The displayed
    // copy remains intact while the AVRCP response is incomplete.
    Field snapshot[3];
    portENTER_CRITICAL(&guard);
    timeline.expire(now);
    duration=timeline.duration;
    position=timeline.position;
    uint8_t changed=changedMask;
    bool boundary=linePending,hard=clearPending;
    if(boundary||changed)memcpy(snapshot,fields,sizeof(snapshot));
    changedMask=0;linePending=clearPending=false;
    portEXIT_CRITICAL(&guard);
    if(playing&&now-lastReport>=5000){
        lastReport=now;
        Serial.printf("CAPTION enabled=%d field=%d bytes=%u polls=%u replies=%u changes=%u age_ms=%u progress=%d\n",
            int(prefs::opts.lyrics),captions.focus,unsigned(strlen(captions.primary())),polls,
            responses.load(),notifications.load(),unsigned(now-lastText),int(duration&&position<=duration));
    }
    if(!boundary&&!changed)return captions.expire(now);
    for(int i=0;i<3;i++)if(changed&(1<<i)){
        Serial.printf("META field=%d bytes=%u changes=%u events=%u responses=%u\n",
                      i,unsigned(strlen(snapshot[i].text)),snapshot[i].revision,notifications.load(),responses.load());
    }
    bool dirty=captions.accept(now,snapshot,changed,boundary,hard);
    if(dirty&&*captions.primary())lastText=now;
    return dirty;
}
}
