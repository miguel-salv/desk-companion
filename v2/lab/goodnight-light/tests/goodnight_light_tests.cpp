// Tests for the goodnight light, and for the feature layer it plugs into.
#include <algorithm>
#include "core/goodnight_light.h"
#include "pair.h"

using Light = GoodnightLight;
static Light &light(Brain &b) { return *(Light *)b.features.find("gnight"); }
static bool dark(Brain &b) { return b.display() == DisplayMode::Night && b.brightness() == 4; }
static const char *const NEW_YORK = "EST5EDT,M3.2.0,M11.1.0", *const LONDON = "GMT0BST,M3.5.0/1,M10.5.0", *const LA = "PST8PDT,M3.2.0,M11.1.0";

// Two clocks, minutes passing quickly. In each its own time zone if given,
// which has to be set before every tick, since the tests are one program.
static void pass(Pair &w, int64_t ms, bool a_on = true, bool b_on = true, const char *za = nullptr, const char *zb = nullptr) {
    for (int64_t t = 0; t < ms; t += 15 * SEC) {
        w.pa.ms += 15 * SEC; w.pb.ms += 15 * SEC;
        for (int i = 0; i < 2; i++) {
            if (za) timezone_apply(za);
            if (a_on) w.a->tick();
            if (zb) timezone_apply(zb);
            if (b_on) w.b->tick();
        }
    }
}
static void until(Pair &w, Brain &b, int hour, bool a_on = true, bool b_on = true) {
    for (int i = 0; i < 24 * 60 && b.hour() != hour; i++) pass(w, MIN, a_on, b_on);
    CHECK(b.hour() == hour);
}

// ---- Ordinary use ----

static void one_pull_lights_the_other_clock_in_the_dark() {
    Pair w(22); w.run(2 * MIN);
    const unsigned chimes = w.b->pal.chimes();
    CHECK(dark(*w.b) && !light(*w.b).lit());
    w.a->touched(); w.run(SEC); CHECK(w.a->brightness() == 30);
    CHECK(light(*w.a).pull(*w.a));
    w.run(SEC); CHECK(dark(*w.a));  // at once, not after 90 seconds
    w.run(4 * SEC); CHECK(light(*w.a).undoing() && w.a->pal.link.outbox().empty());
    bool stayed_dark = true;
    for (int i = 0; i < 80; i++) { w.run(250); stayed_dark = stayed_dark && dark(*w.b) && w.b->pal.toast().empty(); }
    CHECK(stayed_dark && light(*w.b).lit() && !light(*w.b).both());
    CHECK(w.b->pal.chimes() == chimes && w.b->pal.link.inbox().empty());
    CHECK(!light(*w.a).lit() && light(*w.a).given() && !light(*w.a).waiting(*w.a));
}

static void a_touch_takes_it_back_before_it_goes() {
    Pair w(22); w.run(2 * MIN);
    w.a->touched(); w.run(SEC); light(*w.a).pull(*w.a); w.run(5 * SEC);
    w.a->touched(); w.run(20 * SEC);
    CHECK(light(*w.a).undone() == 1 && !light(*w.a).given() && !light(*w.b).lit());
    CHECK(w.pa.files.count("f-gnight-state") == 0 && w.a->display() == DisplayMode::Awake);
    light(*w.a).pull(*w.a); w.run(20 * SEC);
    CHECK(light(*w.b).lit());
}

static void pulling_again_only_dims() {
    Pair w(22); w.run(5 * SEC); light(*w.a).pull(*w.a); w.run(20 * SEC);
    w.a->touched(); w.run(SEC); CHECK(!dark(*w.a));
    CHECK(light(*w.a).pull(*w.a) && !light(*w.a).undoing()); w.run(2 * SEC); CHECK(dark(*w.a));
    w.a->touched(); w.run(20 * SEC);  // waking up again takes nothing back
    CHECK(light(*w.a).given() && light(*w.b).lit());
}

