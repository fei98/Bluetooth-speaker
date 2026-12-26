#pragma once
#include <esp_http_server.h>
#include <qrcode.h>
#include "mobile_page.h"

// Run the access point and the station in separate phases to limit radio memory.
namespace portal {
static httpd_handle_t server=nullptr;
static esp_netif_t *ap=nullptr;
static char ssid[24],password[20];
static char *list=nullptr;
static uint32_t expires,started;
static bool preparing=false,usedAP=false,restartPending=false;
static bool busy(){return preparing||server;}
static void prepare(){
    netClock::scanRequested=false;
    netClock::stop();
    preparing=true;
    started=millis();
    if(speaker::ready)reconnect::suspendForSetup();
}
static bool settled(){
    return millis()-started>=1600&&!speaker::connected&&
           reconnect::state==ESP_A2D_CONNECTION_STATE_DISCONNECTED&&ESP.getFreeHeap()>=58400;
}
static std::atomic<bool> submitted{false};
static protocol::Network proposed;
static esp_err_t serve(httpd_req_t *r){
    httpd_resp_set_hdr(r,"Cache-Control","no-store");
    httpd_resp_set_hdr(r,"X-Frame-Options","DENY");
    httpd_resp_set_hdr(r,"Content-Security-Policy","default-src 'self'; script-src 'unsafe-inline'; style-src 'unsafe-inline'; form-action 'none'; frame-ancestors 'none'");
    if(r->method==HTTP_GET){
        if(!strcmp(r->uri,"/networks")){
            httpd_resp_set_type(r,"application/json");
            return httpd_resp_sendstr(r,list);
        }
        httpd_resp_set_type(r,"text/html; charset=utf-8");
        return httpd_resp_send(r,mobilePage,sizeof(mobilePage)-1);
    }
    char origin[64]={},body[192]={};
    size_t n=r->content_len;
    if(submitted||n<4||n>sizeof(body)||
       httpd_req_get_hdr_value_str(r,"Origin",origin,sizeof(origin))!=ESP_OK||
       strcmp(origin,"http://192.168.4.1"))return httpd_resp_send_err(r,HTTPD_400_BAD_REQUEST,"Invalid request");
    for(size_t i=0;i<n;){
        int k=httpd_req_recv(r,body+i,n-i);
        if(k<=0)return ESP_FAIL;
        i+=k;
    }
    protocol::Network config={};
    bool valid=protocol::parseNetwork(body,n,config);
    memset(body,0,sizeof(body));
    if(!valid)return httpd_resp_send_err(r,HTTPD_400_BAD_REQUEST,"Invalid network");
    proposed=config;
    httpd_resp_set_status(r,"202 Accepted");
    esp_err_t err=httpd_resp_sendstr(r,"OK");
    submitted=true;
    return err;
}
static void close(){
    if(server){httpd_stop(server);server=nullptr;}
    netClock::stop();
    // Keep one default AP interface, just as netClock keeps its station.
    preparing=false;
    restartPending=usedAP;
    usedAP=false;
    if(!restartPending&&reconnect::pausedForSetup)reconnect::resumeAfterSetup();
    free(list);list=nullptr;
    memset(password,0,sizeof(password));
    proposed={};submitted=false;
}
static bool open(){
    using namespace netClock;
    preparing=false;
    Serial.printf("PORTAL opening heap=%u largest=%u\n",ESP.getFreeHeap(),ESP.getMaxAllocHeap());
    scanRequested=false;
    stop();
    if(startRadio(true)!=ESP_OK)return false;
    list=(char*)calloc(1,2048);
    if(!list)return false;
    list[0]='[';
    int used=1;
    wifi_scan_config_t scan={};
    scan.scan_time.active.min=40;scan.scan_time.active.max=100;
    if(esp_wifi_scan_start(&scan,true)==ESP_OK){
        uint16_t count=0;
        esp_wifi_scan_get_ap_num(&count);
        if(count>24)count=24;
        auto records=(wifi_ap_record_t*)calloc(count,sizeof(wifi_ap_record_t));
        if(!records||!count||esp_wifi_scan_get_ap_records(&count,records)!=ESP_OK)count=0;
        for(int i=0;i<count;i++){
            auto &rec=records[i];
            if(!rec.ssid[0])continue;
            used+=sprintf(list+used,"%s[\"",used>1?",":"");
            for(int j=0;j<32&&rec.ssid[j];j++)used+=sprintf(list+used,"%02x",rec.ssid[j]);
            used+=sprintf(list+used,"\",%d,%d]",rec.rssi,rec.authmode!=WIFI_AUTH_OPEN);
        }
        free(records);
        esp_wifi_clear_ap_list();
    }
    strcpy(list+used,"]");
    esp_wifi_stop();
    if(!ap)ap=esp_netif_create_default_wifi_ap();
    if(!ap)return false;
    snprintf(ssid,sizeof(ssid),"PixelShop-%04X",unsigned(esp_random()&65535));
    snprintf(password,sizeof(password),"%08X%08X",unsigned(esp_random()),unsigned(esp_random()));
    wifi_config_t cfg={};
    strcpy((char*)cfg.ap.ssid,ssid);
    strcpy((char*)cfg.ap.password,password);
    cfg.ap.channel=6;
    cfg.ap.beacon_interval=100;
    cfg.ap.authmode=WIFI_AUTH_WPA2_PSK;
    cfg.ap.max_connection=1;
    usedAP=true;
    if(esp_wifi_set_mode(WIFI_MODE_AP)!=ESP_OK||esp_wifi_set_config(WIFI_IF_AP,&cfg)!=ESP_OK||
       esp_wifi_start()!=ESP_OK)return false;
    httpd_config_t conf=HTTPD_DEFAULT_CONFIG();
    conf.max_open_sockets=3;conf.lru_purge_enable=true;
    conf.recv_wait_timeout=2;conf.send_wait_timeout=2;
    esp_err_t rc=httpd_start(&server,&conf);
    if(rc!=ESP_OK){
        Serial.printf("PORTAL server failed code=%d heap=%u\n",rc,ESP.getFreeHeap());
        server=nullptr;
        return false;
    }
    for(const char *uri:{"/","/networks","/join"}){
        httpd_uri_t route={};
        route.uri=uri;route.method=!strcmp(uri,"/join")?HTTP_POST:HTTP_GET;route.handler=serve;
        if(httpd_register_uri_handler(server,&route)!=ESP_OK)return false;
    }
    Serial.printf("PORTAL ready heap=%u\n",ESP.getFreeHeap());
    expires=millis()+300000;
    return true;
}
static void drawCode(esp_qrcode_handle_t code){
    int n=esp_qrcode_get_size(code),s=218/(n+8),x=126-n*s/2,y=163-n*s/2;
    for(int j=0;j<n;++j){
        for(int i=0;i<n;i++){
            if(esp_qrcode_get_module(code,i,j))panel::rect(x+i*s,y+j*s,s,s,0);
        }
    }
}
static bool qr(bool web){
    char value[104];
    if(web)strcpy(value,"http://192.168.4.1/");
    else snprintf(value,sizeof(value),"WIFI:T:WPA;S:%s;P:%s;;",ssid,password);
    esp_qrcode_config_t cfg={drawCode,6,ESP_QRCODE_ECC_MED};
    panel::rect(16,53,220,220,0xffff);
    bool ok=esp_qrcode_generate(&cfg,value)==ESP_OK;
    Serial.printf("PORTAL qr=%d success=%d\n",int(web),int(ok));
    return ok;
}
}
