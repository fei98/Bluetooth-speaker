#pragma once
#include <stdint.h>
#include <stddef.h>
#include <string.h>
namespace albums {
constexpr int capacity=12;
constexpr uint32_t slotBytes=65536, totalBytes=14*slotBytes;
struct Photo {uint32_t slot,size,crc;};
struct Index {
    uint32_t magic,version,number,selected,interval;
    Photo photos[capacity];
    uint32_t checksum;
};
inline uint32_t crc(uint32_t state,const void *raw,uint32_t length){
    auto p=static_cast<const uint8_t*>(raw);
    while(length--){
        state^=*p++;
        for(int b=0;b<8;b++)state=(state>>1)^(0xedb88320u & (0u-(state&1)));
    }
    return state;
}
inline bool intervalOK(unsigned n){return n==0||n==10||n==30||n==60;}
inline bool valid(const Index &x){
    if(x.magic!=0x414c4231||x.number>capacity||x.selected>=(x.number?x.number:1)||
       !intervalOK(x.interval)||x.checksum!=crc(~0u,&x,offsetof(Index,checksum)))return false;
    unsigned used=0;
    for(unsigned i=0;i<x.number;i++){
        auto p=x.photos[i];
        if(!p.slot||p.slot>13||!p.size||p.size>slotBytes||(used&(1u<<p.slot)))return false;
        used|=1u<<p.slot;
    }
    return true;
}
// The first 64 KiB holds two independent directory sectors. A thirteenth
// image slot allows copy-on-write replacement even when all 12 slots are used.
template<class Flash> struct Store {
    Flash &flash;
    Index index={};
    int bank=-1;
    bool ready=false;
    explicit Store(Flash &f):flash(f){}
    int count()const{return index.number;}
    bool begin(){
        index={};bank=-1;ready=false;
        for(int i=0;i<2;i++){
            Index x;
            if(!flash.read(i*4096,&x,sizeof(x)))return false;
            if(valid(x)&&(bank<0||int32_t(x.version-index.version)>0)){index=x;bank=i;}
        }
        if(bank<0){
            uint32_t page[128];
            for(uint32_t pos=0;pos<totalBytes;pos+=sizeof(page)){
                if(!flash.read(pos,page,sizeof(page)))return false;
                for(auto word:page)if(word!=0xffffffffu)return false;
            }
        }
        return ready=true;
    }
    bool commit(Index next){
        if(!ready)return false;
        next.magic=0x414c4231;
        next.version=index.version+1;
        next.checksum=crc(~0u,&next,offsetof(Index,checksum));
        if(!valid(next))return false;
        int dst=bank==0?1:0;
        Index verify;
        if(!flash.erase(dst*4096,4096)||!flash.write(dst*4096,&next,sizeof(next))||
           !flash.read(dst*4096,&verify,sizeof(verify))||memcmp(&verify,&next,sizeof(next))){
            ready=false;return false;
        }
        index=next;bank=dst;return true;
    }
    bool read(int i,uint32_t off,void *dest,uint32_t n){
        if(!ready||i<0||i>=count())return false;
        auto &p=index.photos[i];
        return off<=p.size&&n<=p.size-off&&flash.read(p.slot*slotBytes+off,dest,n);
    }
    bool check(Photo p){
        uint8_t buf[512];
        uint32_t hash=~0u;
        for(uint32_t off=0;off<p.size;){
            uint32_t n=p.size-off>sizeof(buf)?sizeof(buf):p.size-off;
            if(!flash.read(p.slot*slotBytes+off,buf,n))return false;
            hash=crc(hash,buf,n);off+=n;
        }
        return hash==p.crc;
    }
    template<class Source,class Validate>
    bool upload(int i,uint32_t size,Source source,Validate validate){
        if(!ready||i<0||i>count()||i>=capacity||!size||size>slotBytes)return false;
        if(bank<0&&!commit(index))return false;
        unsigned used=0;
        for(int k=0;k<count();k++)used|=1u<<index.photos[k].slot;
        unsigned slot=1;
        while(used&(1u<<slot))++slot;
        if(slot>13||!flash.erase(slot*slotBytes,slotBytes))return false;
        uint8_t buf[768];
        uint32_t hash=~0u;
        for(uint32_t off=0;off<size;){
            uint32_t n=size-off>sizeof(buf)?sizeof(buf):size-off;
            if(!source(buf,n)||!flash.write(slot*slotBytes+off,buf,n))return false;
            hash=crc(hash,buf,n);off+=n;
        }
        Photo photo={slot,size,hash};
        if(!check(photo)||!validate(photo))return false;
        Index next=index;
        unsigned old=i<count()?index.photos[i].slot:0;
        if(i==count())++next.number;
        next.photos[i]=photo;next.selected=i;
        if(!commit(next))return false;
        return !old||flash.erase(old*slotBytes,slotBytes);
    }
    bool add(int i,const uint8_t *data,uint32_t size){
        return upload(i,size,[&](void *dest,unsigned n){memcpy(dest,data,n);data+=n;return true;},
                      [](Photo){return true;});
    }
    bool remove(int i){
        if(!ready||i<0||i>=count())return false;
        Index next=index;
        auto old=next.photos[i].slot;
        for(int k=i+1;k<count();k++)next.photos[k-1]=next.photos[k];
        next.photos[--next.number]={};
        if(next.selected>unsigned(i))--next.selected;
        if(next.selected>=next.number)next.selected=0;
        if(!commit(next))return false;
        return flash.erase(old*slotBytes,slotBytes);
    }
    bool select(int i,unsigned interval){
        if(i<0||i>=count()||!intervalOK(interval))return false;
        Index next=index;next.selected=i;next.interval=interval;
        return commit(next);
    }
    bool move(int i,int delta){
        int j=i+delta;
        if(i<0||i>=count()||j<0||j>=count()||(delta!=1&&delta!=-1))return false;
        Index next=index;
        Photo tmp=next.photos[i];next.photos[i]=next.photos[j];next.photos[j]=tmp;
        if(next.selected==unsigned(i))next.selected=j;
        else if(next.selected==unsigned(j))next.selected=i;
        return commit(next);
    }
};
}