static void it_can_be_taken_back_later() {
    Pair w(22); w.run(5 * SEC); light(*w.a).pull(*w.a); w.run(20 * SEC); CHECK(light(*w.b).lit());
    light(*w.a).take_back(w.pa); CHECK(!light(*w.a).given());
    w.run(20 * SEC); CHECK(!light(*w.b).lit() && w.a->pal.link.outbox().empty());
    light(*w.a).pull(*w.a); w.run(20 * SEC); CHECK(light(*w.b).lit());
    // Taken back while the other clock is off: it never sees one.
    Pair v(22); v.run(5 * SEC); light(*v.a).pull(*v.a); v.run(20 * SEC, true, false);
    light(*v.a).take_back(v.pa); v.run(20 * SEC, true, false);
    v.run(2 * MIN); CHECK(!light(*v.b).lit() && v.a->pal.link.outbox().empty() && !light(*v.a).waiting(*v.a));
}

static void both_at_once() {
    Pair w(22); w.run(5 * SEC);
    light(*w.a).pull(*w.a); light(*w.b).pull(*w.b); w.run(20 * SEC);
    CHECK(light(*w.a).both() && light(*w.b).both() && dark(*w.a) && dark(*w.b));
    light(*w.a).take_back(w.pa); w.run(20 * SEC);  // each only ever speaks for itself
    CHECK(light(*w.a).lit() && !light(*w.a).both() && !light(*w.b).lit() && light(*w.b).given());
}

static void the_lantern_is_only_out_at_bedtime() {
    World w; w.starts_at(2026, 7, 1, 19, 58); w.b.begin(); w.run(10 * SEC);
    CHECK(!light(w.b).bedtime(w.b) && !light(w.b).pull(w.b)); w.run(SEC); CHECK(!dark(w.b));
    w.run(3 * MIN); CHECK(light(w.b).bedtime(w.b));
    w.run(9 * HOUR, 5 * SEC); CHECK(w.hhmm() == "05:01" && !light(w.b).bedtime(w.b));
}

static void before_nine_it_makes_the_clock_quiet_too() {
    Pair w(20); w.run(5 * SEC); CHECK(!w.a->quiet());
    light(*w.a).pull(*w.a); w.run(15 * SEC); CHECK(dark(*w.a) && w.a->quiet());
    const unsigned chimes = w.a->pal.chimes();
    w.b->send_note("are you still up"); w.b->say_hi(); w.run(30 * SEC, true, true, false);
    CHECK(w.a->pal.chimes() == chimes && dark(*w.a) && w.a->pal.unread() == 1);
    w.a->touched(); w.run(15 * SEC, true, true, false);
    CHECK(w.a->pal.chimes() > chimes && !w.a->quiet());
}

static void alone_it_still_dims_the_clock() {
    World w; w.starts_at(2026, 7, 1, 20, 30); w.b.begin(); w.run(10 * SEC);
    CHECK(light(w.b).pull(w.b)); w.run(20 * SEC);
    CHECK(dark(w.b) && !light(w.b).given() && w.p.files.count("f-gnight-state") == 0);
    w.run(11 * HOUR, 5 * SEC); CHECK(w.hhmm() == "07:30" && w.b.display() == DisplayMode::Resting && w.b.brightness() >= 35);
}

static void a_night_without_one_leaves_no_trace() {
    Pair w(19); w.run(5 * SEC); w.pb.saves_left = 1000;
    until(w, *w.b, 9);
    CHECK(!light(*w.b).lit() && light(*w.b).news(*w.b).empty() && w.pb.files.count("f-gnight-state") == 0);
    CHECK(w.pb.saves_left == 1000 && w.a->pal.link.outbox().empty());
}

// ---- The morning, and other nights ----

static void the_first_touch_of_the_morning_lets_it_go() {
    Pair w(22); w.run(5 * SEC); light(*w.a).pull(*w.a); w.run(20 * SEC);
    w.b->touched(); w.run(5 * SEC); CHECK(light(*w.b).lit());  // a touch in the night doesn't
    until(w, *w.b, 6); CHECK(light(*w.b).lit());
    until(w, *w.b, 8); CHECK(light(*w.b).lit() && !light(*w.a).given());
    w.b->touched(); w.run(2 * SEC); CHECK(!light(*w.b).lit());
    pass(w, 14 * HOUR); CHECK(!light(*w.b).lit());
}

