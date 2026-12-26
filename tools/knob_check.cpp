#include "../src/knob_logic.h"

#include <assert.h>
#include <stdint.h>
#include <stdio.h>

static int g_checks = 0;
static int g_failures = 0;

static void expect_eq(const char *name, int actual, int expected) {
    ++g_checks;
    if (actual != expected) {
        ++g_failures;
        printf("FAIL %s: expected %d, got %d\n", name, expected, actual);
    }
    assert(actual == expected);
}

static void expect_u32(const char *name, uint32_t actual, uint32_t expected) {
    ++g_checks;
    if (actual != expected) {
        ++g_failures;
        printf("FAIL %s: expected %u, got %u\n", name,
               (unsigned)expected, (unsigned)actual);
    }
    assert(actual == expected);
}

struct Observed {
    int count;
    int events[64];
    uint32_t times[64];

    Observed() : count(0) {}
};

static int tick(KnobLogic &knob, uint32_t &t, int ab, bool down, bool menu,
                Observed &out) {
    uint32_t now = t;
    int event = knob.poll(now, ab, down, menu);
    if (event != 0) {
        if (out.count < 64) {
            out.events[out.count] = event;
            out.times[out.count] = now;
        }
        ++out.count;
    }
    t = now + 1u;
    return event;
}

static int tick(KnobLogic &knob, uint32_t &t, int ab) {
    Observed ignored;
    return tick(knob, t, ab, false, false, ignored);
}

static void feed(KnobLogic &knob, uint32_t &t, int ab, bool down, bool menu,
                 uint32_t samples, Observed &out) {
    for (uint32_t i = 0; i < samples; ++i) {
        tick(knob, t, ab, down, menu, out);
    }
}

static void test_rotation_forward_and_reverse(void) {
    const int forward[4] = {3, 1, 0, 2};
    const int reverse[4] = {3, 2, 0, 1};

    for (int start = 0; start < 4; ++start) {
        KnobLogic knob;
        uint32_t t = 0;
        Observed out;
        tick(knob, t, forward[start], false, false, out);
        for (int edge = 1; edge <= 4; ++edge) {
            int event = tick(knob, t, forward[(start + edge) & 3],
                             false, false, out);
            expect_eq("forward edge event", event, edge == 4 ? 1 : 0);
        }
        expect_eq("forward emits once", out.count, 1);
        expect_eq("forward event value", out.events[0], 1);
        expect_u32("forward event time", out.times[0], 4u);
        expect_eq("forward rest event", tick(knob, t, forward[start]), 0);
    }

    for (int start = 0; start < 4; ++start) {
        KnobLogic knob;
        uint32_t t = 0;
        Observed out;
        tick(knob, t, reverse[start], false, false, out);
        for (int edge = 1; edge <= 4; ++edge) {
            int event = tick(knob, t, reverse[(start + edge) & 3],
                             false, false, out);
            expect_eq("reverse edge event", event, edge == 4 ? -1 : 0);
        }
        expect_eq("reverse emits once", out.count, 1);
        expect_eq("reverse event value", out.events[0], -1);
        expect_u32("reverse event time", out.times[0], 4u);
        expect_eq("reverse rest event", tick(knob, t, reverse[start]), 0);
    }
}

static void test_rotation_first_sync_and_partial_cancel(void) {
    for (int code = 0; code < 4; ++code) {
        KnobLogic knob;
        uint32_t t = 0;
        Observed out;
        tick(knob, t, code, false, false, out);
        feed(knob, t, code, false, false, 10u, out);
        expect_eq("first sync stays silent", out.count, 0);
    }

    KnobLogic knob;
    uint32_t t = 0;
    Observed out;
    tick(knob, t, 3, false, false, out);  // sync
    tick(knob, t, 1, false, false, out);  // +1 quarter
    tick(knob, t, 0, false, false, out);  // +2 quarters
    tick(knob, t, 1, false, false, out);  // -1 back to +1
    tick(knob, t, 3, false, false, out);  // back to zero quarters
    expect_eq("partial turn cancels silently", out.count, 0);

    tick(knob, t, 2, false, false, out);  // reverse edge 1
    tick(knob, t, 0, false, false, out);  // reverse edge 2
    tick(knob, t, 1, false, false, out);  // reverse edge 3
    expect_eq("partial reverse not yet emitted", out.count, 0);
    expect_eq("reverse completes after cancel", tick(knob, t, 3, false, false, out), -1);
    expect_eq("reverse completes once", out.count, 1);
}

