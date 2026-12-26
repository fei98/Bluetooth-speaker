// Host exercise of the production menu with fake radio, storage, button and timer adapters.
#define CONTROL_CHECK
#include "screen_check.cpp"
#include <atomic>
#include "../src/clock_protocol.h"
#include "../src/link_policy.h"
static protocol::Clock wallClock;
static uint32_t now=10;
static uint32_t millis(){return now;}
static int64_t esp_timer_get_time(){return now*1000LL;}
static void delay(int t){now+=t;}
using esp_bd_addr_t=uint8_t[6];
using QueueHandle_t=int;
using esp_timer_handle_t=int;
struct esp_timer_create_args_t{void (*callback)(void *);const char *name;};
struct {int restarts=0;void restart(){++restarts;}} ESP;
#define RTC_NOINIT_ATTR
enum {ESP_RST_SW=3};
static int reason=ESP_RST_SW;
static int esp_reset_reason(){return reason;}
static uint64_t esp_rtc_get_time_us(){return uint64_t(now)*1000;}
struct {void printf(const char *,...){} void println(const char*){} void flush(){}} Serial;
enum {INPUT,ESP_OK=0,ESP_AVRC_PT_CMD_PLAY,ESP_AVRC_PT_CMD_PAUSE,ESP_AVRC_PT_CMD_FORWARD,
      ESP_AVRC_PT_CMD_BACKWARD,ESP_AVRC_PLAYBACK_PLAYING,pdTRUE=1};
