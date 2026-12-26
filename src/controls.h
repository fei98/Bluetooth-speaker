#pragma once
#include "knob_logic.h"
#include "screen.h"
#include "playback.h"
#include "music_mode.h"
#include "vinyl.h"


namespace controls {
using namespace screen;
using prefs::opts;
enum Page {Home,Grid,List,Level,Manual,Prompt,History,Peer,Pair,Hotspot,Result,Note,Rename,Preparing,Album,AlarmList,AlarmEdit,AlarmDays,SetDate};
static Page page=Home;
static std::atomic<bool> inMenu{false};
static QueueHandle_t keys;
static esp_timer_handle_t timer;
static void sample(void*){
    static KnobLogic knob;
    int action=knob.poll(millis(),digitalRead(35)*2+digitalRead(39),!digitalRead(36),inMenu.load());
    if(action)xQueueSend(keys,&action,0);
}
static int group=0,item=0,peer=0,numPeers=0,amount=0,hour=0,minute=0;
static bool yes=false,editingMinutes=false,web=false,redraw=true,overlay=false;
static uint32_t touched=0,shownAt=0,lastTick=0,hold=0;
static bool volumeOpen=false,waitingPeer=false;
static int lastMeter=-1;
static esp_bd_addr_t peers[16];
static const char *question="",*message="";
static Page cancelTo=List;
static int seconds=-1;
static char edited[25];
static const char letters[]="ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_ ";
static int cursor=0;
static const char *const entries[][9]={
    {"蓝牙","当前设备","连接新设备","历史设备","自动回连","断开连接","清除配对记录","蓝牙名称"},
    {"音量","开机音量上限","音乐画面","我的相册","歌词文字","静音切换","播放或暂停","上一首","下一首"},
    {"手机扫码配网","已保存网络","立即联网校时","上次网络校时","清除网络"},
    {"手动校时","时间格式","立即联网校时","我的闹钟","设置日期"},
    {"屏幕亮度","夜间调暗","设置主题","自动熄屏"},
    {"旋钮方向","多击切歌","连接提示","设备信息","重新启动","重置用户设置"}
};
static int count(){
    int n=0;while(n<9&&entries[group][n])++n;
    return n;
}
static int wrap(int n,int max){return (n%max+max)%max;}
static int displayTime(int sec){
    if(sec<0||!opts.twelve)return sec;
    return (sec/3600+11)%12*3600+3600+sec%3600;
}
static const char* hhmm(int sec){
    static char text[16];
    if(sec<0)return "--:--";
    int t=displayTime(sec);
    snprintf(text,sizeof(text),"%02d:%02d%s",t/3600,t/60%60,opts.twelve?(sec<43200?" AM":" PM"):"");
    return text;
}
static void backlight(){
    int percent=opts.brightness;
    if(page==Level&&group==4)percent=amount;
    else if(page==Home&&opts.night&&seconds>=0&&(seconds<7*3600||seconds>=22*3600))percent=std::min(percent,12);
    if(page==Hotspot||page==Album)percent=100;
    // Pulse-width modulation causes banding on this panel. Drive BL only as a switch.
    bool lit=!(page==Home&&opts.sleep&&millis()-touched>=60000);
    static int last=-1;
    if(last!=int(lit)){digitalWrite(panel::BL,lit?HIGH:LOW);last=int(lit);}
    if(panel::brightness.set(percent))redraw=true;
}
static void begin(){
    p=opts.theme?cream:night;
    pinMode(35,INPUT);pinMode(39,INPUT);pinMode(36,INPUT);
    keys=xQueueCreate(40,sizeof(int));
    if(!keys)abort();
    esp_timer_create_args_t config={};
    config.callback=sample;config.name="dial";
    ESP_ERROR_CHECK(esp_timer_create(&config,&timer));
    ESP_ERROR_CHECK(esp_timer_start_periodic(timer,1000));
    touched=millis();backlight();
}
static void show(Page next){
    lastTick=~0u;volumeOpen=false;waitingPeer=false;
    page=next;inMenu=page!=Home;redraw=true;overlay=false;touched=millis();
}
static void note(const char *s,Page back=List){
    message=s;cancelTo=back;show(Note);
}
static void confirm(const char *s,Page back=List){
    question=s;cancelTo=back;yes=false;show(Prompt);
}
static void hint(const char *s){
    toast(s);volumeOpen=false;overlay=true;shownAt=millis();hold=1250;
}
static void volumeHint(){
    char s[24];snprintf(s,sizeof(s),"%d%%",prefs::gain.load());
    int amount=prefs::gain.load();
    if(!volumeOpen){
        tile(54,234,372,54,p.edge);
        tile(57,237,366,48,p.tile);
        label(70,249,"音量",22,p.ink,p.tile);
        box(130,253,212,16,p.edge);
        lastMeter=0;
    }
    int pos=(amount*212+50)/100;
    if(pos>lastMeter)box(130+lastMeter,253,pos-lastMeter,16,p.accent);
    if(pos<lastMeter)box(130+pos,253,lastMeter-pos,16,p.edge);
    lastMeter=pos;
    box(348,249,60,22,p.tile);
    label(406,249,s,22,p.focus,p.tile,60,2);
    volumeOpen=true;overlay=true;shownAt=millis();hold=950;
}
#include "alarm_ui.h"
static int peerCount(){
    if(!speaker::ready)return 0;
    int n=16;
    return esp_bt_gap_get_bond_device_list(&n,peers)==ESP_OK?std::min(16,n):0;
}
static const char *on(bool enabled){return enabled?"开启":"关闭";}
static const char *value(int idx){
    static char text[40];
    switch(group*10+idx){
        case 0:return on(opts.bluetooth);
        case 1:return speaker::connected?reconnect::activeName:reconnect::switching||reconnect::plan.active?"连接中":"未连接";
        case 3:snprintf(text,sizeof(text),"%d",speaker::ready?std::max(0,esp_bt_gap_get_bond_device_num()):0);return text;
        case 4:return on(opts.automatic);
        case 7:return prefs::deviceName;
        case 10:case 11:case 40:
            snprintf(text,sizeof(text),"%d%%",group==4?int(opts.brightness):idx?int(opts.limit):prefs::gain.load());return text;
        case 12:return musicMode::title(opts.mode);
        case 13:snprintf(text,sizeof(text),"%d / 12",gallery::size());return text;
        case 14:return on(opts.lyrics);
        case 21:return netClock::saved.ssid[0]?netClock::saved.ssid:"未配置";
        case 23:return netClock::lastSync>=0?hhmm(netClock::lastSync):"本次尚未";
        case 31:return opts.twelve?"12 小时":"24 小时";
        case 41:return opts.night?"22:00-07:00":"关闭";
        case 42:return opts.theme?"奶油":"深色";
        case 43:return opts.sleep?"60 秒":"关闭";
        case 50:return opts.reverse?"反向":"正向";
        case 51:return on(opts.shortcuts);
        case 52:return on(opts.notice);
        default:return ">";
    }
}
static const char *status(){
    using R=netClock::Result;
    switch(netClock::result){
        case R::Connected:return "已联网，正在校时";
        case R::Synced:return "联网和校时成功";
        case R::JoinError:return "连接失败，请检查网络和密码";
        case R::StorageError:return "网络配置保存失败";
        case R::TimeError:return "已联网，校时失败";
        default:return "正在连接网络";
    }
}
static void listRow(int i){
    if(page==History){
        char name[40];reconnect::lookup(peers[i],name);
        row(i%5,name,speaker::connected&&!memcmp(peers[i],reconnect::active,6)?"已连接":">",i==peer);
    }else row(i%5,entries[group][i],value(i),i==item);
}
static void manualFields(){
    char buf[16];snprintf(buf,sizeof(buf),"%02d : %02d",hour,minute);
    center(103,buf,32,p.ink);
    center(165,editingMinutes?"调整分钟":"调整小时",24,p.focus);
}
static void nameCursor(){
    char symbol[]={'<',' ',cursor>=2?letters[cursor-2]:' ',' ','>',0};
    box(170,163,140,28,p.bg);
    center(163,cursor==0?"< 保存 >":cursor==1?"< 删除 >":symbol[2]==' '?"< 空格 >":symbol,28,p.focus);
}
static void render(){
    redraw=false;
    char buf[64];
    if(page==Grid){grid(group,hhmm(seconds));return;}
    if(page==Level){level(entries[group][item],amount);return;}
    box(0,0,480,320,p.bg);
    if(page>=AlarmList){drawSchedule();return;}
    if(page==List||page==History){
        int n=page==List?count():numPeers,top=(page==List?item:peer)/5*5;
        snprintf(buf,sizeof(buf),"%d / %d",top/5+1,(n+4)/5);
        header(page==List?titles[group]:"历史设备",buf);
        for(int i=top;i<std::min(top+5,n);++i)listRow(i);
        footer();return;
    }
    if(page==Prompt){
        header("操作确认","");center(90,question,26,p.ink);
        center(175,yes?"<  确认操作  >":"<  取消  >",28,p.focus);
        footer();return;
    }
    if(page==Peer){
        char name[40];reconnect::lookup(peers[peer],name);header(name,"");
        row(0,"连接设备",">",!yes);row(1,"删除设备",">",yes);footer();return;
    }
    if(page==Manual){
        header("手动校时","24 H");
        manualFields();
        footer("旋转调节     单击确认     长按取消");return;
    }
    if(page==Rename){
        header("蓝牙名称","24 MAX");
        center(89,edited,28,p.ink);
        nameCursor();
        footer("旋转选字     单击录入     长按取消");return;
    }
    if(page==Pair){
        header("蓝牙配对","");icon(216,70,0,3,p.accent);
        center(138,"请在蓝牙列表中选择",24,p.ink);
        center(182,prefs::deviceName,32,p.focus);
        footer("长按退出配对");return;
    }
    if(page==Preparing){
        header(gallery::requested?"音乐相册":"手机配网","");
        center(111,gallery::requested?"正在连接 Wi-Fi":"正在准备热点",28,p.focus);
        center(168,"退出后将恢复蓝牙",22,p.ink);
        footer("长按取消");return;
    }
    if(page==Album){
        header("音乐相册","扫码上传");
        if(!gallery::qr())label(22,128,"二维码不可用",22,p.ink,p.bg);
        label(248,81,"手机扫码选照片",26,p.focus,p.bg);
        label(248,128,"连接同一 Wi-Fi",22,p.ink,p.bg);
        label(248,166,"选图后自动压缩",22,p.ink,p.bg);
        label(248,204,"无需安装应用",22,p.accent,p.bg);
        footer("仅限可信网络     长按退出并重启");return;
    }
    if(page==Hotspot){
        header("手机配网",web?"2 / 2":"1 / 2");
        bool ok=portal::qr(web);
        label(249,77,web?"扫码打开网页":"扫码连接热点",26,p.focus,p.bg);
        label(249,122,web?"192.168.4.1":portal::ssid,22,p.ink,p.bg);
        label(249,165,web?"选择家庭网络":"保持无网连接",22,p.ink,p.bg);
        label(249,202,web?"提交后看本屏":"再单击旋钮",22,p.ink,p.bg);
        if(!ok){box(16,53,220,220,p.bg);label(22,128,"二维码不可用",22,p.ink,p.bg);}
        footer("单击切换二维码     长按退出");return;
    }
    header(page==Result?"网络校时":titles[group],"");
    center(116,page==Result?status():message,24,p.ink);
    if(page==Result)center(175,portal::restartPending?"完成后自动重启":"单击返回设置",20,p.muted);
    footer(portal::restartPending?"正在完成配网":"单击返回");
}
static void transport(int key){
    const char *reply=nullptr;
    if(!opts.bluetooth)reply="请在设置中开启蓝牙";
    else if(!speaker::connected)reply="长按进入蓝牙设置";
    else if(!media::press(key))reply="设备暂不支持控制";
    else reply=key==ESP_AVRC_PT_CMD_PAUSE?"暂停":key==ESP_AVRC_PT_CMD_PLAY?"继续播放":
          key==ESP_AVRC_PT_CMD_FORWARD?"下一首":"上一首";
    if(page==Home)hint(reply);
    else note(reply);
}
static int toggleKey(){
    // Some senders keep stale AVRCP state while delivering valid PCM.
    uint32_t signal=speaker::lastSignal;
    bool recent=signal!=0&&millis()-signal<650;
    bool playing=speaker::streaming&&(recent||media::playState<0||media::playState==ESP_AVRC_PLAYBACK_PLAYING);
    return playing?ESP_AVRC_PT_CMD_PAUSE:ESP_AVRC_PT_CMD_PLAY;
}
static void reboot(){
    prefs::save(true);speaker::mute();delay(80);ESP.restart();
}
static void startPair(){
    reconnect::pair();show(Pair);
}
static void proceed(){
    if(cancelTo==Peer){
        reconnect::forget(peers[peer]);note("已请求删除设备");return;
    }
    switch(group*10+item){
        case 0:opts.bluetooth=!opts.bluetooth;prefs::change();reboot();break;
        case 2:startPair();break;
        case 5:reconnect::disconnect();note("已请求断开连接");break;
        case 6:{
            int n=peerCount();reconnect::disconnect();
            for(int i=0;i<n;++i)reconnect::forget(peers[i]);
            note("已请求清除配对");break;
        }
        case 24:netClock::forget();note(netClock::saved.ssid[0]?"清除失败":"网络配置已清除");break;
        case 54:reboot();break;
        case 55:prefs::renameDevice("Pixel Bakery");opts=prefs::Options{};prefs::change();reboot();break;
    }
}
static void choose(){
    if(group==0&&item&&!speaker::ready){note("请先开启蓝牙");return;}
    switch(group*10+item){
        case 0:confirm("切换蓝牙并重启？");return;
        case 1:note(speaker::connected?reconnect::activeName:"尚未连接设备");return;
        case 2:if(speaker::connected)confirm("断开当前设备并配对？");else startPair();return;
        case 3:
            numPeers=peerCount();peer=0;
            if(numPeers)show(History);else note("暂无配对记录");
            return;
        case 4:opts.automatic^=1;if(!opts.automatic)reconnect::plan.linked();break;
        case 5:confirm("断开当前设备？");return;
        case 6:confirm("清除全部蓝牙配对？");return;
        case 7:
            strcpy(edited,prefs::deviceName);cursor=1;show(Rename);return;
        case 10:case 11:case 40:
            amount=group==4?int(opts.brightness):item?int(opts.limit):prefs::gain.load();
            show(Level);return;
        case 12:opts.mode=musicMode::next(opts.mode,gallery::size()>0);break;
        case 13:
            if(!gallery::available()){note("存储区不可用，已保护");return;}
            if(!netClock::saved.ssid[0]){note("请先配置家庭网络");return;}
            if(speaker::streaming){note("请先暂停播放");return;}
            if(netClock::pending||netClock::phase==netClock::Phase::Scanning){note("请等待配网结束");return;}
            gallery::prepare();show(Preparing);return;
        case 14:opts.lyrics^=1;break;
        case 15:{
            static int previous=35;
            if(prefs::gain){previous=prefs::gain;media::volume(0);}
            else media::volume(previous);
            redraw=true;break;
        }
        case 16:transport(toggleKey());return;
        case 17:transport(ESP_AVRC_PT_CMD_BACKWARD);return;
        case 18:transport(ESP_AVRC_PT_CMD_FORWARD);return;
        case 20:
            if(speaker::streaming){note("请先暂停播放");return;}
            if(netClock::pending||netClock::phase==netClock::Phase::Scanning){note("请等待配网结束");return;}
            portal::prepare();show(Preparing);
            return;
        case 21:note(value(1));return;
        case 22:case 32:
            if(!netClock::saved.ssid[0]){note("请先配置网络");return;}
            if(speaker::streaming){note("请先暂停播放");return;}
            if(netClock::phase==netClock::Phase::Idle){netClock::due=millis();netClock::result=netClock::Result::Working;}
            show(Result);return;
        case 23:note(value(3));return;
        case 24:confirm("清除已保存的网络？");return;
        case 30:
            pendingDate=-1;
            hour=std::max(0,seconds)/3600;minute=std::max(0,seconds)/60%60;
            editingMinutes=false;show(Manual);return;
        case 31:opts.twelve^=1;break;
        case 33:selectedAlarm=0;show(AlarmList);return;
        case 34:editingDate=validDate()?alarms::date(today()):alarms::Date{2026,1,1};
            field=0;show(SetDate);return;
        case 41:opts.night^=1;break;
        case 42:opts.theme^=1;p=opts.theme?cream:night;redraw=true;break;
        case 43:opts.sleep^=1;break;
        case 50:opts.reverse^=1;break;
        case 51:opts.shortcuts^=1;break;
        case 52:opts.notice^=1;break;
        case 53:note("Pixel Bakery   v1.4");return;
        case 54:confirm("重新启动设备？");return;
        case 55:confirm("重置偏好并重启？");return;
    }
    prefs::change();
    if(!redraw)listRow(item);
}
static void input(int event,int steps=1){
    bool asleep=page==Home&&opts.sleep&&millis()-touched>=60000;
    touched=millis();
    if(asleep)return;
    bool back=event==20,click=event==11;
    int d=abs(event)==1?(opts.reverse?-event:event)*steps:0;
    if(page!=Home&&!back&&!click&&!d)return;
    switch(page){
        case AlarmList:case AlarmEdit:case AlarmDays:case SetDate:scheduleInput(d,back);break;
        case Home:
            if(back)show(Grid);
            else if(d){media::volume(dialVolume(prefs::gain.load(),d));volumeHint();}
            else if(click)transport(toggleKey());
            else if(opts.shortcuts)transport(event==12?ESP_AVRC_PT_CMD_FORWARD:ESP_AVRC_PT_CMD_BACKWARD);
            break;
        case Grid:
            if(back)show(Home);
            else if(click){item=0;show(List);}
            else{int old=group;group=wrap(group+d,6);cell(old,false);cell(group,true);}
            break;
        case List:case History:{
            if(back){show(page==List?Grid:List);break;}
            if(click){
                if(page==List)choose();
                else{yes=false;show(Peer);}
                break;
            }
            int &at=page==List?item:peer,old=at;
            at=wrap(at+d,page==List?count():numPeers);
            if(at/5!=old/5)redraw=true;
            else{listRow(old);listRow(at);}
            break;
        }
        case Peer:
            if(back)show(History);
            else if(d){yes=!yes;redraw=true;}
            else if(yes)confirm("删除此设备的配对？",Peer);
            else if(speaker::connected&&!memcmp(peers[peer],reconnect::active,6))note("设备已经连接");
            else{reconnect::selectPeer(peers[peer]);note("正在连接设备");waitingPeer=true;}
            break;
        case Prompt:
            if(back||(click&&!yes)){if(cancelTo==Peer)yes=true;show(cancelTo);}
            else if(click)proceed();
            else{yes=!yes;redraw=true;}
            break;
        case Level:
            if(d){
                amount=group==4?std::max(5,std::min(100,amount+d*5)):dialVolume(amount,d);
                char num[16];snprintf(num,sizeof(num),"%d%%",amount);
                if(group!=4){box(180,144,120,32,p.bg);center(144,num,32,p.ink);meter(amount,202);}
            }else{
                if(click){
                    if(group==4)opts.brightness=amount;
                    else if(item)opts.limit=amount;
                    else media::volume(amount);
                    prefs::change();
                }
                show(List);
            }
            break;
        case Manual:
            if(back)show(List);
            else if(d){if(editingMinutes)minute=wrap(minute+d,60);else hour=wrap(hour+d,24);manualFields();}
            else if(!editingMinutes){editingMinutes=true;manualFields();}
            else{
                int ms=(hour*60+minute)*60000;
                if(pendingDate>=0)wallClock.setDateTime(pendingDate,ms,esp_timer_get_time()/1000);
                else wallClock.set(ms,esp_timer_get_time()/1000);
                note("已设置时间");
            }
            break;
        case Rename:{
            size_t len=strlen(edited);
            if(back)show(List);
            else if(d){cursor=wrap(cursor+d,sizeof(letters)+1);nameCursor();}
            else if(cursor==0){
                if(!len||!prefs::renameDevice(edited))note("名称未保存");
                else if(esp_bt_dev_set_device_name(edited)==ESP_OK)note("已更新蓝牙名称");
                else note("重启后生效");
            }else if(cursor==1){if(len)edited[len-1]=0;redraw=true;}
            else if(len<24&&(len||letters[cursor-2]!=' ')){
                edited[len]=letters[cursor-2];edited[len+1]=0;redraw=true;
            }
            break;
        }
        case Pair:if(back){reconnect::pairing=false;show(List);}break;
        case Album:
            if(back){gallery::close();note("已退出相册");}
            break;
        case Preparing:
            if(back){
                if(gallery::requested){gallery::close();note("已退出相册");}
                else{portal::close();show(List);}
            }
            break;
        case Hotspot:
            if(back){portal::close();show(List);}
            else if(click){web=!web;redraw=true;}
            break;
        case Result:if(!d)show(List);break;
        case Note:if(!d)show(cancelTo);break;
    }
}
static bool tick(int sec){
    seconds=sec;
    static bool linked=false;
    static int oldResult=-1;
    if(page==Preparing&&gallery::requested){
        if(gallery::joining){
            if(gallery::address()){
                if(gallery::open())show(Album);
                else{gallery::close();note("相册启动失败");}
            }else if(int32_t(millis()-gallery::deadline)>=0){gallery::close();note("无法连接家庭网络");}
        }else if(portal::settled()){
            if(!gallery::start()){gallery::close();note("无法连接家庭网络");}
        }else if(millis()-portal::started>=7000){gallery::close();note("设备忙，请稍后重试");}
    }else if(page==Preparing){
        if(portal::settled()){
            if(portal::open()){web=false;show(Hotspot);}
            else{portal::close();note("热点启动失败，请重试");}
        }else if(millis()-portal::started>=7000){
            portal::close();note("设备忙，请稍后重试");
        }
    }
    if(page==Hotspot){
        if(portal::submitted){
            auto next=portal::proposed;delay(150);
            portal::close();netClock::configure(next);show(Result);
        }else if(speaker::streaming||int32_t(millis()-portal::expires)>=0){
            portal::close();note("已关闭临时热点");
        }
    }
    if(page==Album&&(gallery::done||int32_t(millis()-portal::expires)>=0)){
        gallery::close();note("已退出相册");
    }
    if(ringScreen())return true;
    if(waitingPeer&&!reconnect::switching){
        note(speaker::connected&&!memcmp(peers[peer],reconnect::active,6)?"已连接设备":"未连上，请检查设备蓝牙");
    }
    if(page==Pair&&!reconnect::pairing)note(speaker::connected?"蓝牙已连接":"配对已结束");
    static bool busy=false;
    if(busy!=(reconnect::switching||reconnect::plan.active)){
        busy=!busy;
        if(page==List&&group==0&&item<5)listRow(1);
    }
    static char lastName[40]={};
    if(strcmp(lastName,reconnect::activeName)){
        strcpy(lastName,reconnect::activeName);
        if(page==List&&group==0&&item<5)redraw=true;
    }
    if(page==Result&&oldResult!=int(netClock::result)){
        oldResult=int(netClock::result);redraw=true;touched=millis();
    }
    if(linked!=speaker::connected){
        linked=speaker::connected;
        if(page==Home&&opts.notice){
            char info[64];
            snprintf(info,sizeof(info),"已连接 %s",reconnect::activeName);
            hint(linked?info:"蓝牙已断开");
        }
        else if(page==List&&group==0)redraw=true;
    }
    int remote=media::incoming.exchange(-1);
    if(remote>=0&&remote!=prefs::gain.load()){
        media::volume(remote,false);
        if(page==Home)volumeHint();
        if(page==List&&group==1)redraw=true;
    }
    int event;
    if(xQueueReceive(keys,&event,0)==pdTRUE&&!portal::restartPending){
        if(abs(event)==1&&(page==Grid||page==List||page==History||page==Manual||page==Rename||page==Level||page>=AlarmList)){
            // Batch fast rotation, but never cross a pending click.
            int next,turns=event;
            while(xQueuePeek(keys,&next,0)==pdTRUE&&next==event&&abs(turns)<40){
                xQueueReceive(keys,&next,0);turns+=next;
            }
            input(event,abs(turns));
        }else if(abs(event)==1&&page==Home){
            int next,delta=event;
            while(xQueuePeek(keys,&next,0)==pdTRUE&&abs(next)==1){
                xQueueReceive(keys,&next,0);delta+=next;
            }
            if(delta){
                bool asleep=opts.sleep&&millis()-touched>=60000;touched=millis();
                if(!asleep){media::volume(dialVolume(prefs::gain.load(),opts.reverse?-delta:delta));volumeHint();}
            }
        }else input(event);
    }
    uint32_t now=millis();
    if(page!=Home&&page!=Pair&&page!=Hotspot&&page!=Album&&page!=Preparing&&millis()-touched>=(page>=AlarmList?60000u:15000u)&&
       !(page==Result&&netClock::phase!=netClock::Phase::Idle))show(Home);
    backlight();prefs::save();
    if(page==Home){
        if(overlay&&millis()-shownAt>=hold){overlay=false;volumeOpen=false;redraw=true;}
        return overlay;
    }
    if(redraw)render();
    if(page==Pair||page==Hotspot||page==Album){
        uint32_t end=page==Pair?reconnect::deadline:portal::expires;
        uint32_t left=std::max(0,int32_t(end-now))/1000;
        if(lastTick!=left){
            if(page==Pair){
                for(int i=0;i<3;i++)tile(217+i*18,221,10,8,(left+i)%3==0?p.accent:p.edge,2);
            }
            lastTick=left;
            char time[16];snprintf(time,sizeof(time),"%02u:%02u",unsigned(left/60),unsigned(left%60));
            label(page==Pair?240:345,245,time,20,p.accent,p.bg,100,1);
        }
    }
    return true;
}
}
namespace controls {
static void musicPage(bool enter,bool dirty){
    static int last=-1;
    static unsigned previous=0,oldLength=0;
    static uint32_t pulsed=0;
    static int heights[7];
    if(opts.mode==musicMode::Album&&gallery::musicPage(enter,dirty,hhmm(seconds)))return;
    const bool simple=opts.mode==musicMode::Simple;
    const bool record=opts.mode==musicMode::Vinyl;
    if(enter){
        if(simple){
            box(0,0,480,320,p.bg);icon(208,60,1,4,p.focus);
            memset(heights,0,sizeof(heights));
        }
        else if(record){
            vinyl::start();
            vinyl::lastMs=millis();
        }else music::enter();
    }
    if(simple&&(dirty||enter)){
        box(0,135,480,106,p.bg);
        const char *caption=opts.lyrics?media::captions.primary():"";
        const char *artist=opts.lyrics?media::captions.secondary():"";
        center(146,caption,width(caption,28)>452?22:28,p.ink);
        center(199,artist,22,p.accent);
    }
    if(simple&&millis()-pulsed>=95){
        pulsed=millis();
        unsigned signal=speaker::peak.exchange(0);
        int strength=std::min(9,int(sqrtf(float(signal))*0.23f));
        for(int i=0;i<7;i++){
            int height=std::max(heights[i]-1,1+strength*(5+int((i*5+pulsed/100)%6))/10);
            for(int x:{92+i*13,380-i*13}){
                for(int k=std::min(heights[i],height);k<std::max(heights[i],height);++k)
                    box(x,114-k*5,8,3,k>=height?p.bg:k>6?p.focus:p.accent);
            }
            heights[i]=height;
        }
    }
    if(record){
        if(enter||dirty||music::pageDue())music::text(!enter&&!dirty,vinyl::paper,vinyl::ivory,vinyl::amber);
        uint32_t now=millis();
        if(now-vinyl::lastMs>=80)vinyl::update(now,speaker::peak.exchange(0),speaker::audible);
    }else if(!simple){
        if(!enter&&dirty)music::text();
        music::meters();
    }
    if(enter||seconds/60!=last/60||((last<0)!=(seconds<0))){
        last=seconds;
        if(simple)header("正在播放",hhmm(seconds));
        else if(record){
            tile(12,10,opts.twelve?104:82,28,vinyl::paper,4);
            label(opts.twelve?64:53,13,hhmm(seconds),22,vinyl::ivory,vinyl::paper,96,1);
        }else{
            box(8,8,112,28,music::bg);
            label(16,10,hhmm(seconds),22,0xffff,music::bg,104);
        }
    }
    unsigned length=media::duration,pos=media::position;
    if(enter||previous!=pos||oldLength!=length){
        previous=pos;oldLength=length;
        if(record){
            constexpr Palette bronze={vinyl::paper,0x1903,0x4227,vinyl::ivory,0xc591,vinyl::amber,vinyl::ivory,0};
            progressBar(306,pos,length,bronze.bg,bronze.ink,0,0,bronze);
        }else progressBar(simple?270:306,pos,length,simple?p.bg:music::bg,simple?p.ink:0xffff);
    }
}
}
