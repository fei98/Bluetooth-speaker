#pragma once
#include <stdint.h>
#include <string.h>

// Original 32-pixel stroke alphabet. Consonant indices follow U+3131..U+314E.
namespace hangul {
static constexpr uint8_t initialMap[]={0,1,3,6,7,8,16,17,18,20,21,22,23,24,25,26,27,28,29};
static constexpr uint8_t tailMap[]={0,0,1,2,3,4,5,6,8,9,10,11,12,13,14,15,16,17,19,20,21,22,23,25,26,27,28,29};
inline bool supports(uint16_t cp){
    return (cp>=0xac00&&cp<=0xd7a3)||(cp>=0x3131&&cp<=0x3163);
}
inline uint16_t compose(int first,int vowel,int tail){
    return uint16_t(0xac00+(first*21+vowel)*28+tail);
}
struct Pen {
    uint8_t *bits;
    void dot(int x,int y){
        for(int j=y;j<=y+1;j++)for(int i=x;i<=x+1;i++)
            bits[4*j+i/8]|=uint8_t(128>>(i%8));
    }
    void line(int x,int y,int u,int v){
        int dx=u>x?u-x:x-u,dy=v>y?v-y:y-v;
        int sx=x<u?1:-1,sy=y<v?1:-1,d=dx-dy;
        for(;;){
            dot(x,y);
            if(x==u&&y==v)return;
            int e=d*2;
            if(e>-dy){d-=dy;x+=sx;}
            if(e<dx){d+=dx;y+=sy;}
        }
    }
    void h(int a,int b,int y){line(a,y,b,y);}
    void v(int x,int a,int b){line(x,a,x,b);}
    void oval(int l,int t,int r,int b){
        int dx=(r-l+1)/4,dy=(b-t+1)/4;
        h(l+dx,r-dx,t);h(l+dx,r-dx,b);
        v(l,t+dy,b-dy);v(r,t+dy,b-dy);
        line(l,t+dy,l+dx,t);line(r,t+dy,r-dx,t);
        line(l,b-dy,l+dx,b);line(r,b-dy,r-dx,b);
    }
    void consonant(int c,int l,int t,int r,int b){
        int x=(l+r)/2,y=(t+b)/2;
        // Doubled consonants and final clusters.
        static constexpr uint8_t clusters[][3]={
            {1,0,0},{2,0,20},{4,3,23},{5,3,29},{7,6,6},{9,8,0},
            {10,8,16},{11,8,17},{12,8,20},{13,8,27},{14,8,28},{15,8,29},
            {18,17,17},{19,17,20},{21,20,20},{24,23,23}
        };
        for(auto &pair:clusters)if(c==pair[0]){
            consonant(pair[1],l,t,x-2,b);consonant(pair[2],x+2,t,r,b);return;
        }
        switch(c){
            case 0: h(l,r,t);v(r,t,b);break;
            case 3: v(l,t,b);h(l,r,b);break;
            case 6: h(l,r,t);v(l,t,b);h(l,r,b);break;
            case 8: h(l,r,t);v(r,t,y);h(l,r,y);v(l,y,b);h(l,r,b);break;
            case 16:h(l,r,t);h(l,r,b);v(l,t,b);v(r,t,b);break;
            case 17:v(l,t,b);v(r,t,b);h(l,r,y);h(l,r,b);break;
            case 20:case 23:case 25:{
                int start=t;
                if(c==25){h(x-2,x+2,t);start+=3;}
                if(c!=20)h(l,r,start);
                int fork=start+(b-start)/4;
                v(x,start,fork);line(x,fork,l,b);line(x,fork,r,b);
                break;
            }
            case 22:oval(l,t,r,b);break;
            case 26:h(l,r,t);v(r,t,b);h(l,r,y);break;
            case 27:v(l,t,b);h(l,r,t);h(l,r,y);h(l,r,b);break;
            case 28:h(l,r,t);h(l,r,b);v(l+2,t,b);v(r-2,t,b);break;
            case 29:{
                int step=(b-t>=12)?3:2;
                h(x-2,x+2,t);h(l,r,t+step);
                oval(l+1,t+2*step+1,r-1,b);break;
            }
        }
    }
    void standing(int m,int l,int t,int r,int b){
        if(m==20){v(r,t,b);return;}
        bool right=m<4,twice=(m&2)!=0;
        if(m&1){v(r,t,b);r-=4;}
        int x=right?l:r,y=(t+b)/2;
        v(x,t,b);
        if(twice){h(l,r,y-2);h(l,r,y+2);}else h(l,r,y);
    }
    void flat(int m,int l,int t,int r,int b){
        int x=(l+r)/2;
        if(m==18){h(l,r,b);return;}
        h(l,r,m<13?b:t);
        if(m==12||m==17){v(x-3,t,b);v(x+3,t,b);}else v(x,t,b);
    }
    void syllable(int first,int m,int tail){
        int bottom=tail?17:27;
        bool mixed=(m>=9&&m<=11)||(m>=14&&m<=16)||m==19;
        if(m<8||m==20){
            int split=(m<8&&(m&1))?16:18;
            consonant(initialMap[first],2,4,split-1,bottom-1);
            standing(m,split+3,2,27,bottom);
        }else{
            int end=mixed?17:27;
            int split=tail?12:19;
            int flatVowel=mixed?(m<=11?8:m<=16?13:18):m;
            consonant(initialMap[first],mixed?3:6,2,mixed?end-1:24,split-3);
            flat(flatVowel,2,split,end,bottom);
            if(mixed){
                int side=m==9?0:m==10?1:m==14?4:m==15?5:20;
                standing(side,20,2,28,bottom);
            }
        }
        if(tail)consonant(tailMap[tail],5,20,25,29);
    }
};
inline void draw(uint16_t cp,uint8_t *out){
    memset(out,0,128);
    Pen pen{out};
    if(cp>=0xac00&&cp<=0xd7a3){
        int n=cp-0xac00;
        pen.syllable(n/588,n/28%21,n%28);
    }else if(cp>=0x3131&&cp<=0x314e)pen.consonant(cp-0x3131,5,6,25,24);
    else if(cp>=0x314f&&cp<=0x3163){
        int m=cp-0x314f;
        if(m<8||m==20)pen.standing(m,9,3,m==20?15:21,26);
        else if(m==8||m==12||m==13||m==17||m==18)pen.flat(m,3,10,27,m==18?15:20);
        else{
            pen.flat(m<=11?8:m<=16?13:18,2,14,16,22);
            pen.standing(m==9?0:m==10?1:m==14?4:m==15?5:20,19,3,28,26);
        }
    }
}
}
