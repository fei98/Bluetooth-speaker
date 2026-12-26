#pragma once
#include <stddef.h>
#include <stdint.h>
#include <string.h>

namespace protocol {
constexpr int day=86400000;
inline int parseTime(const char *data,size_t n){
    if(n!=9 || data[0]!='T')return -1;
    int value=0;
    for(size_t i=1;i<n;i++){
        if(data[i]<'0'||data[i]>'9')return -1;
        value=value*10+data[i]-'0';
    }
    return value<day?value:-1;
}
// U followed by the UTC Unix timestamp in milliseconds.
inline int64_t parseEpoch(const char *data,size_t n){
    if(n!=14||data[0]!='U')return -1;
    int64_t utc=0;
    for(size_t i=1;i<n;++i){
        if(data[i]<'0'||data[i]>'9')return -1;
        utc=utc*10+data[i]-'0';
    }
    int64_t local=utc+28800000LL;
    return local/day>=10957&&local/day<=47481?local:-1;
}
struct Network {
    char ssid[33];
    char password[64];
};
inline int nibble(char c){
    if(c>='0' && c<='9')return c-'0';
    if(c>='a' && c<='f')return c-'a'+10;
    if(c>='A' && c<='F')return c-'A'+10;
    return -1;
}
inline bool unhex(const char *src,size_t n,char *dst,size_t cap){
    if(n%2 || n/2>=cap)return false;
    for(size_t i=0;i<n;i+=2){
        int a=nibble(src[i]),b=nibble(src[i+1]);
        if(a<0 || b<0 || !(a|b))return false;
        dst[i/2]=char((a<<4)|b);
    }
    dst[n/2]=0;
    return true;
}
inline bool parseNetwork(const char *s,size_t n,Network &config){
    if(n<4 || s[0]!='W')return false;
    const char *sep=static_cast<const char*>(memchr(s,',',n));
    if(!sep||sep<=s+1)return false;
    size_t pass=n-(sep-s)-1;
    return (!pass||pass>=16) && unhex(s+1,sep-s-1,config.ssid,sizeof(config.ssid))
        && unhex(sep+1,pass,config.password,sizeof(config.password));
}
struct Clock {
    int64_t offset=-1;
    int64_t calendarOffset=0;
    int dayNumber(int64_t nowMs)const{
        if(!calendarOffset)return -1;
        return int((calendarOffset+nowMs)/day);
    }
    void setDateTime(int number,int timeMs,int64_t nowMs){
        if(number<10957||number>47481||timeMs<0||timeMs>=day)return;
        calendarOffset=int64_t(number)*day+timeMs-nowMs;
        offset=(timeMs+day-nowMs%day)%day;
    }
    void set(int timeMs,int64_t nowMs){
        if(timeMs<0||timeMs>=day)return;
        if(calendarOffset)setDateTime(dayNumber(nowMs),timeMs,nowMs);
        else offset=(timeMs+day-nowMs%day)%day;
    }
    int seconds(int64_t nowMs)const{
        return offset<0?-1:int((offset+nowMs)%day/1000);
    }
};
}
