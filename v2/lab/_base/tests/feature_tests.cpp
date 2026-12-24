// Tests for the feature layer itself. A prototype adds its own file next to
// this one and lists its tests here too.
#include "core/example.h"
#include "pair.h"

static Example &ex(Brain &b) { return *(Example *)b.features.find("ex"); }

static void a_feature_reaches_the_other_clock() {
    Pair w; w.run(5 * SEC);
    for (int i = 0; i < 10; i++) ex(*w.a).add_one(w.pa);
    w.run(20 * SEC);
    CHECK(ex(*w.b).theirs() == 10 && ex(*w.b).mine() == 0 && w.a->pal.link.outbox().empty());
}

static void a_feature_survives_power_cuts_and_a_bad_relay() {
    Pair w; w.relay.lose = w.relay.repeat = w.relay.shuffle = true;
    for (int i = 0; i < 20; i++) {
        ex(*w.a).add_one(w.pa); ex(*w.b).add_one(w.pb);
        w.run(7 * SEC);
        if (i % 4 == 0) w.power(i % 8 == 0, i % 8 != 0);
    }
    w.relay.lose = false; w.run(15 * MIN);  // some wait for the next JOIN
    CHECK(ex(*w.a).theirs() == 20 && ex(*w.b).theirs() == 20);
}

static void a_feature_waits_while_the_other_is_off_and_leaves_room_for_notes() {
    Pair w; w.run(5 * SEC);
    for (int i = 0; i < 100; i++) { ex(*w.a).add_one(w.pa); w.run(6 * SEC, true, false); }
    CHECK(w.a->pal.link.outbox().size() == Link::MAX_WAITING - Features::LEAVE_FREE);
    CHECK(w.a->send_note("still room"));
    w.run(5 * MIN);
    CHECK(ex(*w.b).theirs() == 100 && w.read_b.size() == 1);
}

static void unknown_messages_do_not_block_the_rest() {
    Pair w; w.run(5 * SEC);
    w.a->pal.link.send(w.pa, Kind::App, "nobody\nhello", 0);
    w.a->pal.link.send(w.pa, Kind::App, "no line break", 0);
    w.a->pal.link.send(w.pa, (Kind)99, "from the future", 0);
    w.a->send_note("after them");
    w.run(30 * SEC);
    CHECK(w.read_b.size() == 1 && w.b->pal.link.inbox().empty() && w.a->pal.link.outbox().empty());
}

static void a_crash_loop_switches_features_off_but_not_the_clock() {
    World w; w.starts_at(2026, 7, 1, 6, 58);
    w.b.begin(); w.b.alarm.hour = 7; w.b.alarm.minute = 0; w.b.alarm.on = true; w.b.alarm_changed();
    w.run(5 * SEC); CHECK(!w.b.features.off());
    for (int i = 0; i < 6; i++) { Brain b(w.p, SCREEN_W, SCREEN_H, 160); b.begin(); CHECK(!b.features.off()); }  // only unplugged
    w.p.after_crash = true;
    for (int i = 0; i < 3; i++) { Brain b(w.p, SCREEN_W, SCREEN_H, 160); b.begin(); }  // dies at once, three times
    Brain b(w.p, SCREEN_W, SCREEN_H, 160); b.begin();
    CHECK(b.features.off());
    for (int i = 0; i < 400 && b.ringing() == Ringing::No; i++) { w.p.ms += 500; b.tick(); }
    CHECK(b.ringing() == Ringing::Alarm);
    b.features.try_again(w.p, b); CHECK(!b.features.off());
    for (int i = 0; i < 200; i++) { w.p.ms += 500; b.tick(); }
    CHECK(w.p.loadInt("feat_starts", -1) == 0);
}

static void the_timer_survives_a_restart() {
    World w; w.b.begin(); w.run(10 * SEC);
    w.b.timer.minutes = 5; w.b.timer.seconds = 0; w.b.timer.start(w.p.ms); w.run(60 * SEC);
    w.p.chip = w.p.utc();  // the pretend chip doesn't count by itself
    Brain b(w.p, SCREEN_W, SCREEN_H, 160); b.begin();
    auto run = [&](int64_t ms) { for (int64_t t = 0; t < ms; t += 500) { w.p.ms += 500; b.tick(); } };
    run(10 * SEC); CHECK(b.timer.running());
    run(3 * MIN + 45 * SEC); CHECK(b.ringing() == Ringing::No);
    run(10 * SEC); CHECK(b.ringing() == Ringing::Timer);
    b.dismiss(); run(2 * SEC);
    w.p.chip = w.p.utc();
    Brain c(w.p, SCREEN_W, SCREEN_H, 160); c.begin();
    for (int i = 0; i < 60; i++) { w.p.ms += 500; c.tick(); }
    CHECK(!c.timer.running() && c.ringing() == Ringing::No);
}

std::vector<Test> feature_tests() {
    return {T(a_feature_reaches_the_other_clock), T(a_feature_survives_power_cuts_and_a_bad_relay),
            T(a_feature_waits_while_the_other_is_off_and_leaves_room_for_notes), T(unknown_messages_do_not_block_the_rest),
            T(a_crash_loop_switches_features_off_but_not_the_clock), T(the_timer_survives_a_restart)};
}
