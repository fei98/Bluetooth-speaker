#ifdef NDEBUG
#undef NDEBUG
#endif
#include <assert.h>
#include <stdio.h>
#include "../src/clock_protocol.h"
#include "../src/link_policy.h"
int main(){
    using namespace protocol;
    Clock clock;
    assert(clock.seconds(300)==-1);
    assert(parseTime("T86399999",9)==day-1);
    assert(parseTime("T00000000",9)==0);
    assert(parseTime("T86400000",9)==-1);
    assert(parseTime("T00000f00",9)==-1);
    assert(parseTime("T00000",6)==-1);
    assert(parseTime("T00000000x",10)==-1);
    clock.set(day-2,1234);
    assert(clock.seconds(1235)==86399 && clock.seconds(1236)==0);
    assert(clock.seconds(1236+365LL*day)==0);
    assert(clock.dayNumber(1234)==-1);
    int64_t utc8=parseEpoch("U1704038400000",14);
    assert(utc8==19723LL*day);
    assert(parseEpoch("U1704038399999",14)==utc8-1);
    assert(parseEpoch("U1704038A00000",14)==-1&&parseEpoch("U0000000000000",14)==-1);
    clock.setDateTime(19722,day-1,1337);
    assert(clock.dayNumber(1337)==19722&&clock.dayNumber(1338)==19723&&clock.seconds(1338)==0);
    clock.set(5000,1339);
    assert(clock.dayNumber(1339)==19723&&clock.seconds(1339)==5);
    Network net={};
    for(const char *s="W54657374,3132333435363738";s; s=nullptr){
        assert(parseNetwork(s,strlen(s),net));
        assert(!strcmp(net.ssid,"Test")&&!strcmp(net.password,"12345678"));
    }
    assert(parseNetwork("W41,",4,net));
    assert(!parseNetwork("W00,",4,net));
    assert(!parseNetwork("W01,01",6,net));
    assert(!parseNetwork("Wzz,",4,net));
    assert(!parseNetwork("W4,",3,net));
    char maxline[193];
    memset(maxline,'4',sizeof(maxline));
    maxline[0]='W';maxline[65]=',';
    assert(parseNetwork(maxline,192,net));
    assert(!parseNetwork(maxline,193,net));
    ReconnectPlan plan;
    assert(!plan.take(10));
    plan.arm(0xfffffff0u);
    assert(!plan.take(10) && plan.take(1800));
    plan.disconnected(2000,false,false);
    assert(!plan.take(2200)&&plan.take(12000));
    assert(plan.take(32000)&&plan.take(66000)&&!plan.take(100000));
    plan.linked();
    plan.disconnected(0,true,false);
    assert(!plan.take(5000));
    plan.disconnected(4000,true,true);
    assert(plan.take(6000));
    plan.linked();
    assert(!plan.take(80000));
    puts("PASS: clock arithmetic, protocol bounds, retries, disconnect policy and rollover");
}