static void test_rotation_jumps_are_discarded(void) {
    KnobLogic knob;
    uint32_t t = 0;
    Observed out;
    tick(knob, t, 3, false, false, out);  // sync at 3
    expect_eq("two-bit jump ignored", tick(knob, t, 0), 0);
    expect_eq("jump hold ignored", tick(knob, t, 0), 0);

    // A fresh full forward cycle starting at the post-jump code returns one.
    tick(knob, t, 2, false, false, out);
    tick(knob, t, 3, false, false, out);
    tick(knob, t, 1, false, false, out);
    expect_eq("jump left no partial credit", out.count, 0);
    expect_eq("post-jump forward cycle", tick(knob, t, 0, false, false, out), 1);
    expect_eq("post-jump event count", out.count, 1);

    // A jump in the middle of a turn drops the partial count as well.
    KnobLogic partial;
    uint32_t tp = 0;
    Observed op;
    tick(partial, tp, 3, false, false, op);  // sync
    tick(partial, tp, 1, false, false, op);  // +1
    expect_eq("partial then jump", tick(partial, tp, 2), 0);
    tick(partial, tp, 3, false, false, op);
    tick(partial, tp, 1, false, false, op);
    tick(partial, tp, 0, false, false, op);
    expect_eq("partial was dropped by jump", op.count, 0);
    expect_eq("fresh cycle after mid-turn jump", tick(partial, tp, 2, false, false, op), 1);
    expect_eq("fresh cycle emitted once", op.count, 1);

    // Reverse direction after a jump also needs a full fresh cycle.
    KnobLogic rev;
    uint32_t tr = 0;
    Observed orv;
    tick(rev, tr, 3, false, false, orv);  // sync
    expect_eq("reverse jump ignored", tick(rev, tr, 0), 0);
    tick(rev, tr, 1, false, false, orv);
    tick(rev, tr, 3, false, false, orv);
    tick(rev, tr, 2, false, false, orv);
    expect_eq("reverse post-jump not early", orv.count, 0);
    expect_eq("reverse post-jump cycle", tick(rev, tr, 0, false, false, orv), -1);
    expect_eq("reverse post-jump once", orv.count, 1);
}

static void test_debounce_and_single_click(void) {
    // A 19 ms low pulse is bounce and must not produce a click.
    KnobLogic bounce;
    uint32_t tb = 0;
    Observed ob;
    tick(bounce, tb, 3, false, false, ob);
    feed(bounce, tb, 3, true, false, 19u, ob);
    feed(bounce, tb, 3, false, false, 500u, ob);
    expect_eq("short bounce ignored", ob.count, 0);

    // A pulse of exactly 20 ms is accepted; its click expires 300 ms after
    // the raw release sample.
    KnobLogic minimum;
    uint32_t tm = 0;
    Observed om;
    tick(minimum, tm, 3, false, false, om);  // t = 0
    feed(minimum, tm, 3, true, false, 20u, om);  // t = 1..20
    expect_eq("minimum press still silent", om.count, 0);
    tick(minimum, tm, 3, false, false, om);  // raw release at t = 21
    feed(minimum, tm, 3, false, false, 299u, om);  // t = 22..320
    expect_eq("minimum press not early", om.count, 0);
    expect_u32("minimum press reaches timeout time", tm, 321u);
    expect_eq("minimum press accepted", tick(minimum, tm, 3, false, false, om), 11);
    expect_eq("minimum press one event", om.count, 1);
    expect_u32("minimum press event time", om.times[0], 321u);

    // Normal short click: 30 ms press, wait 300 ms after raw release.
    KnobLogic knob;
    uint32_t t = 0;
    Observed out;
    tick(knob, t, 3, false, false, out);  // t = 0
    feed(knob, t, 3, true, false, 30u, out);  // t = 1..30
    feed(knob, t, 3, false, false, 300u, out);  // t = 31..330
    expect_eq("single click waits", out.count, 0);
    expect_u32("single click next sample", t, 331u);
    expect_eq("single click emits", tick(knob, t, 3, false, false, out), 11);
    expect_eq("single click count", out.count, 1);
    expect_eq("single click value", out.events[0], 11);
    expect_u32("single click time", out.times[0], 331u);
    expect_eq("single click no repeat", tick(knob, t, 3, false, false, out), 0);
    expect_eq("single click stays single", out.count, 1);
}

