#pragma once
// Included inside controls so the normal navigation, palette and font are shared.
static const char *const weekdays[]={"周一","周二","周三","周四","周五","周六","周日"};
static int oldMask=0,pendingDate=-1;
static int selectedAlarm=0,field=0,dayField=0,repeatIndex=0;
static bool changing=false;
static alarms::Rule draft;
static alarms::Date editingDate;
static int calendarDay=-1,calendarMinute=-1;
static const uint8_t masks[]={0,127,31,96};
static int repeatOf(int mask){
    for(int i=0;i<4;i++)if(mask==masks[i])return i;
    return 4;
}
static const char *repeatName(int mask){
    static const char *const captions[]={"单次","每天","周一至周五","周末","自选星期"};
    return captions[repeatOf(mask)];
}
static int today(){
    return wallClock.dayNumber(esp_timer_get_time()/1000);
}
static bool validDate(){return alarms::valid(today());}
static bool calendarChanged(){
    // Normal minute changes only update the digits. Dismissal redraws the next alarm.
    int minuteNow=seconds<0?-1:seconds/60;
    bool refresh=today()!=calendarDay||minuteNow<calendarMinute||
                 minuteNow>calendarMinute+1||(calendarMinute<0&&minuteNow>=0);
    calendarMinute=minuteNow;
    return refresh;
}
static void calendarBar(){
    using namespace alarms;
    calendarDay=today();calendarMinute=seconds<0?-1:seconds/60;
    orbit::hasCalendar=seconds>=0;
    if(seconds<0)return;
    char text[72];
    int nearest=8*1440,next=-1;
    if(valid(calendarDay)){
        Date d=date(calendarDay);
        snprintf(text,sizeof(text),"%04d-%02d-%02d  %s",d.year,d.month,d.day,weekdays[weekday(calendarDay)]);
        for(int i=0;i<alarms::count;i++){
            const auto &r=schedule.rules[i];
            if(!r.enabled)continue;
            for(int j=0;j<=7;j++){
                int when=r.hour*60+r.minute;
                int diff=j*1440+when-calendarMinute;
                if(diff<=0||(!j&&r.firedDay==calendarDay))continue;
                if(r.mask&&!(r.mask&(1<<weekday(calendarDay+j))))continue;
                if(diff<nearest){nearest=diff;next=when;}
                break;
            }
        }
    }else strcpy(text,"请设置日期");
    Color bg=0x08c7;
    bool mark=schedule.pending||next>=0;
    int x=mark?174:240;
    tile(x-94,2,188,26,bg,4);
    label(x,4,text,22,0xafff,bg,184,1);
    if(mark){
        if(schedule.pending)strcpy(text,"贪睡中");
        else snprintf(text,sizeof(text),"%02d:%02d",next/60,next%60);
        tile(278,2,116,26,bg,4);icon(291,7,3,1,0xff0b);
        label(345,4,text,22,0xff0b,bg,80,1);
    }
    // The font decompressor aliases the orbit tile list. Restore empty heads.
    memset(orbit::heads,0,sizeof(orbit::heads));
}
static void alarmRow(int i){
    const auto &r=alarms::schedule.rules[i];
    char left[40],right[48];
    snprintf(left,sizeof(left),"%d   %02d:%02d",i+1,r.hour,r.minute);
    snprintf(right,sizeof(right),"%s",(alarms::schedule.pending&(1<<i))?"贪睡中":r.enabled?repeatName(r.mask):"已关闭");
    row(i,left,right,i==selectedAlarm);
}
static void editorRow(int i){
    const char *names[]={"小时","分钟","重复","铃声音量","保存"};
    char val[36];
    if(i<2)snprintf(val,sizeof(val),"%02d",i?draft.minute:draft.hour);
    if(i==2)strcpy(val,repeatIndex==4?"自选星期":repeatName(masks[repeatIndex]));
    if(i==3)snprintf(val,sizeof(val),"%d%%",draft.volume);
    if(i==4)strcpy(val,draft.enabled?"开启闹钟":"关闭闹钟");
    char detail[48];
    snprintf(detail,sizeof(detail),changing&&i==field?"< %s >":"%s",val);
    row(i,names[i],detail,i==field);
}
static void dateFields(){
    char s[48];
    auto &d=editingDate;
    snprintf(s,sizeof(s),"%04d - %02d - %02d",d.year,d.month,d.day);
    center(91,s,32,p.ink);
    center(144,weekdays[alarms::weekday(alarms::serial(d))],24,p.accent);
    center(203,field==0?"选择年份":field==1?"选择月份":"选择日期",22,p.focus);
}
static void dayRows(){
    for(int i=0;i<8;i++){
        int x=19+(i%4)*113,y=80+(i/4)*84;
        bool enabled=i==7||(draft.mask&(1<<i));
        tile(x,y,102,66,i==dayField?p.focus:p.edge);
        tile(x+3,y+3,96,60,enabled?p.tile:p.bg);
        label(x+51,y+21,i==7?"完成":weekdays[i],24,enabled?p.accent:p.muted,enabled?p.tile:p.bg,90,1);
        if(i!=7&&enabled)box(x+32,y+51,38,4,p.accent);
    }
    footer(draft.mask?"单击切换     选完成后保存":"请至少选择一天");
}
static void drawSchedule(){
    if(page==AlarmList){
        header("我的闹钟",validDate()?"5 组":"日期未设");
        for(int i=0;i<alarms::count;++i)alarmRow(i);
        footer("旋转选择     单击编辑     长按返回");
    }else if(page==AlarmEdit){
        char s[24];snprintf(s,sizeof(s),"闹钟 %d",selectedAlarm+1);
        header(s,"24 H");
        for(int i=0;i<5;i++)editorRow(i);
        footer(changing?"旋转调节     单击确认     长按取消":"单击修改     选择保存     长按取消");
    }else if(page==AlarmDays){header("自选星期","");dayRows();}
    else{header("设置日期","");dateFields();footer("旋转调节     单击下一项     长按取消");}
}
static void scheduleInput(int d,bool back){
    using namespace alarms;
    if(back){
        if(page==AlarmDays){draft.mask=oldMask;repeatIndex=repeatOf(oldMask);show(AlarmEdit);}
        else show(page==AlarmEdit?AlarmList:List);
        return;
    }
    if(page==SetDate){
        auto &v=editingDate;
        if(d){
            if(!field)v.year=2000+wrap(v.year-2000+d,100);
            if(field==1)v.month=1+wrap(v.month-1+d,12);
            if(field==2)v.day=1+wrap(v.day-1+d,length(v.year,v.month));
            v.day=std::min(v.day,length(v.year,v.month));
            dateFields();
        }else if(++field<3)dateFields();
        else{
            int64_t ms=esp_timer_get_time()/1000;
            if(wallClock.offset<0){
                pendingDate=serial(v);hour=minute=0;editingMinutes=false;show(Manual);
            }else{
                wallClock.setDateTime(serial(v),(wallClock.offset+ms)%protocol::day,ms);
                note("日期已设置");
            }
        }
    }else if(page==AlarmList){
        if(d){
            int old=selectedAlarm;selectedAlarm=wrap(old+d,alarms::count);
            alarmRow(old);alarmRow(selectedAlarm);
        }else{
            draft=schedule.rules[selectedAlarm];repeatIndex=repeatOf(draft.mask);
            field=0;changing=false;show(AlarmEdit);
        }
    }else if(page==AlarmDays){
        if(d)dayField=wrap(dayField+d,8);
        else if(dayField<7)draft.mask^=1<<dayField;
        else if(draft.mask){repeatIndex=repeatOf(draft.mask);show(AlarmEdit);return;}
        dayRows();
    }else if(changing){
        if(d){
            if(field==0)draft.hour=wrap(draft.hour+d,24);
            if(field==1)draft.minute=wrap(draft.minute+d,60);
            if(field==2)repeatIndex=wrap(repeatIndex+d,5);
            if(field==3)draft.volume=std::max(5,std::min(100,draft.volume+d*5));
            if(field==4)draft.enabled=wrap(draft.enabled+d,2);
        }else{
            changing=false;
            if(field==2){
                if(repeatIndex==4){oldMask=draft.mask;dayField=0;show(AlarmDays);return;}
                draft.mask=masks[repeatIndex];
            }
            if(field==4){
                auto old=schedule.rules[selectedAlarm];
                if(old.hour!=draft.hour||old.minute!=draft.minute||!old.enabled)draft.firedDay=0;
                schedule.rules[selectedAlarm]=draft;
                if(!save()){
                    schedule.rules[selectedAlarm]=old;
                    note("保存失败，请重试",AlarmList);return;
                }
                schedule.cancel(selectedAlarm);
                note(!draft.enabled?"闹钟已关闭":!validDate()?"请设置日期和时间":"闹钟已开启",AlarmList);
                return;
            }
            footer("单击修改     选择保存     长按取消");
        }
        editorRow(field);
    }else if(d){
        int old=field;field=wrap(field+d,5);editorRow(old);editorRow(field);
    }else{
        changing=true;editorRow(field);
        footer(field==4?"旋转开关     单击保存     长按取消":"旋转调节     单击确认     长按取消");
    }
}
static bool ringScreen(){
    using namespace alarms;
    static bool shown=false;
    static int displayed=-1;
    if(schedule.active<0){
        if(shown){shown=false;redraw=true;inMenu=page!=Home;touched=millis();}
        return false;
    }
    int event;
    if(!shown){
        shown=true;displayed=-1;overlay=volumeOpen=false;inMenu=true;
        while(xQueueReceive(keys,&event,0)==pdTRUE){}
        digitalWrite(panel::BL,HIGH);
        panel::brightness.set(opts.brightness);
        char title[28];snprintf(title,sizeof(title),"闹钟 %d",schedule.active+1);
        box(0,0,480,320,p.bg);header("闹钟响铃",title);
        icon(208,69,3,4,p.focus);
        center(222,"单击贪睡 5 分钟",24,p.accent);
        footer("长按 2 秒停止");
    }
    touched=millis();
    if(displayed!=seconds/60){
        displayed=seconds/60;
        box(50,152,380,38,p.bg);
        center(154,hhmm(seconds),32,p.ink);
    }
    if(xQueueReceive(keys,&event,0)==pdTRUE&&(event==11||event==20)){
        dismiss(event==11);
    }
    return true;
}
