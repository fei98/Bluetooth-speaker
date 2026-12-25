// Host-side renderer and boundary checks. Run from the firmware directory.
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#ifdef NDEBUG
#undef NDEBUG
#endif
#include <assert.h>
namespace panel {
uint16_t lcd[320][480];
static void blit(int x,int y,int w,int h,const uint16_t *data){
    assert(x>=0 && y>=0 && w>0 && h>0 && x+w<=480 && y+h<=320);
    for(int i=0;i<h;i++)memcpy(&lcd[y+i][x],data+i*w,2*w);
}
}
#include "../src/orbit.h"

static void dump(const char *path){
    auto f=fopen(path,"wb");
    assert(f);
    size_t written=fwrite(panel::lcd,1,sizeof(panel::lcd),f);
    assert(written==sizeof(panel::lcd));
    fclose(f);
}
int main(int argc,char** argv){
    using namespace orbit;
    FILE *preview=argc==2?fopen(argv[1],"wb"):nullptr;
    assert(argc==1 || preview);
    enter(-1,false);
    dump("local/unsynced.raw");
    unsigned peak=0,peakSamples=0,total=0;
    for(int i=0;i<800;i++){
        int sec=(20*3600+36*60+56+i/10)%86400;
        timeChanged(sec);
        update(8000+i*100,true);
        if(preview && i<80){
            auto n=fwrite(panel::lcd,1,sizeof(panel::lcd),preview);
            assert(n==sizeof(panel::lcd));
        }
        if(i==34)dump("local/actual.raw");
        if(i==40)dump("local/roll.raw");
        if(peak<lastPixels)peak=lastPixels;
        if(used>peakSamples)peakSamples=used;
        total+=lastPixels;
        for(int y=0;y<320;y++)for(int x=0;x<480;x++){
            if(heads[(y/8)*cols+x/16]<2)assert(panel::lcd[y][x]==base(x,y));
        }
    }
    if(preview)fclose(preview);
    assert(overflows==0);
    printf("Frames %u. Pixels mean/peak %u/%u. Peak samples %u.\n",frames,total/frames,peak,peakSamples);
    for(int sec=0;sec<=86400;sec++){
        timeChanged(sec%86400);
        assert(digits[0]*36000+digits[1]*3600+digits[2]*600+digits[3]*60+digits[4]*10+digits[5]==sec%86400);
    }
    timeChanged(-1);
    enter(0,true);
    for(auto d:digits)assert(!d);
    puts("All clock transitions passed");
}