static void test_menu_immediate_click(void) {
    KnobLogic knob;
    uint32_t t = 0;
    Observed out;
    tick(knob, t, 3, false, false, out);  // t = 0
    feed(knob, t, 3, true, false, 30u, out);  // t = 1..30
    feed(knob, t, 3, false, false, 20u, out);  // t = 31..50
    expect_eq("menu waits for release debounce", out.count, 0);
    expect_eq("menu release immediate",
              tick(knob, t, 3, false, true, out), 11);  // t = 51
    expect_eq("menu event count", out.count, 1);
    expect_eq("menu event value", out.events[0], 11);
    expect_u32("menu event time", out.times[0], 51u);
    feed(knob, t, 3, false, true, 400u, out);
    expect_eq("menu emits once per click", out.count, 1);
}

static void test_multi_click_merge(void) {
    // Three clicks within the merge window emit 13 on the third release.
    KnobLogic triple;
    uint32_t t3 = 0;
    Observed o3;
    tick(triple, t3, 3, false, false, o3);  // t = 0
    feed(triple, t3, 3, true, false, 30u, o3);  // t = 1..30
    feed(triple, t3, 3, false, false, 50u, o3);  // t = 31..80
    feed(triple, t3, 3, true, false, 30u, o3);  // t = 81..110
    feed(triple, t3, 3, false, false, 50u, o3);  // t = 111..160
    feed(triple, t3, 3, true, false, 30u, o3);  // t = 161..190
    feed(triple, t3, 3, false, false, 20u, o3);  // t = 191..210
    expect_eq("triple not early", o3.count, 0);
    expect_eq("triple release emits", tick(triple, t3, 3, false, false, o3), 13);
    expect_eq("triple event count", o3.count, 1);
    expect_eq("triple event value", o3.events[0], 13);
    expect_u32("triple event time", o3.times[0], 211u);
    feed(triple, t3, 3, false, false, 400u, o3);
    expect_eq("triple does not also timeout", o3.count, 1);

    // A second press beginning just before the first click expires merges with
    // it instead of letting the pending single click time out while held.
    KnobLogic twice;
    uint32_t t2 = 0;
    Observed o2;
    tick(twice, t2, 3, false, false, o2);  // t = 0
    feed(twice, t2, 3, true, false, 30u, o2);  // t = 1..30
    feed(twice, t2, 3, false, false, 294u, o2);  // t = 31..324
    expect_eq("double no early timeout", o2.count, 0);
    feed(twice, t2, 3, true, false, 30u, o2);  // t = 325..354
    expect_eq("double press suppresses timeout", o2.count, 0);
    feed(twice, t2, 3, false, false, 300u, o2);  // t = 355..654
    expect_eq("double waits after second release", o2.count, 0);
    expect_u32("double next sample", t2, 655u);
    expect_eq("double emits", tick(twice, t2, 3, false, false, o2), 12);
    expect_eq("double event count", o2.count, 1);
    expect_eq("double event value", o2.events[0], 12);
    expect_u32("double event time", o2.times[0], 655u);
    expect_eq("double no more", tick(twice, t2, 3, false, false, o2), 0);
}

