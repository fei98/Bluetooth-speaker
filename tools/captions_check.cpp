#ifdef NDEBUG
#undef NDEBUG
#endif
#include <cassert>
#include <cstdio>
#include "../src/captions.h"
#include "../src/track_progress.h"

static void testProgress(){
    media::TrackProgress p;
    assert(!p.valid());
    p.setDuration(180000);
    p.setPosition(60000);
    for(uint32_t t=1;t<=20;t++){
        p.boundary(t*1000);
        p.setDuration(0);
        p.setPosition(p.unknown);
        p.expire(t*1000+100);
        assert(p.valid()&&p.position==59000+t*1000);
        p.setDuration(180000);p.setPosition(60000+t*1000);
        assert(p.valid());
    }
    p.setPosition(35000);assert(p.position==35000);
    p.setPosition(0);assert(p.valid()&&p.position==0);
    p.setPosition(90000);p.boundary(24000);
    p.setDuration(105000);assert(!p.valid());
    p.setPosition(500);assert(p.valid()&&p.position==500);
    p.boundary(25000);p.setPosition(100);p.setDuration(155000);
    assert(p.valid()&&p.position==100&&p.duration==155000);
    p.clear();assert(!p.valid()&&!p.duration&&p.position==p.unknown);
    p.setPosition(8000);assert(!p.valid());
    p.setDuration(90000);assert(p.valid());
    const uint32_t wrap=0xffffff00u;
    p.boundary(wrap);p.expire(wrap-1);assert(p.valid());
    p.boundary(wrap+4500);p.expire(wrap+4999);assert(p.valid());
    p.expire(wrap+5000);assert(!p.valid()&&!p.duration);
    puts("PASS: progress across 20 lyric changes, seek, skip, late duration, timeout and rollover");
}

int main(){
    testProgress();
    using namespace media;
    Field values[3]={};
    auto expect=[](const char *line,const char *detail){
        assert(!strcmp(captions.primary(),line)&&!strcmp(captions.secondary(),detail));
    };
    assert(blankText(nullptr,0));
    assert(blankText((const uint8_t*)" \r\n\t",4));
    assert(blankText((const uint8_t*)"　",3));
    assert(blankText((const uint8_t*)"\xe2\x80\x8b",3));
    assert(!blankText((const uint8_t*)"  A ",4));

    // A partial response must not promote an artist or album to the title.
    strcpy(values[1].text,"Artist");
    strcpy(values[2].text,"Album");
    assert(!captions.accept(10,values,6,true,true));
    expect("","");
    strcpy(values[0].text,"Line A");
    assert(captions.accept(50,values,1,false,false));
    expect("Line A","Artist");
    assert(!captions.expire(4000)); // Unchanged metadata is not an explicit gap.

    memset(values,0,sizeof(values));
    assert(!captions.accept(5000,values,0,true,false));
    strcpy(values[2].text,"Album");
    assert(!captions.accept(5100,values,4,false,false));
    strcpy(values[1].text,"Artist");
    assert(!captions.accept(5300,values,2,false,false));
    expect("Line A","Artist");
    strcpy(values[0].text,"Line B");
    assert(captions.accept(5400,values,1,false,false));
    expect("Line B","Artist");
    assert(!captions.expire(7000));

    // Empty responses and repeated track notifications do not extend the hold.
    values[0].text[0]=0;
    assert(!captions.accept(8000,values,1,false,false));
    assert(!captions.accept(9300,values,0,true,false));
    assert(!captions.expire(9999));
    expect("Line B","Artist");
    assert(captions.expire(10000));
    assert(!captions.expire(10001));
    expect("","");
    assert(!captions.accept(10200,values,2,false,false));
    expect("","");
    strcpy(values[0].text,"Title");
    strcpy(values[1].text,"Title");
    assert(captions.accept(10500,values,3,false,false));
    expect("Title","");
    memset(values,0,sizeof(values));
    assert(captions.accept(10501,values,0,true,true));
    expect("","");

    // State changes, explicit skip and millisecond wraparound.
    strcpy(values[0].text,"C");
    assert(captions.accept(0xfffff000u,values,1,true,false));
    values[0].text[0]=0;
    const uint32_t t=0xffffff00u;
    assert(!captions.accept(t,values,0,true,false));
    assert(!captions.expire(t+1999u)&&captions.expire(t+2000u));
    expect("","");
    strcpy(values[0].text,"D");
    assert(captions.accept(3000,values,1,true,false));
    memset(values,0,sizeof(values));
    assert(!captions.accept(3100,values,0,true,false));
    assert(captions.accept(3200,values,0,true,true));
    expect("","");
    // A previous alternate lyric source cannot turn a partial reply into a title.
    strcpy(values[0].text,"Track");
    strcpy(values[1].text,"Verse");
    assert(captions.accept(4000,values,3,true,false));
    strcpy(values[1].text,"More");
    assert(captions.accept(5000,values,2,false,false));
    expect("More","Track");
    memset(values,0,sizeof(values));
    assert(!captions.accept(5200,values,0,true,false));
    strcpy(values[1].text,"Artist");
    assert(!captions.accept(5300,values,2,false,false));
    expect("More","Track");
    strcpy(values[0].text,"Next");
    assert(captions.accept(5550,values,1,false,false));
    expect("Next","Artist");
    // A missing title plus a static artist must stay blank. A changing field
    // can still carry the lyrics when the title is absent.
    for(int field=1;field<3;++field){
        memset(values,0,sizeof(values));
        strcpy(values[field].text,"A");
        captions.accept(10000,values,1<<field,true,true);
        expect("","");
        captions.accept(11000,values,1<<field,true,false);
        expect("","");
        strcpy(values[field].text,"B");
        assert(captions.accept(12000,values,1<<field,true,false));
        expect("B","");
        values[field].text[0]=0;
        captions.accept(13000,values,1<<field,true,false);
        expect("B","");
        assert(captions.expire(15000));expect("","");
    }
    puts("PASS: partial metadata, blank text, 2 s hold, expiry, replacement, hard reset and rollover");
}
