// Tests for the feature layer itself, with a small feature that only exists here.
#include <algorithm>
#include <sstream>
#include "pair.h"

namespace {
class Example : public Feature {
public:
    const char *tag() const override { return "ex"; }
    void begin(Platform &p, Brain &) override;
    void tick(Platform &p, Brain &b, int64_t now) override;
    void hear(Platform &p, Brain &b, const std::string &payload, int64_t sent_utc) override;
    void forget(Platform &p, Brain &) override;
    std::string news(Brain &) override { return mine_ + theirs_ ? std::to_string(mine_ + theirs_) : ""; }
    std::string debug(Platform &p, Brain &, const std::string &cmd) override;

    void add_one(Platform &p) { mine_++; unsent_ = true; save(p); }
    int mine() const { return mine_; }
    int theirs() const { return theirs_; }

private:
    void save(Platform &p);
    // Each clock only ever changes its own number, so there is nothing to argue about.
    int mine_ = 0, theirs_ = 0;
    bool unsent_ = false;
    int64_t retry_at_ = 0;
};

void Example::begin(Platform &p, Brain &) {
    std::istringstream s(Features::load(p, *this, "state"));
    int mine, theirs;
    bool unsent;
    if (s >> mine >> theirs >> unsent) { mine_ = mine; theirs_ = theirs; unsent_ = unsent; }
}

void Example::save(Platform &p) {
    Features::save(p, *this, "state", std::to_string(mine_) + " " + std::to_string(theirs_) + " " + std::to_string(unsent_));
}

void Example::tick(Platform &p, Brain &b, int64_t now) {
    if (!unsent_ || now < retry_at_) return;
    retry_at_ = now + 5000;  // so ten quick taps make one or two messages, not ten
    if (b.features.send(p, b, *this, std::to_string(mine_)) != Sent::Ok) return;
    unsent_ = false;
    save(p);
}

void Example::hear(Platform &p, Brain &, const std::string &payload, int64_t) {
    theirs_ = std::max(theirs_, atoi(payload.c_str()));
    save(p);
}

void Example::forget(Platform &p, Brain &) {
    *this = Example();
    Features::remove(p, *this, "state");
}

std::string Example::debug(Platform &p, Brain &, const std::string &cmd) {
    if (cmd == "add") add_one(p);
    return "mine=" + std::to_string(mine_) + " theirs=" + std::to_string(theirs_);
}
}

static Example &ex(Brain &b) {
    if (!b.features.find("ex")) {
        b.features.add(std::make_unique<Example>());
        b.features.find("ex")->begin(b.platform(), b);
    }
    return *(Example *)b.features.find("ex");
}

static void a_feature_reaches_the_other_clock() {
    Pair w; ex(*w.b); w.run(5 * SEC);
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
    Pair w; ex(*w.b); w.run(5 * SEC);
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