static void test_long_press(void) {
    // Hold for 2 s: emit 20 once at the 2 s boundary of the raw press.
    KnobLogic knob;
    uint32_t t = 0;
    Observed out;
    tick(knob, t, 3, false, false, out);  // t = 0
    feed(knob, t, 3, true, false, 2000u, out);  // t = 1..2000
    expect_eq("long press not early", out.count, 0);
    expect_u32("long press next sample", t, 2001u);
    expect_eq("long press emits", tick(knob, t, 3, true, false, out), 20);
    expect_eq("long press count", out.count, 1);
    expect_eq("long press value", out.events[0], 20);
    expect_u32("long press time", out.times[0], 2001u);
    feed(knob, t, 3, true, false, 1000u, out);  // t = 2002..3001
    expect_eq("long press does not repeat", out.count, 1);
    tick(knob, t, 3, false, false, out);  // raw release at t = 3002
    feed(knob, t, 3, false, false, 400u, out);  // t = 3003..3402
    expect_eq("long press release is not a click", out.count, 1);

    // Release just before 2 s: this is a short click, not a long press.
    KnobLogic early;
    uint32_t te = 0;
    Observed oe;
    tick(early, te, 3, false, false, oe);  // t = 0
    feed(early, te, 3, true, false, 1999u, oe);  // t = 1..1999
    expect_eq("near-long still silent", oe.count, 0);
    tick(early, te, 3, false, false, oe);  // raw release at t = 2000
    feed(early, te, 3, false, false, 299u, oe);  // t = 2001..2299
    expect_eq("near-long waits for click timeout", oe.count, 0);
    expect_u32("near-long next sample", te, 2300u);
    expect_eq("near-long becomes click", tick(early, te, 3, false, false, oe), 11);
    expect_eq("near-long only one event", oe.count, 1);
    expect_eq("near-long event value", oe.events[0], 11);
    expect_u32("near-long event time", oe.times[0], 2300u);

    // A new long press discards a pending earlier click.
    KnobLogic pending;
    uint32_t tp = 0;
    Observed op;
    tick(pending, tp, 3, false, false, op);  // t = 0
    feed(pending, tp, 3, true, false, 30u, op);  // t = 1..30
    feed(pending, tp, 3, false, false, 49u, op);  // t = 31..79
    expect_eq("pending click before long silent", op.count, 0);
    feed(pending, tp, 3, true, false, 2000u, op);  // t = 80..2079
    expect_eq("pending click held until long", op.count, 0);
    expect_eq("long replaces pending click",
              tick(pending, tp, 3, true, false, op), 20);  // t = 2080
    feed(pending, tp, 3, true, false, 20u, op);  // t = 2081..2100
    tick(pending, tp, 3, false, false, op);  // raw release t = 2101
    feed(pending, tp, 3, false, false, 400u, op);  // t = 2102..2501
    expect_eq("pending click was discarded", op.count, 1);
    expect_eq("pending long event value", op.events[0], 20);
}

static void test_rotation_suppressed_while_held(void) {
    KnobLogic knob;
    uint32_t t = 0;
    Observed out;
    tick(knob, t, 3, false, false, out);  // sync at t = 0

    // Press at t = 1 and rotate a full forward cycle while held.
    tick(knob, t, 1, true, false, out);  // t = 1
    tick(knob, t, 0, true, false, out);  // t = 2
    tick(knob, t, 2, true, false, out);  // t = 3
    tick(knob, t, 3, true, false, out);  // t = 4
    feed(knob, t, 3, true, false, 36u, out);  // t = 5..40
    expect_eq("held rotation emits nothing", out.count, 0);

    // Release at t = 41. Only the click timeout may appear.
    tick(knob, t, 3, false, false, out);  // raw release t = 41
    feed(knob, t, 3, false, false, 300u, out);  // t = 42..341
    expect_eq("release yields only click so far", out.count, 1);
    expect_eq("suppressed rotation leaves click", out.events[0], 11);
    expect_u32("suppressed rotation click time", out.times[0], 341u);

    // Rotation works normally again after release.
    tick(knob, t, 1, false, false, out);  // t = 342
    tick(knob, t, 0, false, false, out);  // t = 343
    tick(knob, t, 2, false, false, out);  // t = 344
    expect_eq("resumed rotation completes", tick(knob, t, 3, false, false, out), 1);
    expect_eq("resumed rotation count", out.count, 2);
    expect_eq("resumed rotation value", out.events[1], 1);
    expect_u32("resumed rotation time", out.times[1], 345u);
    feed(knob, t, 3, false, false, 50u, out);
    expect_eq("suppression test total events", out.count, 2);
}