static void nobody_home_and_it_goes_at_noon() {
    Pair w(22); w.run(5 * SEC); light(*w.a).pull(*w.a); light(*w.b).pull(*w.b); w.run(20 * SEC);
    until(w, *w.b, 11); CHECK(light(*w.b).both());
    until(w, *w.b, 12); CHECK(!light(*w.b).lit() && !light(*w.b).given());
    until(w, *w.b, 22); CHECK(!light(*w.b).lit() && light(*w.b).bedtime(*w.b));
}

static void too_late_is_dropped() {
    Pair w(22); w.run(5 * SEC); light(*w.a).pull(*w.a);
    until(w, *w.a, 7, true, false);
    bool ever = false;
    for (int i = 0; i < 40; i++) { pass(w, 30 * MIN); ever = ever || light(*w.b).lit(); }
    CHECK(!ever && w.a->pal.link.outbox().empty() && w.b->pal.link.inbox().empty());
    // Late, but still the same night.
    Pair v(22); v.run(5 * SEC); light(*v.a).pull(*v.a); until(v, *v.a, 3, true, false);
    v.run(3 * MIN); CHECK(light(*v.b).lit() && dark(*v.b));
}

static void a_week_offline_brings_only_tonight() {
    Pair w(22); w.run(5 * SEC);
    for (int night = 0; night < 7; night++) {
        until(w, *w.a, 22, true, false);
        light(*w.a).pull(*w.a); pass(w, MIN, true, false);
        CHECK(w.a->pal.link.outbox().size() == 1);  // not one a night
        if (night < 6) until(w, *w.a, 12, true, false);
    }
    bool wrong = false;
    for (int i = 0; i < 480; i++) { w.run(250); wrong = wrong || (light(*w.b).lit() && !light(*w.a).given()); }
    CHECK(!wrong && light(*w.b).lit() && w.a->pal.link.outbox().empty());
    CHECK(w.pb.loadFile("f-gnight-state") != "");
    until(w, *w.b, 12); CHECK(!light(*w.b).lit());
}

static void a_month_of_goodnights_over_a_bad_relay() {
    Pair w(19); w.relay.lose = w.relay.repeat = w.relay.shuffle = true;
    w.pb.saves_left = 100000;
    int seen = 0, stale = 0;
    for (int night = 0; night < 30; night++) {
        until(w, *w.a, 22);
        light(*w.a).pull(*w.a); if (night % 2) light(*w.b).pull(*w.b);
        pass(w, 90 * MIN);
        seen += light(*w.b).lit() && light(*w.b).both() == (night % 2 == 1);
        if (night % 5 == 0) w.power(night % 2, true);
        until(w, *w.a, 13);
        stale += light(*w.b).lit() || light(*w.a).lit() || light(*w.a).given();
    }
    CHECK(seen == 30 && stale == 0);
    CHECK(w.a->pal.link.outbox().empty() && w.b->pal.link.outbox().empty());
    printf("  one goodnight costs the clocks about %d saves each, counting the link's own\n", (100000 - w.pb.saves_left) / 30);
}

// ---- Time zones and clock changes ----

static int64_t at(const char *zone, int mo, int d, int h, int mi) {
    timezone_apply(zone);
    struct tm t = {}; t.tm_year = 126; t.tm_mon = mo - 1; t.tm_mday = d; t.tm_hour = h; t.tm_min = mi; t.tm_isdst = -1;
    return mktime(&t);
}

