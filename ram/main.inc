#include "../src/face.h"
void lcd_test(void){
    u32 div=REG(0x3ff40014)&0xfffff;
    mhz=div<300?26:(div<520?40:80);
    LO=LOAD|LAMP|BL|CS|SD|RST|SI|SCK|DC;
    HI=MUTE;
    mux(22,0x80,1);mux(21,0x7c,1);mux(17,0x50,1);mux(16,0x4c,1);
    mux(13,0x38,1);mux(14,0x30,1);mux(26,0x28,1);mux(18,0x70,1);
    mux(23,0x8c,1);mux(19,0x74,0);mux(4,0x48,1);
    msg("RAM START\r\n");ms(160);
    HI=LOAD;ms(12);HI=CS|SD;ms(115);HI=RST;ms(150);
    const u8 *p=panel_init;
    while(*p){
        u8 c=*p++,len=*p++;
        if(c==255){ms(*p++);continue;}
        begin(c);while(len--)tx(*p++);end();
    }
    ms(105);cmd(0x36,0xe8);ms(2);
    msg("RAM DRAW\r\n");face_init();draw_time(-1);status_line("SYNC TIME",GOLD);HI=BL;
    msg("READY RAM CLOCK MHz=");hex(mhz);msg("\r\n");
    u32 last=ticks(),acc=0,num=0;
    int n=-1,sec=-1,shown=-1;
    for(;;){
        u32 now=ticks();
        acc+=now-last;last=now;
        if(acc>=mhz*1000000u){
            acc-=mhz*1000000u;
            if(sec>=0)sec=(sec+1)%86400;
        }
        if(REG(0x3ff4001c)&255){
            u8 c=REG(0x3ff40000)&255;
            if(c=='T'){num=0;n=0;}
            else if(c>='0'&&c<='9'&&n>=0&&n<8){num=10*num+c-'0';n++;}
            else{
                if(c=='\n' && n==8 && num<86400000){
                    sec=num/1000;acc=(num%1000)*mhz*1000;last=ticks();
                    status_line("RAM CLOCK",MINT);
                }
                n=-1;
            }
        }
        if(sec!=shown){
            draw_time(sec);shown=sec;
            msg("TICK ");hex(sec);msg("\r\n");
        }
    }
}
