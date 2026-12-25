#pragma once
// Each glyph is a 5 by 7 bitmap. The caller supplies an RGB565 rectangle writer.
enum { BG=0x10e6, CREAM=0xff56, GOLD=0xfda6, MINT=0x76f5, CORAL=0xf2ea, DIM=0x31ec };
static const unsigned char digits[][7]={
 {14,17,19,21,25,17,14},{4,12,4,4,4,4,14},{14,17,1,2,4,8,31},
 {30,1,1,14,1,1,30},{2,6,10,18,31,2,2},{31,16,16,30,1,1,30},
 {14,16,16,30,17,17,14},{31,1,2,4,8,8,8},{14,17,17,14,17,17,14},
 {14,17,17,15,1,1,14},{0,0,0,14,0,0,0}
};
static const unsigned char letters[][7]={
 {14,17,17,31,17,17,17},{30,17,17,30,17,17,30},{15,16,16,16,16,16,15},
 {30,17,17,17,17,17,30},{31,16,16,30,16,16,31},{31,16,16,30,16,16,16},
 {15,16,16,23,17,17,15},{17,17,17,31,17,17,17},{14,4,4,4,4,4,14},
 {7,2,2,2,2,18,12},{17,18,20,24,20,18,17},{16,16,16,16,16,16,31},
 {17,27,21,21,17,17,17},{17,25,25,21,19,19,17},{14,17,17,17,17,17,14},
 {30,17,17,30,16,16,16},{14,17,17,17,21,18,13},{30,17,17,30,20,18,17},
 {15,16,16,14,1,1,30},{31,4,4,4,4,4,4},{17,17,17,17,17,17,14},
 {17,17,17,17,17,10,4},{17,17,17,21,21,21,10},{17,17,10,4,10,17,17},
 {17,17,10,4,4,4,4},{31,1,2,4,8,16,31},{0,4,4,31,4,4,0}
};
static void glyph(int x,int y,int s,const unsigned char *bits,int ink,int opaque) {
    for(int row=0;row<7;row++){
        for(int a=0,b;a<5;a=b){
            int on=(bits[row]>>(4-a))&1;
            for(b=a+1;b<5 && ((bits[row]>>(4-b))&1)==on;b++){}
            if(on||opaque)rect(x+a*s,y+row*s,(b-a)*s,s,on?ink:BG);
        }
    }
}
static void label(int x,int y,int s,const char *str,int ink){
    for(;*str;str++,x+=6*s){
        if(*str==' ')continue;
        glyph(x,y,s,*str=='+'?letters[26]:*str>='A'?letters[*str-'A']:digits[*str-'0'],ink,0);
    }
}
static void face_init(void){
    rect(0,0,480,320,BG);
    for(int i=0;i<16;i++){
        int c=i%2?CREAM:CORAL;
        rect(i*30,0,30,15,c);
        rect(i*30+3,15,24,5,c);
        rect(i*30+7,20,16,3,c);
    }
    label(28,49,3,"PIXEL BAKERY",CREAM);
    label(347,49,3,"UTC+08",MINT);
    rect(28,89,424,3,DIM);
    for(int i=0;i<2;i++){
        rect(157+155*i,143,11,11,GOLD);
        rect(157+155*i,180,11,11,GOLD);
    }
}
static void status_line(const char *s,int color){
    rect(0,264,480,40,BG);
    int n=0;
    while(s[n])n++;
    label((480-18*n+3)/2,274,3,s,color);
}
static int prev[6]={-1,-1,-1,-1,-1,-1};
static void invalidate_time(void){
    for(int i=0;i<6;i++)prev[i]=-1;
}
static void draw_time(int seconds){
    static const int xpos[]={26,94,181,249,336,404};
    int d[]={seconds/36000,seconds/3600%10,seconds/600%6,seconds/60%10,seconds/10%6,seconds%10};
    for(int i=0;i<6;i++){
        int v=seconds<0?10:d[i];
        if(prev[i]!=v)glyph(xpos[i],125,10,digits[v],i<4?CREAM:GOLD,1);
        prev[i]=v;
    }
    for(int i=0;i<60;i++)rect(31+7*i,232,5,i%5?6:11,seconds>=0 && i<=seconds%60?MINT:DIM);
}