static void morning_is_seven_even_when_the_clocks_change() {
    CHECK(Light::next_morning(at(NEW_YORK, 7, 1, 23, 0)) == at(NEW_YORK, 7, 2, 7, 0));
    CHECK(Light::next_morning(at(NEW_YORK, 7, 2, 0, 0)) == at(NEW_YORK, 7, 2, 7, 0));
    CHECK(Light::next_morning(at(NEW_YORK, 7, 2, 6, 59)) == at(NEW_YORK, 7, 2, 7, 0));
    CHECK(Light::next_morning(at(NEW_YORK, 7, 2, 7, 0)) == at(NEW_YORK, 7, 3, 7, 0));
    CHECK(Light::next_morning(at(NEW_YORK, 12, 31, 23, 59)) - at(NEW_YORK, 12, 31, 23, 59) == 7 * 3600 + 60);
    CHECK(Light::next_morning(at(NEW_YORK, 3, 7, 22, 0)) - at(NEW_YORK, 3, 7, 22, 0) == 8 * 3600);     // spring
    CHECK(Light::next_morning(at(NEW_YORK, 10, 31, 22, 0)) - at(NEW_YORK, 10, 31, 22, 0) == 10 * 3600);  // autumn
}

// When the far clock shows a light said at 11 PM, hour by hour of its own day.
static std::string shown(const char *from, const char *to, int start_utc_hour) {
    Pair w; w.pa.texts["timezone"] = from; w.pb.texts["timezone"] = to;
    for (FakePlatform *p : {&w.pa, &w.pb}) p->real_utc = 1782864000 + start_utc_hour * 3600;  // 1 Jul 2026, 00:00 UTC
    w.power(true, true);
    pass(w, 2 * MIN, true, true, from, to);
    timezone_apply(from); CHECK(w.a->hour() == 23); light(*w.a).pull(*w.a);
    std::string s;
    for (int i = 0; i < 30; i++) {
        pass(w, 20 * MIN, true, true, from, to);
        if (light(*w.b).lit()) s += (s.empty() ? "" : " ") + std::to_string(w.b->hour());
        pass(w, 40 * MIN, true, true, from, to);
    }
    timezone_apply(NEW_YORK);
    return s;
}

static void different_time_zones() {
    // It is there while they sleep, and in your own night too, but never past the next bedtime.
    CHECK(shown(NEW_YORK, LONDON, 27) == "4 5 6 7 8 9 10 11");
    CHECK(shown(LONDON, NEW_YORK, 22) == "18 19 20 21 22 23 0 1 2 3 4 5 6 7 8 9 10 11");
    // Eight hours apart: seen over breakfast, gone once they're up, and back for the night.
    CHECK(shown(LA, LONDON, 30) == "7 8 9 10 11 12 13 14 20 21 22 23 0 1 2 3 4 5 6 7 8 9 10 11");
}

static void moving_to_another_time_zone() {
    Pair w(22); w.run(5 * SEC); light(*w.a).pull(*w.a); w.run(20 * SEC); CHECK(light(*w.b).lit());
    CHECK(w.b->set_setting("timezone", LA)); w.run(5 * SEC); CHECK(w.b->hour() == 19 && light(*w.b).lit());
    until(w, *w.b, 6); CHECK(light(*w.b).lit());  // stays for the morning where the clock is now
    until(w, *w.b, 12); CHECK(!light(*w.b).lit());
    timezone_apply(NEW_YORK);
}

// ---- Things going wrong ----

static void without_the_time() {
    World u; u.p.time_server_works = false; u.b.begin(); u.run(MIN);
    CHECK(!light(u.b).bedtime(u.b) && !light(u.b).pull(u.b));
    // It arrives at a clock that doesn't know the time. It waits, unseen.
    for (bool morning : {false, true}) {
        Pair w(22); w.run(5 * SEC);
        w.pb.time_server_works = false; w.pb.chip = 0; w.power(false, true); w.run(30 * SEC);
        CHECK(w.b->utc() == 0);
        light(*w.a).pull(*w.a); w.run(MIN); CHECK(!light(*w.b).lit() && w.b->pal.link.inbox().empty());
        w.power(false, true); w.run(10 * SEC);
        if (morning) until(w, *w.a, 9);
        w.pb.time_server_works = true;
        bool ever = false;
        for (int i = 0; i < 40; i++) { pass(w, MIN); ever = ever || light(*w.b).lit(); }
        CHECK(ever == !morning);
    }
}

