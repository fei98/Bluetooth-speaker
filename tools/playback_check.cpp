#ifdef NDEBUG
#undef NDEBUG
#endif
#include <assert.h>
#include <stdio.h>
#include <initializer_list>
#include "../src/playback.h"
#include "../src/pixel_level.h"
static bool step(MusicGate& g,uint32_t t,bool a){return g.tick(t,true,a,true);}
int main(){
    PixelLevel brightness;
    for(int level:{100,80,12,5,100}){
        brightness.set(level);
        for(int c=0;c<65536;c++){
            auto out=brightness.apply(c);
            assert((out&31)==((c&31)*level+50)/100);
            assert((out>>11)==((c>>11)*level+50)/100);
            assert(((out>>5)&63)==(((c>>5)&63)*level+50)/100);
        }
    }
    puts("PASS: RGB565 brightness and full-scale bypass");
    MusicGate g;
    assert(!step(g,0,true)&&!step(g,1499,true)&&step(g,1500,true));
    assert(step(g,1600,false)&&step(g,3399,false)&&!step(g,3400,false));
    g={};
    assert(!step(g,0,true)&&!step(g,200,false)&&!step(g,1999,false));
    for(unsigned t=2000;t<9000;t+=900){
        assert(!step(g,t,true)&&!step(g,t+500,false));
    }
    g={};
    step(g,0,true);step(g,500,false);step(g,849,true);step(g,1199,false);
    step(g,1548,true);step(g,1998,false);step(g,2347,true);
    assert(!step(g,2546,true)&&step(g,2547,true));
    assert(!g.tick(2548,false,true,true));
    assert(!step(g,2550,true)&&step(g,4050,true));
    assert(!g.tick(4051,true,true,false));
    g={};
    step(g,0,true);step(g,800,false);step(g,1150,true);
    assert(!step(g,2649,true)&&step(g,2650,true));
    g={};
    const uint32_t start=0xfffffe00u;
    assert(!step(g,start,true)&&!step(g,start+1499,true)&&step(g,start+1500,true));
    assert(step(g,start+1700,false)&&!step(g,start+3500,false));
    assert(dialVolume(0,-6)==0&&dialVolume(0,20)==20&&dialVolume(20,3)==26);
    assert(dialVolume(24,-4)==18&&dialVolume(99,1)==100&&dialVolume(100,6)==100);
    assert(lyricLimit(14)==28&&lyricLimit(28)==28&&lyricLimit(30)==16&&lyricLimit(56)==28);
    for(int i=29;i<=54;i++){
        int first=lyricLimit(i);
        assert(first<=28&&i-first+1<=28);
    }
    assert(gainTarget(0)==0&&gainTarget(100)==10000);
    for(int i=1;i<=100;i++)assert(gainTarget(i)>gainTarget(i-1));
    puts("PASS: alerts, silence, short video, jitter, resume, disconnect, rollover and volume curve");
}
