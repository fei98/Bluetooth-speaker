#pragma once
#include <atomic>
#include <driver/i2s.h>
#include <esp_a2dp_api.h>
#include <esp_bt.h>
#include <esp_bt_main.h>
#include <esp_bt_device.h>
#include <esp_gap_bt_api.h>
#include <freertos/stream_buffer.h>
#include "preferences.h"
#include "playback.h"
#include "reminders.h"
#include "metadata.h"
#include "reconnect.h"
#include "phone_clock.h"

namespace speaker {
constexpr auto port=I2S_NUM_0;
static StreamBufferHandle_t buffer;
static std::atomic<bool> connected{false},streaming{false},audible{false},ready{false};
static std::atomic<uint32_t> rate{44100},frames{0},nonzero{0},dropped{0},starved{0};
static std::atomic<unsigned> peak{0};
static std::atomic<bool> musicVisible{false};
static std::atomic<uint32_t> lastSignal{0};
static MusicGate gate;
static void activity(bool sound){
    uint32_t now=millis();
    if(sound)lastSignal=now;
    musicVisible=gate.tick(now,connected,sound,true);
}
static void mute(){
    digitalWrite(panel::MUTE,HIGH);
    audible=false;
}
static void audioTask(void*){
    int16_t samples[512];
    uint32_t current=0;
    unsigned ramp=0;
    int gain=0;
    alarms::Beeper beeper;
    bool ringing=false;
    for(;;){
        uint32_t hz=rate.load();
        if(hz!=current){
            mute();
            ESP_ERROR_CHECK(i2s_set_clk(port,hz,I2S_BITS_PER_SAMPLE_16BIT,I2S_CHANNEL_STEREO));
            current=hz;
        }
        int level=alarms::tone.load();
        if(level){
            if(!ringing){
                mute();ringing=true;
                beeper.sample=0;
                alarms::samples=0;
                ESP_ERROR_CHECK(i2s_zero_dma_buffer(port));
                delay(25);
            }
            // Never queue stale music behind the alert.
            while(xStreamBufferReceive(buffer,samples,sizeof(samples),0)>0){}
            digitalWrite(panel::MUTE,LOW);
            beeper.fill(samples,256,hz,level);
            size_t wrote=0;
            if(i2s_write(port,samples,sizeof(samples),&wrote,pdMS_TO_TICKS(80))==ESP_OK)
                alarms::samples+=wrote/4;
            continue;
        }
        if(ringing){
            mute();ringing=false;gain=0;peak=0;
            ESP_ERROR_CHECK(i2s_zero_dma_buffer(port));
        }
        if(!streaming){
            activity(false);
            if(audible)mute();
            while(xStreamBufferReceive(buffer,samples,sizeof(samples),0)>0){}
            vTaskDelay(pdMS_TO_TICKS(5));
            continue;
        }
        if(!audible){
            if(xStreamBufferBytesAvailable(buffer)<8192){
                activity(false);
                vTaskDelay(pdMS_TO_TICKS(3));
                continue;
            }
            ESP_ERROR_CHECK(i2s_zero_dma_buffer(port));
            delay(25);
            if(!streaming||rate!=current)continue;
            ramp=0;
            digitalWrite(panel::MUTE,LOW);
            audible=true;
        }
        size_t n=xStreamBufferReceive(buffer,samples,sizeof(samples),pdMS_TO_TICKS(12));
        if(!n){
            activity(false);
            if(streaming)starved++;
            mute();
            continue;
        }
        uint32_t signal=0,high=0;
        int desired=gainTarget(prefs::gain.load());
        int inputPeak=0;
        for(size_t i=0;i<n/2;i+=2){
            if(ramp<1024)ramp++;
            int sum=int(samples[i])+samples[i+1];
            inputPeak=std::max(inputPeak,abs(sum));
            gain+=std::max(-5,std::min(5,desired-gain));
            int16_t mono=(sum*int(ramp)/1024)*gain/100000;
            samples[i]=samples[i+1]=mono;
            if(mono)signal++;
            high=std::max(high,unsigned(abs(int(mono))));
        }
        activity(inputPeak>=32);
        unsigned previous=peak.load();
        while(high>previous && !peak.compare_exchange_weak(previous,high)){}
        size_t written=0;
        if(i2s_write(port,samples,n,&written,pdMS_TO_TICKS(80))!=ESP_OK || written!=n){
            mute();
            dropped+=n/4;
        }else{
            frames+=written/4;
            nonzero+=signal;
        }
    }
}
static void pcm(const uint8_t *data,uint32_t len){
    if(!streaming || len%4)return;
    if(xStreamBufferSpacesAvailable(buffer)<len){
        dropped+=len/4;
        return;
    }
    dropped+=(len-xStreamBufferSend(buffer,data,len,0))/4;
}
static void event(esp_a2d_cb_event_t e,esp_a2d_cb_param_t *p){
    switch(e){
    case ESP_A2D_PROF_STATE_EVT:
        if(p->a2d_prof_stat.init_state==ESP_A2D_INIT_SUCCESS){

            ready=true;
            Serial.println("A2DP READY");
        }
        break;
    case ESP_A2D_CONNECTION_STATE_EVT:
        reconnect::onLink(p);
        connected=p->conn_stat.state==ESP_A2D_CONNECTION_STATE_CONNECTED;
        if(!connected){streaming=false;musicVisible=false;peak=0;}
        if(p->conn_stat.state==ESP_A2D_CONNECTION_STATE_DISCONNECTED)media::invalidate(true);

        Serial.printf("LINK state=%d\n",p->conn_stat.state);
        break;
    case ESP_A2D_AUDIO_CFG_EVT:{
        if(p->audio_cfg.mcc.type!=ESP_A2D_MCT_SBC)break;
        uint8_t f=p->audio_cfg.mcc.cie.sbc[0];
        rate=(f&0x10)?48000:(f&0x20)?44100:(f&0x40)?32000:16000;
        Serial.printf("SBC rate=%u flags=%02x\n",rate.load(),f);
        break;
    }
    case ESP_A2D_AUDIO_STATE_EVT:
        streaming=p->audio_stat.state==ESP_A2D_AUDIO_STATE_STARTED;
        Serial.printf("STREAM state=%d\n",p->audio_stat.state);
        break;
    default: break;
    }
}
static void gap(esp_bt_gap_cb_event_t e,esp_bt_gap_cb_param_t *p){
    if(e==ESP_BT_GAP_READ_REMOTE_NAME_EVT)reconnect::gotName(p);
    if(e==ESP_BT_GAP_AUTH_CMPL_EVT)Serial.printf("AUTH result=%d\n",p->auth_cmpl.stat);
}
static void begin(){
    i2s_config_t c={};
    c.mode=i2s_mode_t(I2S_MODE_MASTER|I2S_MODE_TX);
    c.sample_rate=44100;
    c.bits_per_sample=I2S_BITS_PER_SAMPLE_16BIT;
    c.channel_format=I2S_CHANNEL_FMT_RIGHT_LEFT;
    c.communication_format=I2S_COMM_FORMAT_STAND_I2S;
    c.dma_buf_count=8;
    c.dma_buf_len=128;
    c.tx_desc_auto_clear=true;
    i2s_pin_config_t pins={};
    pins.mck_io_num=I2S_PIN_NO_CHANGE;
    pins.bck_io_num=25;
    pins.ws_io_num=33;
    pins.data_out_num=32;
    pins.data_in_num=I2S_PIN_NO_CHANGE;
    ESP_ERROR_CHECK(i2s_driver_install(port,&c,0,nullptr));
    ESP_ERROR_CHECK(i2s_set_pin(port,&pins));
    ESP_ERROR_CHECK(i2s_zero_dma_buffer(port));
    buffer=xStreamBufferCreate(16384,4);
    if(!buffer||xTaskCreatePinnedToCore(audioTask,"i2s",4096,nullptr,5,nullptr,1)!=pdPASS)abort();
    if(!prefs::opts.bluetooth)return;
    reconnect::begin();
    // Link the Arduino BT HAL so initArduino retains the controller memory.
    if(btStarted())abort();
    ESP_ERROR_CHECK(esp_bt_controller_mem_release(ESP_BT_MODE_BLE));
    esp_bt_controller_config_t controller=BT_CONTROLLER_INIT_CONFIG_DEFAULT();
    controller.mode=ESP_BT_MODE_CLASSIC_BT;
    ESP_ERROR_CHECK(esp_bt_controller_init(&controller));
    ESP_ERROR_CHECK(esp_bt_controller_enable(ESP_BT_MODE_CLASSIC_BT));
    ESP_ERROR_CHECK(esp_bluedroid_init());
    ESP_ERROR_CHECK(esp_bluedroid_enable());
    ESP_ERROR_CHECK(esp_bt_dev_set_device_name(prefs::deviceName));
    ESP_ERROR_CHECK(esp_bt_gap_register_callback(gap));
    esp_bt_io_cap_t cap=ESP_BT_IO_CAP_NONE;
    ESP_ERROR_CHECK(esp_bt_gap_set_security_param(ESP_BT_SP_IOCAP_MODE,&cap,sizeof(cap)));
    esp_bt_cod_t cod={};
    cod.major=ESP_BT_COD_MAJOR_DEV_AV;
    cod.minor=5;
    cod.service=ESP_BT_COD_SRVC_RENDERING|ESP_BT_COD_SRVC_AUDIO;
    ESP_ERROR_CHECK(esp_bt_gap_set_cod(cod,ESP_BT_SET_COD_ALL));
    media::begin();
    phoneClock::begin();
    ESP_ERROR_CHECK(esp_a2d_register_callback(event));
    ESP_ERROR_CHECK(esp_a2d_sink_register_data_callback(pcm));
    ESP_ERROR_CHECK(esp_a2d_sink_init());
}
}
