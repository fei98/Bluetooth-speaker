#ifdef NDEBUG
#undef NDEBUG
#endif

#include "../src/alarms.h"

#include <cassert>
#include <cstdint>
#include <cstdio>
#include <initializer_list>

using namespace alarms;

constexpr uint32_t kSnoozeMs = 300000u;
constexpr int at(int h, int m, int s = 0) { return h * 3600 + m * 60 + s; }
bool sameDate(Date a, Date b) { return a.year == b.year && a.month == b.month && a.day == b.day; }
void setRule(Rule& r, uint8_t h, uint8_t m, uint8_t mask, uint8_t enabled, uint8_t volume) {
    r.hour = h; r.minute = m; r.mask = mask; r.enabled = enabled; r.volume = volume;
}
Scheduler newScheduler() {
    Scheduler s;
    assert(s.active == -1);
    for (int i = 0; i < 5; ++i) setRule(s.rules[i], 0, 0, 0, 0, 0);
    return s;
}

void testCalendar() {
    assert(serial(Date{2000, 1, 1}) == 10957);
    assert(serial(Date{2000, 2, 28}) + 1 == serial(Date{2000, 2, 29}));
    assert(serial(Date{2000, 2, 29}) + 1 == serial(Date{2000, 3, 1}));
    assert(serial(Date{2004, 2, 29}) >= 0);
    const Date bad[] = {{1999, 12, 31}, {2001, 2, 29}, {2100, 1, 1}, {2000, 0, 1},
                        {2000, 13, 1}, {2000, 1, 0}, {2000, 4, 31}};
    for (const Date& d : bad) assert(serial(d) == -1);
    assert(sameDate(date(10957), Date{2000, 1, 1}));
    assert(sameDate(date(serial(Date{2000, 2, 29})), Date{2000, 2, 29}));
    assert(sameDate(date(47481), Date{2099, 12, 31}));
    assert(weekday(serial(Date{2000, 1, 1})) == 5 && weekday(serial(Date{2000, 1, 2})) == 6);
    assert(weekday(serial(Date{2000, 1, 3})) == 0 && weekday(serial(Date{2000, 2, 29})) == 1);
    assert(weekday(serial(Date{2000, 3, 1})) == 2 && weekday(serial(Date{2024, 1, 1})) == 0);
}
void testRepeatMasks() {
    const int mon = serial(Date{2024, 1, 1});
    Scheduler weekdays = newScheduler();
    setRule(weekdays.rules[1], 6, 45, 31, 1, 35);
    uint32_t ms = 1000u;
    for (int offset = 0; offset < 5; ++offset, ms += 86400000u) {
        assert(weekdays.tick(mon + offset, at(6, 45), ms) && weekdays.active == 1);
        weekdays.stop(ms, false);
    }
    assert(!weekdays.tick(mon + 5, at(6, 45), ms));
    assert(!weekdays.tick(mon + 6, at(6, 45), ms + 86400000u));
    assert(weekdays.tick(mon + 7, at(6, 45), ms + 172800000u) && weekdays.active == 1);
    Scheduler weekend = newScheduler();
    setRule(weekend.rules[4], 8, 0, 96, 1, 25);
    assert(!weekend.tick(mon + 4, at(8, 0), 5000u));
    assert(weekend.tick(mon + 5, at(8, 0), 6000u) && weekend.active == 4);
    weekend.stop(6000u, false);
    assert(weekend.tick(mon + 6, at(8, 0), 7000u) && weekend.active == 4);
    weekend.stop(7000u, false);
    assert(!weekend.tick(mon + 7, at(8, 0), 8000u));
    Scheduler daily = newScheduler();
    setRule(daily.rules[3], 7, 0, 127, 1, 40);
    assert(daily.tick(mon, at(7, 0), 9000u) && daily.active == 3);
    daily.stop(9000u, false);
    assert(!daily.tick(mon, at(7, 1), 10000u));
    assert(!daily.tick(mon, at(7, 0), 11000u));
    assert(daily.tick(mon + 1, at(7, 0), 12000u) && daily.active == 3);
    daily.stop(12000u, false);
}
void testInvalidAndOneShot() {
    const int day = serial(Date{2024, 1, 1});
    Scheduler s = newScheduler();
    setRule(s.rules[2], 0, 0, 0, 1, 30);
    assert(!s.tick(-1, 0, 10u) && !s.tick(10956, 0, 20u) && !s.tick(47482, 0, 30u));
    assert(!s.tick(day, -1, 40u) && !s.tick(day, 86400, 50u));
    assert(s.active == -1 && s.rules[2].enabled == 1);
    assert(s.tick(day, 0, 100u) && s.active == 2 && s.rules[2].enabled == 0);
    s.stop(200u, false);
    assert(s.active == -1 && !s.tick(day, 0, 300u) && !s.tick(day + 1, 0, 400u));
}
void testSnoozeWrap() {
    const int day = serial(Date{2024, 1, 1});
    Scheduler s = newScheduler();
    setRule(s.rules[2], 6, 15, 0, 1, 5);
    const uint32_t ringMs = 0xFFFF0000u;
    assert(s.tick(day, at(6, 15), ringMs) && s.active == 2 && s.rules[2].enabled == 0);
    s.stop(ringMs, true); assert(s.active == -1);
    assert(!s.tick(day, at(6, 15, 1), ringMs + 1000u));
    assert(!s.tick(day, at(6, 19, 59), ringMs + kSnoozeMs - 1u));
    assert(s.tick(day, at(6, 20), ringMs + kSnoozeMs) && s.active == 2);
    s.stop(ringMs + kSnoozeMs, false);
    assert(s.rules[2].enabled == 0 && s.active == -1);
    assert(!s.tick(day, at(6, 20, 1), ringMs + kSnoozeMs + 1000u));
    assert(!s.tick(day + 1, at(6, 15), ringMs + kSnoozeMs + 2000u));
}
int main() {
    testCalendar(); testRepeatMasks(); testInvalidAndOneShot(); testSnoozeWrap();
    for(int i=10957;i<=47481;i++)assert(serial(date(i))==i);
    Scheduler custom;
    setRule(custom.rules[2],8,30,1<<2,1,35);
    int monday=serial({2026,12,21});
    assert(!custom.tick(monday,30600,123));
    assert(custom.tick(monday+2,30601,456));
    assert(!custom.tick(monday+2,30721,120456)&&custom.active==-1);
    for(unsigned rate:{32000u,44100u,48000u}){
        Beeper tone;int16_t pcm[512];int peak=0;
        for(int block=0;block<50;++block){
            tone.fill(pcm,256,rate,100);
            for(int i=0;i<512;i+=2){
                assert(pcm[i]==pcm[i+1]&&pcm[i]<=5120&&pcm[i]>=-5120);
                if(pcm[i]>peak)peak=pcm[i];
            }
        }
        assert(peak>100);
        tone.sample=rate*15;
        tone.fill(pcm,256,rate,100);
        assert(pcm[0]==0&&pcm[300]!=0);
    }
    std::puts("alarm_check: all checks passed");
    return 0;
}
