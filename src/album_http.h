#pragma once
#include "album_device.h"
#include "music_mode.h"
#include "../local/album_page.h"

// The HTTP task alone owns the directory while the manager is active.
// The display task resumes reading it only after httpd_stop has joined.
namespace gallery {
using namespace albums;
static char ip[20],key[33];
static bool requested=false,joining=false;
static uint32_t deadline=0;
static std::atomic<bool> done{false};
static std::atomic<int> visibleCount{0};
static int nextMode;
static bool available(){return store.ready;}
static int size(){return visibleCount.load();}
static void begin(){
    albums::begin();
    visibleCount=store.count();
}
static esp_err_t reject(httpd_req_t *r,const char *status){
    httpd_resp_set_status(r,status);
    httpd_resp_sendstr(r,"Request rejected");
    return ESP_FAIL;
}
static bool authorized(httpd_req_t *r){
    char token[34]={};
    if(httpd_req_get_hdr_value_str(r,"X-Album",token,sizeof(token))!=ESP_OK||
       strlen(token)!=32||memcmp(token,key,32))return false;
    if(r->method==HTTP_POST){
        char origin[40],expected[40];
        snprintf(expected,sizeof(expected),"http://%s",ip);
        if(httpd_req_get_hdr_value_str(r,"Origin",origin,sizeof(origin))!=ESP_OK||strcmp(origin,expected))return false;
    }
    return !done&&int32_t(millis()-portal::expires)<0;
}
static esp_err_t serve(httpd_req_t *r){
    httpd_resp_set_hdr(r,"Cache-Control","no-store");
    httpd_resp_set_hdr(r,"Referrer-Policy","no-referrer");
    httpd_resp_set_hdr(r,"Content-Security-Policy","default-src 'none'; connect-src 'self'; img-src blob:; style-src 'unsafe-inline'; script-src 'unsafe-inline'; frame-ancestors 'none'");
    bool get=r->method==HTTP_GET;
    if(get&&!strcmp(r->uri,"/")){
        httpd_resp_set_type(r,"text/html; charset=utf-8");
        return httpd_resp_send(r,albumPage,sizeof(albumPage)-1);
    }
    if(!authorized(r))return reject(r,"403 Forbidden");
    Serial.printf("ALBUM request bytes=%u heap=%u\n",unsigned(r->content_len),ESP.getFreeHeap());
    if(!store.ready)return reject(r,"503 Unavailable");
    if(get&&!strcmp(r->uri,"/state")){
        char buf[124];
        snprintf(buf,sizeof(buf),"{\"count\":%d,\"selected\":%u,\"interval\":%u,\"enabled\":%s}",
            store.count(),unsigned(store.index.selected),unsigned(store.index.interval),nextMode==musicMode::Album?"true":"false");
        httpd_resp_set_type(r,"application/json");
        return httpd_resp_sendstr(r,buf);
    }
    if(!get&&!strcmp(r->uri,"/done")){
        auto result=httpd_resp_sendstr(r,"OK");done=true;return result;
    }
    if(!get&&!strcmp(r->uri,"/default")){
        nextMode=musicMode::Cat;
        return httpd_resp_sendstr(r,"OK");
    }
    char q[24],num[5]={};
    if(httpd_req_get_url_query_str(r,q,sizeof(q))!=ESP_OK||
       httpd_query_key_value(q,"n",num,sizeof(num))!=ESP_OK||!*num||strspn(num,"0123456789")!=strlen(num))
        return reject(r,"400 Bad Request");
    int i=atoi(num);
    if(i>=capacity||i>store.count())return reject(r,"400 Bad Request");
    if(!strncmp(r->uri,"/photo?",7)){
        if(get){
            if(i>=store.count())return reject(r,"404 Not Found");
            httpd_resp_set_type(r,"image/jpeg");
            uint8_t block[768];
            auto p=store.index.photos[i];
            for(uint32_t off=0;off<p.size;){
                unsigned n=std::min<unsigned>(sizeof(block),p.size-off);
                if(!store.read(i,off,block,n)||httpd_resp_send_chunk(r,(char*)block,n)!=ESP_OK)return ESP_FAIL;
                off+=n;
            }
            return httpd_resp_send_chunk(r,nullptr,0);
        }
        if(r->content_len<100||r->content_len>slotBytes)return reject(r,"413 Payload Too Large");
        auto source=[r](uint8_t *out,unsigned n){
            while(n){
                if(int32_t(millis()-portal::expires)>=0)return false;
                int k=httpd_req_recv(r,(char*)out,n);
                if(k<=0)return false;
                n-=k;out+=k;
            }
            return true;
        };
        bool ok=store.upload(i,r->content_len,source,[](Photo p){return decode(p);});
        if(!ok)return reject(r,"422 Unprocessable Entity");
        nextMode=musicMode::Album;
    }else if(!get&&!strncmp(r->uri,"/delete?",8)){
        if(!store.remove(i))return reject(r,"409 Conflict");
        if(!store.count()&&nextMode==musicMode::Album)nextMode=musicMode::Vinyl;
    }else if(!get&&!strncmp(r->uri,"/move?",6)){
        if(httpd_query_key_value(q,"d",num,sizeof(num))!=ESP_OK||
           (strcmp(num,"1")&&strcmp(num,"-1"))||!store.move(i,atoi(num)))return reject(r,"400 Bad Request");
    }else if(!get&&!strncmp(r->uri,"/select?",8)){
        if(httpd_query_key_value(q,"t",num,sizeof(num))!=ESP_OK||!*num||strspn(num,"0123456789")!=strlen(num)||
           !store.select(i,atoi(num)))return reject(r,"400 Bad Request");
        nextMode=musicMode::Album;
    }else return reject(r,"400 Bad Request");
    visibleCount=store.count();
    Serial.printf("ALBUM saved count=%d heap=%u\n",size(),ESP.getFreeHeap());
    return httpd_resp_sendstr(r,"OK");
}
static void prepare(){
    nextMode=prefs::opts.mode;
    requested=true;joining=false;done=false;
    portal::prepare();
}
static bool start(){
    joining=true;
    // Hiding the device does not prevent an established peer from reopening AVRCP.
    // Stop the host/controller before opening HTTP. The normal exit restarts them.
    if(speaker::ready){
        speaker::ready=false;
        if(esp_bluedroid_disable()!=ESP_OK||esp_bluedroid_deinit()!=ESP_OK||
           esp_bt_controller_disable()!=ESP_OK||esp_bt_controller_deinit()!=ESP_OK)return false;
        media::online=false;
        Serial.printf("ALBUM radio isolated heap=%u\n",ESP.getFreeHeap());
    }
    deadline=millis()+20000;
    return netClock::startRadio(false)==ESP_OK;
}
static bool address(){
    esp_netif_ip_info_t info={};
    if(!esp_netif_is_netif_up(netClock::station)||esp_netif_get_ip_info(netClock::station,&info)!=ESP_OK||!info.ip.addr)return false;
    snprintf(ip,sizeof(ip),IPSTR,IP2STR(&info.ip));
    return true;
}
static bool open(){
    for(int i=0;i<4;i++)snprintf(key+8*i,9,"%08x",unsigned(esp_random()));
    portal::expires=millis()+600000;
    httpd_config_t c=HTTPD_DEFAULT_CONFIG();
    c.stack_size=6144;c.max_uri_handlers=9;c.max_open_sockets=3;
    c.lru_purge_enable=true;c.recv_wait_timeout=4;c.send_wait_timeout=4;
    if(httpd_start(&portal::server,&c)!=ESP_OK){portal::server=nullptr;return false;}
    const char *paths[]={"/","/state","/photo","/photo","/delete","/move","/select","/done","/default"};
    for(int i=0;i<9;++i){
        httpd_uri_t route={};
        route.uri=paths[i];route.method=i<3?HTTP_GET:HTTP_POST;route.handler=serve;
        if(httpd_register_uri_handler(portal::server,&route)!=ESP_OK)return false;
    }
    portal::preparing=false;
    Serial.printf("ALBUM online heap=%u\n",ESP.getFreeHeap());
    return true;
}
static bool qr(){
    char url[84];snprintf(url,sizeof(url),"http://%s/#%s",ip,key);
    esp_qrcode_config_t c={portal::drawCode,6,ESP_QRCODE_ECC_MED};
    panel::rect(16,53,220,220,0xffff);
    return esp_qrcode_generate(&c,url)==ESP_OK;
}
static void close(){
    done=true;
    portal::usedAP=joining;
    portal::close();
    if(nextMode!=prefs::opts.mode){prefs::opts.mode=nextMode;prefs::change();}
    memset(key,0,sizeof(key));
    joining=requested=false;
}
}
