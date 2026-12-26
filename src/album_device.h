#pragma once
#include "album_store.h"
#include <esp_partition.h>
#include <esp32/rom/tjpgd.h>
namespace albums {
struct Partition {
    const esp_partition_t *part=nullptr;
    bool read(uint32_t at,void *out,uint32_t len){
        return part&&esp_partition_read(part,at,out,len)==ESP_OK;
    }
    bool write(uint32_t at,const void *data,uint32_t len){
        return part&&esp_partition_write(part,at,data,len)==ESP_OK;
    }
    bool erase(uint32_t at,uint32_t len){
        return part&&esp_partition_erase_range(part,at,len)==ESP_OK;
    }
};
static Partition storage;
static Store<Partition> store(storage);
static void begin(){
    auto part=esp_partition_find_first(ESP_PARTITION_TYPE_DATA,ESP_PARTITION_SUBTYPE_DATA_SPIFFS,"spiffs");
    if(part&&part->address==0x310000&&part->size==totalBytes&&!part->encrypted){
        storage.part=part;
        store.begin();
    }
    Serial.printf("ALBUM storage=%s count=%d\n",!store.ready?"locked":store.bank<0?"blank":"managed",store.count());
}
using Paint=void (*)(const uint8_t*,int,int,int,int);
struct Decode {
    Photo photo;
    Paint paint;
    uint32_t pos=0,pixels=0;
};
static UINT input(JDEC *jd,BYTE *buf,UINT n){
    Decode &s=*static_cast<Decode*>(jd->device);
    n=std::min<unsigned>(n,s.photo.size-s.pos);
    if(buf&&!storage.read(s.photo.slot*slotBytes+s.pos,buf,n))return 0;
    s.pos+=n;
    return n;
}
static UINT output(JDEC *jd,void *rgb,JRECT *area){
    Decode &s=*static_cast<Decode*>(jd->device);
    int w=1+area->right-area->left,h=1+area->bottom-area->top;
    if(w<1||h<1||w>16||h>16||area->right>=480||area->bottom>=320)return 0;
    s.pixels+=w*h;
    if(s.paint)s.paint(static_cast<const uint8_t*>(rgb),area->left,area->top,w,h);
    return 1;
}
// Only accept baseline three-component JPEGs produced for the LCD.
static bool header(Photo photo){
    uint8_t b[20];
    uint32_t start=photo.slot*slotBytes;
    if(photo.size<100||!storage.read(start,b,2)||b[0]!=255||b[1]!=216||
       !storage.read(start+photo.size-2,b,2)||b[0]!=255||b[1]!=217)return false;
    bool frame=false;
    for(uint32_t off=2;off+sizeof(b)<photo.size&&off<8192;){
        if(!storage.read(start+off,b,sizeof(b))||b[0]!=255)return false;
        int len=256*b[2]+b[3];
        if(len<2||off+len+2>photo.size)return false;
        switch(b[1]){
            case 0xc0:
                if(frame||len!=17||b[4]!=8||b[5]!=1||b[6]!=64||b[7]!=1||b[8]!=224||
                   b[9]!=3||(b[11]!=0x22&&b[11]!=0x21&&b[11]!=0x11)||b[14]!=17||b[17]!=17)return false;
                frame=true;break;
            case 0xdb:case 0xc4:case 0xe0:case 0xdd:case 0xe2:break;
            case 0xda:return frame&&len==12&&b[4]==3&&b[11]==0&&b[12]==63&&b[13]==0;
            default:return false;
        }
        off+=len+2;
    }
    return false;
}
static bool decode(Photo photo,Paint paint=nullptr){
    if(!header(photo))return false;
    // Playback owns the clock tile scratch space. Upload validation is on the HTTP task.
    void *pool=paint?static_cast<void*>(&orbit::workspace):malloc(4096);
    if(!pool)return false;
    static_assert(sizeof(orbit::workspace)>=4096,"JPEG workspace too small");
    Decode state;
    state.photo=photo;state.paint=paint;
    JDEC jd={};
    auto rc=jd_prepare(&jd,input,pool,4096,&state);
    bool ok=rc==JDR_OK&&jd.width==480&&jd.height==320;
    if(ok)rc=jd_decomp(&jd,output,0);
    if(!paint)free(pool);
    if(!ok||rc!=JDR_OK||state.pixels!=480*320){
        Serial.printf("ALBUM decode failed code=%d pixels=%u\n",int(rc),unsigned(state.pixels));
        return false;
    }
    return true;
}
}