#define ESP_ERROR_CHECK(x) ((void)0)
static int digitalRead(int){return 1;}
static void pinMode(int,int){}
static int xQueueCreate(int,int){return 1;}
static void xQueueSend(int,int*,int){}
static int queued=0;
static int xQueueReceive(int,int* key,int){
    if(!queued)return 0;
    *key=queued;queued=0;return 1;
}
static int xQueuePeek(int,int*,int){return 0;}
#include "../src/pixel_level.h"
enum {LOW=0,HIGH=1};
static int bl=-1;
static void digitalWrite(int pin,int value){assert(pin==16);bl=value;}
static int esp_bt_gap_get_bond_device_num(){return 2;}
static int esp_bt_gap_get_bond_device_list(int *n,esp_bd_addr_t *a){*n=2;a[1][0]=1;return 0;}
static int esp_bt_dev_set_device_name(const char*){return 0;}
namespace panel{constexpr int BL=16;static PixelLevel brightness;}
namespace prefs {
struct Options {
    int bluetooth=1,automatic=1,mode=0,lyrics=1,night=0,theme=0,reverse=0;
    int twelve=0,sleep=0,notice=1,shortcuts=1,brightness=80,limit=50;
};
static Options opts;
static const char *deviceName="Pixel Bakery";
static std::atomic<int> gain{35};
static void change(){}
static void save(bool=false){}
static bool renameDevice(const char*){return true;}
}
namespace speaker{
static bool ready=true,connected=true,streaming=false,audible=true;
static uint32_t lastSignal=0;
static std::atomic<unsigned> peak{900};
static void mute(){}
}
#include "../src/captions.h"
namespace media{
static int playState=-1,button=-1;
static std::atomic<int> incoming{-1};
static unsigned position=10000,duration=200000;
static void volume(int v,bool=true){prefs::gain=v;}
static bool press(int key){button=key;return true;}
}
namespace music {
constexpr int bg=0x20c6;
static void meters(){}
static void enter(){}
static bool pageDue(){return false;}
static void text(bool=false,uint16_t paper=bg,uint16_t ink=0xffff,uint16_t detail=0xffff){
    panel::rect(0,184,480,108,paper);
    if(!prefs::opts.lyrics)return;
    screen::label(240,209,media::captions.primary(),32,ink,paper,456,1);
    screen::label(240,268,media::captions.secondary(),24,detail,paper,456,1);
}
}
namespace reconnect {
static ReconnectPlan plan;
static int resumeOverride=-1;
static bool resumeLink=true;
static esp_bd_addr_t active={};
static uint32_t deadline;
static char activeName[40]="Pixel 8";
static bool pairing=false,switching=false;
static void lookup(uint8_t*,char *name){strcpy(name,activeName);}
static void pair(){pairing=true;deadline=millis()+120000;}
static void selectPeer(uint8_t*){switching=true;}
static void forget(uint8_t*){}
static void disconnect(){speaker::connected=false;}
}
namespace netClock {
enum class Phase{Idle,Scanning};
enum class Result{None,Working,Connected,Synced,JoinError,TimeError,StorageError};
static int lastSync=-1;
static Phase phase=Phase::Idle;
static Result result=Result::None;
static protocol::Network saved;
static bool pending=false;
static uint32_t due;
static void configure(protocol::Network){pending=true;result=Result::Working;}
static void forget(){saved={};}
}
namespace portal{
static bool submitted=false,active=false,allow=true,restartPending=false;
static uint32_t started;
static void prepare(){started=millis();}
static bool settled(){return allow;}
static protocol::Network proposed;
static const char *ssid="PixelShop-TEST";
static uint32_t expires;
static bool open(){active=true;expires=millis()+300000;return true;}
static void close(){active=false;submitted=false;}
static bool qr(bool){return false;}
}
#include "../src/alarms.h"
namespace alarms {
static bool storageOK=true;
static bool save(){return storageOK;}
static void dismiss(bool snooze){schedule.stop(millis(),snooze);}
}
namespace gallery {
static bool requested=false,joining=false,done=false;
static uint32_t deadline=0;
static int count=0;
static int size(){return count;}
static bool available(){return true;}
static void prepare(){requested=true;portal::prepare();}
static bool start(){joining=true;return true;}
static bool address(){return true;}
static bool open(){portal::expires=millis()+600000;return true;}
static void close(){requested=joining=false;}
static bool qr(){return true;}
static bool musicPage(bool,bool,const char*){return false;}
}
#include "../src/controls.h"
#include "../src/setup_resume.h"
static void act(int e){
    controls::input(e);
    controls::tick(54000);
}
int main(int argc,char **argv){
    using namespace controls;
    openAtlas();begin();
    for(int g=0;g<6;g++){
        group=g;item=0;show(List);
        for(int j=0;j<count();++j){item=j;render();}
    }
    group=0;show(Grid);input(1,5);assert(group==5);
    input(-1,5);assert(group==0);show(Home);act(1);assert(prefs::gain==37);
    speaker::streaming=true;act(11);assert(media::button==ESP_AVRC_PT_CMD_PAUSE);
    media::playState=0;speaker::lastSignal=now;
    assert(toggleKey()==ESP_AVRC_PT_CMD_PAUSE);
    now+=800;assert(toggleKey()==ESP_AVRC_PT_CMD_PLAY);
    media::playState=ESP_AVRC_PLAYBACK_PLAYING;
    speaker::streaming=false;now+=2100;tick(54000);
    act(11);assert(media::button==ESP_AVRC_PT_CMD_PLAY);
    act(12);assert(media::button==ESP_AVRC_PT_CMD_FORWARD);
    act(13);assert(media::button==ESP_AVRC_PT_CMD_BACKWARD);
    act(20);assert(page==Grid);act(11);act(1);act(1);act(11);
    assert(page==Prompt&&!yes);act(11);assert(page==List&&!reconnect::pairing);
    act(11);act(1);act(11);assert(page==Pair&&reconnect::pairing);
    act(20);assert(!reconnect::pairing);act(1);act(11);assert(page==History);
    act(1);act(11);act(11);assert(reconnect::switching);
    group=1;item=3;show(List);act(11);assert(page==Note&&!gallery::requested);
    strcpy(netClock::saved.ssid,"test");act(11);speaker::streaming=true;act(11);
    assert(page==Note&&!gallery::requested);speaker::streaming=false;act(11);act(11);
    assert(page==Preparing&&gallery::joining);tick(54000);assert(page==Album&&gallery::requested);
    now+=600001;tick(54000);assert(page==Note&&!gallery::requested);
    act(11);act(11);tick(54000);act(20);assert(page==Note&&!gallery::requested);
    act(11);item=2;opts.mode=2;act(11);assert(opts.mode==0);
    act(11);assert(opts.mode==musicMode::Cat);
    act(11);assert(opts.mode==musicMode::Simple);
    act(11);assert(opts.mode==musicMode::Clock);
    gallery::count=1;act(11);assert(opts.mode==musicMode::Album);
    act(11);assert(opts.mode==musicMode::Vinyl);
    assert(!strcmp(value(2),"琥珀黑胶"));
    group=2;show(Grid);act(11);speaker::streaming=true;act(11);
    assert(page==Note&&!portal::active);act(11);speaker::streaming=false;
    portal::allow=false;act(11);assert(page==Preparing&&!portal::active);
    now+=7100;tick(54000);assert(page==Note&&!portal::active);
    act(11);portal::allow=true;
    act(11);assert(page==Hotspot&&portal::active&&!web);
    act(11);assert(web);now+=300001;tick(54000);
    assert(!portal::active&&page==Note);act(11);act(11);act(20);assert(!portal::active);
    act(11);portal::submitted=true;tick(54000);
    assert(!portal::active&&netClock::pending&&page==Result);
    netClock::result=netClock::Result::JoinError;tick(54000);
    act(11);act(20);act(1);act(11);act(11);assert(page==Manual);
    act(1);act(11);act(1);act(11);
    assert(wallClock.seconds(millis())==16*3600+60);
    assert(displayTime(0)==0);opts.twelve=1;
    assert(displayTime(0)==43200&&displayTime(43200)==43200&&displayTime(86399)==43199);
    group=4;show(Grid);act(11);act(11);act(-1);act(20);
    assert(opts.brightness==80&&panel::brightness.level==80&&bl==HIGH);
    act(11);act(-1);assert(panel::brightness.level==75&&bl==HIGH);
    act(11);assert(opts.brightness==75);
    opts.night=1;show(Home);tick(23*3600);
    assert(panel::brightness.level==12&&bl==HIGH);
    opts.sleep=1;now+=60001;tick(23*3600);assert(bl==LOW);
    act(11);assert(bl==HIGH&&page==Home&&panel::brightness.level==75);
    opts.sleep=0;opts.night=0;show(List);tick(54000);
    act(1);act(1);act(11);assert(opts.theme==1);
    now+=15001;tick(54000);assert(page==Home&&!inMenu);
    opts.mode=1;opts.theme=0;p=night;seconds=51960;
    media::duration=210000;media::position=97000;
    media::Field fields[3]={{"像素音乐",1},{"小店",1},{}};
    assert(media::captions.accept(now,fields,3,false,false));
    musicPage(true,true);dump("menu-player");
    char label[16];
    screen::formatTime(label,97000);assert(!strcmp(label,"01:37"));
    screen::formatTime(label,3723000);assert(!strcmp(label,"1:02:03"));
    screen::formatTime(label,0xffffffffu);assert(!strcmp(label,"--:--"));
    auto pixels=[](int y,int x){
        int n=0;
        for(int j=y-10;j<y+10;j++)for(int i=x;i<x+71;i++)n+=panel::lcd[j][i]!=screen::p.bg;
        return n;
    };
    assert(pixels(270,0)>50&&pixels(270,409)>50);
    strcpy(fields[0].text,"한글 테스트 · 音乐");
    strcpy(fields[1].text,"가나다라마바사");
    assert(media::captions.accept(now,fields,3,false,false));
    musicPage(false,true);dump("menu-korean");
    media::position=3723000;media::duration=8400000;
    musicPage(false,false);assert(pixels(270,0)>50&&pixels(270,409)>50);
    media::position=97000;media::duration=210000;
    assert(panel::lcd[270][100]==screen::p.accent);
    media::Field empty[3]={};
    assert(!media::captions.accept(now,empty,0,true,false));
    assert(media::captions.expire(now+2000));
    musicPage(false,true);
    for(int y=135;y<241;y++)for(int x=0;x<480;x++)assert(panel::lcd[y][x]==screen::p.bg);
    assert(panel::lcd[270][100]==screen::p.accent);
    opts.mode=musicMode::Vinyl;
    musicPage(true,true);
    for(int y=184;y<292;y++)for(int x=0;x<480;x++)assert(panel::lcd[y][x]==vinyl::paper);
    const uint16_t centerStart=panel::lcd[91][266],arm=panel::lcd[28][338];
    now+=600;speaker::peak=2000;musicPage(false,false);
    assert(panel::lcd[91][266]!=centerStart&&panel::lcd[28][338]==arm);
    assert(vinyl::envelope>.5f);
    uint32_t phase=vinyl::phaseMs;
    speaker::audible=false;now+=100;musicPage(false,false);
    assert(vinyl::phaseMs==phase);speaker::audible=true;
    media::Field calm[3]={{"微风吹过安静的街角",1},{},{}};
    assert(media::captions.accept(now,calm,1,false,false));
    musicPage(false,true);dump("menu-vinyl");
    for(int y=268;y<292;y++)for(int x=0;x<480;x++)assert(panel::lcd[y][x]==vinyl::paper);
    if(argc==2){
        FILE *film=fopen(argv[1],"wb");assert(film);
        opts.twelve=0;seconds=21*3600+36*60;
        musicPage(true,true);
        for(int i=0;i<100;i++){
            float pulse=.56f+.23f*cosf(i*.502655f)+.2f*cosf(i*.753982f);
            speaker::peak=unsigned(1900*pulse*pulse);
            media::position=97000+i*80;
            now+=80;musicPage(false,false);
            assert(fwrite(panel::lcd,1,sizeof(panel::lcd),film)==sizeof(panel::lcd));
        }
        fclose(film);
    }
    opts.mode=musicMode::Cat;musicPage(true,true);
    assert(panel::lcd[306][100]==screen::p.accent);
    musicPage(false,true);
    assert(panel::lcd[306][100]==screen::p.accent);
    media::position=0;musicPage(false,false);
    assert(panel::lcd[306][76]==screen::p.focus&&panel::lcd[306][100]==screen::p.edge);
    media::position=media::duration;musicPage(false,false);
    assert(panel::lcd[306][404]==screen::p.focus);
    media::duration=0;musicPage(false,false);
    assert(panel::lcd[306][100]==screen::p.edge);
    opts.twelve=0;group=3;item=3;show(List);
    wallClock.setDateTime(alarms::serial({2026,12,26}),51840000,millis());
    act(11);assert(page==AlarmList);
    act(11);assert(page==AlarmEdit);
    act(1);act(11);input(1,30);act(11);
    act(1);act(11);act(-1);act(11);
    assert(draft.mask==127&&draft.minute==30);
    act(1);act(1);act(11);act(1);act(11);
    assert(page==Note&&alarms::schedule.rules[0].enabled);
    act(11);dump("menu-alarms");
    act(11);act(1);act(1);act(11);input(-1,2);act(11);
    assert(page==AlarmDays);act(1);act(11);dump("menu-weekdays");
    input(1,6);act(11);assert(page==AlarmEdit&&draft.mask==125);
    dump("menu-edit");act(20);assert(alarms::schedule.rules[0].mask==127);
    act(20);act(1);act(11);assert(page==SetDate);act(20);
    assert(page==List);
    show(Home);seconds=51840;
    orbit::enter(seconds,true,false);calendarBar();orbit::update(3400,true,false);dump("menu-date");
    auto alarmPixel=panel::lcd[14][382];
    orbit::update(3401,true,true);dump("menu-both-online");
    orbit::update(3402,false,true);dump("menu-wifi-only");
    orbit::update(3403,false,false);dump("menu-offline");
    assert(panel::lcd[14][382]==alarmPixel);
    assert(!calendarChanged());
    seconds+=60;assert(!calendarChanged());
    seconds+=180;assert(calendarChanged());
    assert(alarms::schedule.tick(today()+1,27000,now));
    opts.sleep=1;now+=61000;tick(27000);assert(bl==HIGH&&inMenu);dump("menu-ringing");
    queued=11;tick(27001);assert(alarms::schedule.active<0&&alarms::schedule.pending);
    tick(27001);now+=300000;
    assert(alarms::schedule.tick(today()+1,27301,now));
    tick(27301);queued=20;tick(27301);tick(27301);
    assert(!alarms::schedule.pending&&alarms::schedule.active<0);
    assert(!ESP.restarts);
    portal::restartPending=true;netClock::pending=true;
    setupResume::finish();assert(!ESP.restarts);
    netClock::pending=false;netClock::result=netClock::Result::Synced;
    alarms::schedule.pending=2;alarms::schedule.due[1]=now+300000;
    show(Result);wallClock.setDateTime(alarms::serial({2028,2,28}),protocol::day-1400,millis());netClock::due=millis()+21600000;
    setupResume::finish();assert(ESP.restarts==1);
    now+=1750;wallClock=protocol::Clock{};
    assert(setupResume::restore()&&wallClock.seconds(millis())==1);
    assert(today()==alarms::serial({2028,2,29}));
    assert(alarms::schedule.pending==2&&alarms::schedule.due[1]-now==297400);
    assert(reconnect::resumeOverride==1&&!setupResume::restore());
    setupResume::resultPage();assert(page==Result&&netClock::due==millis()+21600000-850);
    assert(netClock::due-millis()>60000);
    reason=1;setupResume::saved.marker=setupResume::marker;
    assert(!setupResume::restore()&&setupResume::saved.marker==0);
    fclose(music::atlas);puts("PASS: menu, transport, pairing, switching, Wi-Fi guards, time and display settings");
}
