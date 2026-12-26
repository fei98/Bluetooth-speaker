#pragma once
#include <esp_spp_api.h>
#include "clock_protocol.h"

namespace phoneClock {
struct Request {
    uint32_t handle;
    int64_t value;
    int64_t received;
};
static QueueHandle_t inbox;
static void event(esp_spp_cb_event_t e,esp_spp_cb_param_t *p){
    static uint32_t client=0;
    static char line[20];
    static size_t length=0;
    switch(e){
    case ESP_SPP_INIT_EVT:
        if(p->init.status==ESP_SPP_SUCCESS)
            esp_spp_start_srv(ESP_SPP_SEC_AUTHENTICATE|ESP_SPP_SEC_ENCRYPT,ESP_SPP_ROLE_SLAVE,0,"Pixel Clock");
        break;
    case ESP_SPP_START_EVT:
        Serial.printf("PHONE server=%d\n",p->start.status);
        break;
    case ESP_SPP_SRV_OPEN_EVT:
        if(p->srv_open.status!=ESP_SPP_SUCCESS)break;
        if(client || !reconnect::bonded(p->srv_open.rem_bda)){
            esp_spp_disconnect(p->srv_open.handle);
            break;
        }
        client=p->srv_open.handle;
        length=0;
        Serial.println("PHONE open");
        break;
    case ESP_SPP_CLOSE_EVT:
        if(p->close.handle==client){client=0;length=0;}
        break;
    case ESP_SPP_DATA_IND_EVT:
        if(!client || p->data_ind.handle!=client)break;
        for(int i=0;i<p->data_ind.len;i++){
            const char c=p->data_ind.data[i];
            if(c=='\n'){
                if((length==13||length==18)&&!memcmp(line,"PB1 ",4)){
                    int64_t ms=length==13?protocol::parseTime(line+4,9):protocol::parseEpoch(line+4,14);
                    Request req={client,ms,esp_timer_get_time()/1000};
                    if(ms>=0)xQueueSend(inbox,&req,0);
                }
                length=0;
            }else if(length<sizeof(line))line[length++]=c;
        }
        break;
    default: break;
    }
}
static void begin(){
    inbox=xQueueCreate(2,sizeof(Request));
    if(!inbox)abort();
    ESP_ERROR_CHECK(esp_spp_register_callback(event));
    ESP_ERROR_CHECK(esp_spp_init(ESP_SPP_MODE_CB));
}
static void tick(protocol::Clock &clock){
    Request req;
    if(xQueueReceive(inbox,&req,0)==pdTRUE){
        if(req.value>=protocol::day)clock.setDateTime(req.value/protocol::day,req.value%protocol::day,req.received);
        else clock.set(req.value,req.received);
        static uint8_t ok[]="PB1 OK\n";
        esp_spp_write(req.handle,sizeof(ok)-1,ok);
        Serial.println("TIME source=PHONE UTC+08");
    }
}
}