static void test_uint32_wraparound(void) {
    // Rotation across the 32-bit boundary.
    KnobLogic rot;
    uint32_t tr = 0xFFFFFFFEu;
    Observed orot;
    tick(rot, tr, 3, false, false, orot);  // 0xFFFFFFFE, sync
    expect_eq("wrap rotation edge 1", tick(rot, tr, 1), 0);  // 0xFFFFFFFF
    expect_eq("wrap rotation edge 2", tick(rot, tr, 0), 0);  // 0x00000000
    expect_eq("wrap rotation edge 3", tick(rot, tr, 2), 0);  // 0x00000001
    expect_eq("wrap rotation emits", tick(rot, tr, 3, false, false, orot), 1);
    expect_eq("wrap rotation count", orot.count, 1);
    expect_u32("wrap rotation event time", orot.times[0], 2u);

    // Long press from 0xFFFFF830 for 2000 ms lands exactly on zero.
    KnobLogic lng;
    uint32_t tl = 0xFFFFF82Fu;
    Observed olng;
    tick(lng, tl, 3, false, false, olng);  // sync at 0xFFFFF82F
    expect_u32("wrap long raw press time", tl, 0xFFFFF830u);
    feed(lng, tl, 3, true, false, 2000u, olng);  // ..0xFFFFFFFF, wraps to 0
    expect_eq("wrap long not early", olng.count, 0);
    expect_u32("wrap long next sample", tl, 0u);
    expect_eq("wrap long emits at zero", tick(lng, tl, 3, true, false, olng), 20);
    expect_eq("wrap long count", olng.count, 1);
    expect_eq("wrap long value", olng.events[0], 20);
    expect_u32("wrap long event time", olng.times[0], 0u);
    feed(lng, tl, 3, true, false, 100u, olng);
    expect_eq("wrap long does not repeat", olng.count, 1);

    // Release debounce crosses the boundary, and the click window also wraps.
    KnobLogic deb;
    uint32_t td = 0xFFFFFFF5u;
    Observed odeb;
    tick(deb, td, 3, false, false, odeb);  // sync at 0xFFFFFFF5
    feed(deb, td, 3, true, false, 21u, odeb);  // ..0x0000000A, stable at 10
    expect_eq("wrap debounce press silent", odeb.count, 0);
    expect_u32("wrap debounce next sample", td, 0x0000000Bu);
    tick(deb, td, 3, false, false, odeb);  // raw release at 0x0000000B
    feed(deb, td, 3, false, false, 299u, odeb);  // 0x0C..0x136
    expect_eq("wrap click not early", odeb.count, 0);
    expect_u32("wrap click next sample", td, 0x00000137u);
    expect_eq("wrap click emits", tick(deb, td, 3, false, false, odeb), 11);
    expect_eq("wrap click count", odeb.count, 1);
    expect_u32("wrap click event time", odeb.times[0], 0x00000137u);

    // Click timeout whose deadline itself wraps through zero.
    KnobLogic clk;
    uint32_t tc = 0xFFFFFF00u;
    Observed oclk;
    tick(clk, tc, 3, false, false, oclk);  // sync at 0xFFFFFF00
    feed(clk, tc, 3, true, false, 30u, oclk);  // 0xFFFFFF01..0xFFFFFF1E
    expect_u32("wrap deadline raw release time", tc, 0xFFFFFF1Fu);
    feed(clk, tc, 3, false, false, 300u, oclk);  // ..0x0000004A
    expect_eq("wrap deadline not early", oclk.count, 0);
    expect_u32("wrap deadline next sample", tc, 0x0000004Bu);
    expect_eq("wrap deadline emits", tick(clk, tc, 3, false, false, oclk), 11);
    expect_eq("wrap deadline count", oclk.count, 1);
    expect_u32("wrap deadline event time", oclk.times[0], 0x0000004Bu);
}

static void test_rotation_event_coinciding_with_button(void) {
    // Complete a rotation on the same sample that the first click times out.
    KnobLogic both;
    uint32_t tb = 0;
    Observed ob;
    tick(both, tb, 3, false, false, ob);  // t = 0 sync
    feed(both, tb, 3, true, false, 30u, ob);  // t = 1..30
    feed(both, tb, 3, false, false, 297u, ob);  // t = 31..327
    tick(both, tb, 1, false, false, ob);  // t = 328: edge 1
    tick(both, tb, 0, false, false, ob);  // t = 329: edge 2
    tick(both, tb, 2, false, false, ob);  // t = 330: edge 3
    expect_eq("collision returns click", tick(both, tb, 3, false, false, ob), 11);
    expect_eq("collision next poll returns rotation",
              tick(both, tb, 3, false, false, ob), 1);
    expect_eq("collision kept both events", ob.count, 2);
    expect_eq("collision first value", ob.events[0], 11);
    expect_eq("collision second value", ob.events[1], 1);
    expect_u32("collision click time", ob.times[0], 331u);
    expect_u32("collision rotation time", ob.times[1], 332u);
}

int main(void) {
    printf("KnobLogic host checks\n");
    test_rotation_forward_and_reverse();
    test_rotation_first_sync_and_partial_cancel();
    test_rotation_jumps_are_discarded();
    test_debounce_and_single_click();
    test_menu_immediate_click();
    test_multi_click_merge();
    test_long_press();
    test_rotation_suppressed_while_held();
    test_uint32_wraparound();
    test_rotation_event_coinciding_with_button();

    if (g_failures == 0) {
        printf("PASS: %d checks\n", g_checks);
        return 0;
    }
    printf("FAILED: %d of %d checks\n", g_failures, g_checks);
    return 1;
}