static void a_clock_that_is_days_ahead() {
    Pair w(22); w.run(5 * SEC);
    w.pa.real_utc += 3 * 86400; w.power(true, false); w.pa.chip = 0; w.power(true, false); w.run(10 * SEC);
    light(*w.a).pull(*w.a); w.run(20 * SEC);
    bool ever = false;
    for (int i = 0; i < 4 * 24; i++) { pass(w, HOUR); ever = ever || light(*w.b).lit(); }
    CHECK(!ever);
}

static void power_cuts_at_any_point() {
    for (int cut = 0; cut < 60; cut++) {
        Pair w(22); w.run(5 * SEC); light(*w.a).pull(*w.a);
        w.run(cut * 250);
        w.power(cut % 2 == 0, cut % 2 == 1); w.run(MIN);
        CHECK(light(*w.a).given() == light(*w.b).lit());  // it was given and is there, or neither
        if (cut % 2) CHECK(light(*w.b).lit());
    }
    Pair w(22); w.run(5 * SEC); light(*w.a).pull(*w.a); light(*w.b).pull(*w.b); w.run(20 * SEC);
    w.power(true, true); w.run(5 * SEC); CHECK(light(*w.a).both() && light(*w.b).both());
}

static void storage_full() {
    Pair w(22); w.run(5 * SEC); w.pa.saves_left = 0;
    CHECK(light(*w.a).pull(*w.a)); w.run(30 * SEC); CHECK(dark(*w.a) && !light(*w.b).lit());
    w.pa.saves_left = -1; w.run(30 * SEC); CHECK(light(*w.b).lit());
    for (int n = 0; n < 8; n++) {  // full at each step on the other side
        Pair v(22); v.run(5 * SEC); v.pb.saves_left = n; light(*v.a).pull(*v.a); v.run(30 * SEC);
        v.pb.saves_left = -1; pass(v, 20 * MIN); CHECK(light(*v.b).lit());
    }
}

static void repeats_other_versions_and_nonsense() {
    Pair w(22); w.run(5 * SEC);
    Brain &b = *w.b; Light &l = light(b);
    const int64_t now = b.utc(), ends = Light::next_morning(now);
    for (const char *s : {"", "x", "1", "1 5", "0 1 2", "1 -5 0", "1 99999999999999999999 1"}) { l.hear(w.pb, b, s, 0); CHECK(!l.lit()); }
    l.hear(w.pb, b, "1 " + std::to_string(now) + " " + std::to_string(now + 90 * 3600), 0); CHECK(!l.lit());
    l.hear(w.pb, b, "1 " + std::to_string(now) + " " + std::to_string(now - 5), 0); CHECK(!l.lit());
    const std::string good = std::to_string(now) + " " + std::to_string(ends);
    for (int i = 0; i < 3; i++) { l.hear(w.pb, b, "1 " + good, now); CHECK(l.lit()); }
    l.hear(w.pb, b, "1 junk", 0); CHECK(l.lit());
    l.hear(w.pb, b, "1 " + std::to_string(now) + " 0", 0); CHECK(!l.lit());
    l.hear(w.pb, b, "2 " + good + " something new", 0); CHECK(l.lit());
    w.pb.files["f-gnight-state"] = "9 what is this"; w.power(false, true); w.run(5 * SEC); CHECK(!light(*w.b).lit());
}

static void pairing_afresh_forgets() {
    Pair w(22); w.run(5 * SEC); light(*w.a).pull(*w.a); light(*w.b).pull(*w.b); w.run(20 * SEC); CHECK(light(*w.b).both());
    w.b->pair_new(); CHECK(!light(*w.b).lit() && !light(*w.b).given() && w.pb.files.count("f-gnight-state") == 0);
    w.run(20 * SEC); CHECK(!light(*w.b).lit());
}

