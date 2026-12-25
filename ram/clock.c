#include "../src/panel_init.h"
typedef unsigned int u32;
typedef unsigned char u8;
#define REG(n) (*(volatile u32*)(n))
#define BIT(i) (1u<<(i))
#define HI REG(0x3ff44008)
#define LO REG(0x3ff4400c)
#define INPUT REG(0x3ff4403c)
#define ENABLE REG(0x3ff44024)
#define DISABLE REG(0x3ff44028)
#define LOAD BIT(22)
#define MUTE BIT(21)
#define LAMP BIT(17)
#define CS BIT(13)
#define DC BIT(14)
#define RST BIT(26)
#define SCK BIT(18)
#define SI BIT(23)
#define SO BIT(19)
#define BL BIT(16)
#define SD BIT(4)
static u32 mhz;
static inline u32 ticks(void){u32 a;__asm__ volatile("rsr.ccount %0":"=a"(a));return a;}
static void us(u32 d){u32 a=ticks(),span=d*mhz;while(ticks()-a<span){}}
static void ms(u32 d){us(d*1000);}
static void msg(const char *s){
    while(*s){while(((REG(0x3ff4001c)>>16)&255)>112){} REG(0x3ff40000)=(u8)*s++;}
}
static void hex(u32 x){
    char b[9]; b[8]=0;
    for(int i=7;i>=0;i--){u32 n=x&15; b[i]=n+(n>9?55:48);x>>=4;}msg(b);
}
static void mux(u32 pin,u32 off,int out){
    DISABLE=BIT(pin);
    REG(0x3ff49000+off)=(2u<<12)|(2u<<10)|BIT(9);
    if(out){
        REG(0x3ff44530+4*pin)=BIT(10)|256;
        ENABLE=BIT(pin);
    }
}
static inline void tx(u32 x){
    for(u32 m=128;m;m>>=1){
        if(x&m)HI=SI;else LO=SI;
        HI=SCK;LO=SCK;
    }
}
static void begin(u32 c){
    LO=CS|DC|SCK;tx(c);HI=DC;
}
static void end(void){HI=CS;LO=SI;}
static void cmd(u8 c,u8 v){begin(c);tx(v);end();}
static void window(u32 x,u32 y,u32 w,u32 h){
    u32 r=x+w-1, b=y+h-1;
    begin(0x2a);tx(x>>8);tx(x);tx(r>>8);tx(r);end();
    begin(0x2b);tx(y>>8);tx(y);tx(b>>8);tx(b);end();
}
static inline void pix(u32 c){tx(c>>8);tx(c);}
static void rect(u32 x,u32 y,u32 w,u32 h,u32 c){
    window(x,y,w,h);begin(0x2c);
    for(u32 i=w*h;i;i--)pix(c);
    end();
}

#include "main.inc"