static void the_alarm_and_timer_still_ring() {
    Pair w(22); w.run(5 * SEC);
    w.a->alarm.hour = 6; w.a->alarm.minute = 30; w.a->alarm.on = true; w.a->alarm_changed(); w.run(3 * SEC);
    // The timer runs out in the seconds when the light can still be taken back.
    w.a->timer.minutes = 0; w.a->timer.seconds = 4; w.a->timer.start(w.pa.ms);
    light(*w.a).pull(*w.a); w.run(3 * SEC); CHECK(dark(*w.a) && light(*w.a).undoing());
    w.run(2 * SEC); CHECK(w.a->ringing() == Ringing::Timer && w.a->brightness() == 80);
    CHECK(!light(*w.a).pull(*w.a));
    w.a->dismiss(); w.run(20 * SEC);
    CHECK(light(*w.a).given() && light(*w.b).lit() && light(*w.a).undone() == 0);  // turning that off took nothing back
    w.pa.storage_works = false;
    light(*w.b).pull(*w.b); w.run(20 * SEC); light(*w.a).pull(*w.a);
    int rang_at = -1;
    for (int i = 0; i < 12 * 60 && rang_at < 0; i++) { pass(w, MIN); if (w.a->ringing() == Ringing::Alarm) rang_at = w.a->hour(); }
    CHECK(rang_at == 6 && w.a->brightness() == 80 && w.a->display() == DisplayMode::Awake);
}

// ---- The feature layer ----

static void a_feature_survives_power_cuts_and_a_bad_relay() {
    Pair w(22); w.relay.lose = w.relay.repeat = w.relay.shuffle = true;
    for (int i = 0; i < 20; i++) {  // on and off, faster than it can be delivered
        light(*w.a).pull(*w.a); light(*w.b).pull(*w.b); w.run(9 * SEC);
        if (i % 4 == 0) w.power(i % 8 == 0, i % 8 != 0);
        if (i % 3 == 0) light(*w.a).take_back(w.pa);
        if (i % 3 == 1) light(*w.b).take_back(w.pb);
        w.run(3 * SEC);
    }
    light(*w.a).take_back(w.pa); light(*w.b).pull(*w.b);
    w.relay.lose = false; w.run(15 * MIN);  // some wait for the next JOIN
    CHECK(light(*w.a).lit() && !light(*w.b).lit() && light(*w.b).given() && !light(*w.a).given());
    CHECK(w.a->pal.link.outbox().empty() && w.b->pal.link.outbox().empty());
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

static void features_leave_room_for_notes() {
    Pair w(22); w.run(5 * SEC);
    while (w.a->features.send(w.pa, *w.a, light(*w.a), "0") == Sent::Ok) {}
    CHECK(w.a->pal.link.outbox().size() == Link::MAX_WAITING - Features::LEAVE_FREE);
    light(*w.a).pull(*w.a); w.run(20 * SEC, true, false); CHECK(light(*w.a).waiting(*w.a));
    CHECK(w.a->send_note("still room"));
    w.run(5 * MIN); CHECK(light(*w.b).lit());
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

std::vector<Test> goodnight_light_tests() {
    return {T(one_pull_lights_the_other_clock_in_the_dark), T(a_touch_takes_it_back_before_it_goes), T(pulling_again_only_dims),
            T(it_can_be_taken_back_later), T(both_at_once), T(the_lantern_is_only_out_at_bedtime),
            T(before_nine_it_makes_the_clock_quiet_too), T(alone_it_still_dims_the_clock), T(a_night_without_one_leaves_no_trace),
            T(the_first_touch_of_the_morning_lets_it_go), T(nobody_home_and_it_goes_at_noon), T(too_late_is_dropped),
            T(a_week_offline_brings_only_tonight), T(a_month_of_goodnights_over_a_bad_relay),
            T(morning_is_seven_even_when_the_clocks_change), T(different_time_zones), T(moving_to_another_time_zone),
            T(without_the_time), T(a_clock_that_is_days_ahead), T(power_cuts_at_any_point), T(storage_full),
            T(repeats_other_versions_and_nonsense), T(pairing_afresh_forgets), T(the_alarm_and_timer_still_ring),
            T(a_feature_survives_power_cuts_and_a_bad_relay), T(unknown_messages_do_not_block_the_rest), T(features_leave_room_for_notes),
            T(a_crash_loop_switches_features_off_but_not_the_clock), T(the_timer_survives_a_restart)};
}
