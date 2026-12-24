// Slow Catch, and the feature layer under it (what was in feature_tests.cpp).
#include "core/slow_catch.h"
#include <cmath>
#include "pair.h"

static SlowCatch &sc(Brain &b) { return *(SlowCatch *)b.features.find("catch"); }
static const char *STATE = "f-catch-state";

static Throw flick(int vx = -420, int vy = -120, int bend = 0, int colour = 0) {
    Throw t;
    t.x = Flight::HOOK_X; t.y = Flight::HOOK_Y; t.vx = vx; t.vy = vy; t.bend = bend; t.colour = colour;
    return t;
}
static int holders(Pair &w) { return sc(*w.a).here() + sc(*w.b).here(); }
// Whoever has it throws it, as if they had watched it land.
static bool rally(Pair &w) {
    for (auto *c : {&w.a, &w.b}) {
        FakePlatform &p = c == &w.a ? w.pa : w.pb;
        sc(**c).landed(p);
        if (sc(**c).throw_it(p, flick())) return true;
    }
    return false;
}
static bool same(Pair &w) { return sc(*w.a).count() == sc(*w.b).count() && holders(w) == 1; }

// ---- The feature layer ----

static void a_throw_reaches_the_other_clock_as_it_was_thrown() {
    Pair w; w.run(5 * SEC);
    CHECK(holders(w) == 1 && sc(*w.a).here());  // whoever made the code has it first
    CHECK(sc(*w.a).throw_it(w.pa, flick(-300, -210, 75, 3)) && holders(w) == 0 && sc(*w.a).on_its_way(*w.a));
    w.run(20 * SEC);
    CHECK(sc(*w.b).here() && sc(*w.b).arriving() && !sc(*w.a).here() && !sc(*w.a).on_its_way(*w.a));
    const Throw &t = sc(*w.b).throws().back();
    CHECK(t.n == 1 && t.vx == -300 && t.vy == -210 && t.bend == 75 && t.colour == 3 && t.x == Flight::HOOK_X);
    CHECK(!sc(*w.b).throw_it(w.pb, flick()));  // not before it has come in
    sc(*w.b).landed(w.pb);
    CHECK(!sc(*w.b).arriving() && sc(*w.b).throw_it(w.pb, flick()));
    w.run(20 * SEC);
    CHECK(sc(*w.a).here() && sc(*w.a).count() == 2 && same(w));
}

static void there_is_never_a_second_comet_on_a_bad_relay_with_power_cuts() {
    Pair w; w.relay.lose = w.relay.repeat = w.relay.shuffle = true;
    int thrown = 0, most = 0;
    for (int i = 0; i < 60; i++) {
        thrown += rally(w);
        for (int j = 0; j < 20; j++) { w.run(1500); most = std::max(most, holders(w)); }
        if (i % 3 == 0) { w.power(i % 2 == 0, i % 4 != 0); most = std::max(most, holders(w)); }
    }
    w.relay.lose = false; w.run(15 * MIN);
    CHECK(most == 1 && same(w));
    CHECK(thrown > 10 && sc(*w.a).count() == thrown);
}

static void waiting_throws_leave_room_for_notes_and_a_full_outbox_only_delays_it() {
    Pair w; w.run(5 * SEC);
    CHECK(rally(w));
    for (int i = 0; i < 50; i++) { w.power(true, false); w.run(6 * SEC, true, false); }  // many restarts, each checking
    CHECK(w.a->pal.link.outbox().size() <= 2);
    CHECK(sc(*w.a).on_its_way(*w.a));
    w.run(1 * MIN); CHECK(sc(*w.b).here() && !sc(*w.a).on_its_way(*w.a));

    for (int i = 0; i < 14; i++) CHECK(w.b->send_note("note"));
    w.relay.up = false; w.run(30 * SEC, false, true);
    for (int i = (int)w.b->pal.link.outbox().size(); i < 14; i++) CHECK(w.b->send_note("note"));
    sc(*w.b).landed(w.pb);
    CHECK(sc(*w.b).throw_it(w.pb, flick()));
    w.run(1 * MIN, false, true);
    CHECK(sc(*w.b).on_its_way(*w.b) && !sc(*w.b).only_ours_waiting(*w.b));
    w.power(false, true);  // not even in the outbox yet, but it isn't forgotten
    CHECK(sc(*w.b).on_its_way(*w.b) && !sc(*w.b).here());
    w.relay.up = true; w.run(5 * MIN);
    CHECK(sc(*w.a).here() && same(w));
}

static void unknown_messages_do_not_block_the_rest() {
    Pair w; w.run(5 * SEC);
    w.a->pal.link.send(w.pa, Kind::App, "nobody\nhello", 0);
    w.a->pal.link.send(w.pa, Kind::App, "no line break", 0);
    w.a->pal.link.send(w.pa, (Kind)99, "from the future", 0);
    w.a->send_note("after them");
    w.run(30 * SEC);
    CHECK(w.read_b.size() == 1 && w.b->pal.link.inbox().empty() && w.a->pal.link.outbox().empty() && same(w));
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

// ---- Exactly one comet ----

static void both_throwing_at_once_is_one_throw() {
    Pair w; w.run(5 * SEC);
    CHECK(sc(*w.a).throw_it(w.pa, flick()) + sc(*w.b).throw_it(w.pb, flick()) == 1);
    CHECK(!sc(*w.a).throw_it(w.pa, flick()));  // nor twice by the same person
    w.run(20 * SEC); CHECK(same(w) && sc(*w.a).count() == 1);
}

static void late_repeated_and_odd_messages_change_nothing() {
    Pair w; w.run(5 * SEC);
    for (int i = 0; i < 6; i++) { CHECK(rally(w)); w.run(20 * SEC); }
    sc(*w.a).landed(w.pa); sc(*w.b).landed(w.pb);
    CHECK(sc(*w.a).here() && sc(*w.a).count() == 6);
    const std::string before = w.pa.files[STATE];
    for (const char *s : {"1 5 404 196 -400 -100 0 0 0", "1 1 404 196 -400 -100 0 0 0", "1 6 404 196 -400 -100 0 0 0", "", "x", "1", "1 x",
                          "0 9 1 1 1 1 1 1 1", "-1 9", "1 99999999999999", "1 2000000000 1 1 1 1 0 0 0"}) sc(*w.a).hear(w.pa, *w.a, s, 0);
    CHECK(w.pa.files[STATE] == before && !sc(*w.a).arriving() && sc(*w.a).here());
    w.run(30 * SEC); CHECK(same(w) && sc(*w.a).count() == 6);

    // Newer firmware may add to the end, and may use values this one doesn't know.
    CHECK(sc(*w.a).throw_it(w.pa, flick())); w.run(20 * SEC); sc(*w.b).landed(w.pb);
    sc(*w.a).hear(w.pa, *w.a, "7 8 9999 -50 -9000 400 999 77 88 and more", 0);
    const Throw &t = sc(*w.a).throws().back();
    CHECK(sc(*w.a).arriving() && t.n == 8 && t.x == 480 && t.y == 0 && t.vx == -800 && t.bend == 200 && t.colour == 0 && t.sky == 0);
    Flight f = Flight::arriving(t);
    for (int i = 0; i < 2000 && !f.over(); i++) f.step();
    CHECK(f.over());
}

static void a_throw_can_wait_two_weeks() {
    Pair w; w.run(5 * SEC);
    CHECK(rally(w));
    for (int d = 0; d < 14; d++) { w.pa.ms += DAY; w.pb.ms += DAY; w.run(10 * SEC, true, false); CHECK(holders(w) == 0 || !sc(*w.a).here()); }
    CHECK(sc(*w.a).on_its_way(*w.a) && w.a->pal.link.outbox().size() <= 3);
    w.run(5 * MIN); CHECK(same(w) && sc(*w.b).arriving());
}

// Writing stops part way, then the power goes. At each point on each clock.
static void a_power_cut_at_any_point_keeps_one_comet() {
    for (int first : {1, 0}) for (int writes = 0; writes < 9; writes++) {
        Pair w; w.run(20 * SEC);
        FakePlatform &p = first ? w.pa : w.pb;
        p.saves_left = writes;
        const bool ok = sc(*w.a).throw_it(w.pa, flick());
        CHECK(ok || (first && writes == 0));
        w.run(3 * SEC);
        CHECK(holders(w) <= 1);
        p.saves_left = -1;
        w.power(first, !first);
        CHECK(holders(w) <= 1);
        w.run(3 * MIN);
        CHECK(same(w) && sc(*w.a).count() == ok);
    }
}

static void a_throw_that_vanished_is_told_again() {
    {   // The other clock lost power after taking it, but before keeping it.
        Pair w; w.run(20 * SEC);
        const std::string old = w.pb.files[STATE];
        CHECK(rally(w)); w.run(20 * SEC); CHECK(sc(*w.b).here());
        w.pb.files[STATE] = old; w.power(false, true); CHECK(holders(w) == 0);
        w.run(1 * MIN); CHECK(same(w) && sc(*w.b).arriving());
    }
    {   // The thrower's storage lost the message itself. Nobody restarts, so it waits for the night.
        Pair w; w.run(20 * SEC);
        CHECK(rally(w)); w.run(2 * SEC, true, false);
        for (auto i = w.pa.files.begin(); i != w.pa.files.end();) i = i->first.rfind("out", 0) == 0 ? w.pa.files.erase(i) : std::next(i);
        w.power(true, false);
        sc(*w.a).hear(w.pa, *w.a, "1 1 0 0 0 0 0 0 0", 0);
        w.run(30 * SEC);
        for (int h = 0; h < 40; h++) { w.run(30 * SEC); w.pa.ms += HOUR; w.pb.ms += HOUR; }
        w.run(5 * MIN); CHECK(same(w) && sc(*w.a).count() == 1);
    }
}

static void a_clock_that_forgot_everything_asks() {
    Pair w; w.run(20 * SEC);
    for (int i = 0; i < 5; i++) { rally(w); w.run(20 * SEC); }
    CHECK(sc(*w.b).here());
    w.pa.files.erase(STATE); w.power(true, false);
    CHECK(!sc(*w.a).known() && !sc(*w.a).here() && !sc(*w.a).throw_it(w.pa, flick()));  // it doesn't guess
    w.run(1 * MIN); CHECK(same(w) && sc(*w.a).count() == 5);

    w.pa.files.erase(STATE); w.pb.files[STATE] = "rubbish"; w.power(true, true);  // or a firmware update that brings the comet
    CHECK(holders(w) == 0);
    w.run(1 * MIN); CHECK(same(w) && sc(*w.a).here() && sc(*w.a).count() == 0);
}

static void a_full_disk_refuses_the_throw_and_keeps_the_comet() {
    Pair w; w.run(20 * SEC);
    w.pa.storage_works = false;
    CHECK(!sc(*w.a).throw_it(w.pa, flick()) && sc(*w.a).here() && sc(*w.a).count() == 0 && sc(*w.a).throws().empty());
    w.run(1 * MIN); CHECK(sc(*w.a).here() && !sc(*w.b).here());
    w.pa.storage_works = true;
    CHECK(sc(*w.a).throw_it(w.pa, flick()));
    w.pb.storage_works = false; w.run(1 * MIN); CHECK(holders(w) == 0);  // it can't be kept there yet, so it waits outside
    w.pb.storage_works = true; w.run(2 * MIN); CHECK(same(w));
}

static void pairing_afresh_leaves_one_comet() {
    Pair w; w.run(20 * SEC);
    for (int i = 0; i < 3; i++) { rally(w); w.run(20 * SEC); }
    CHECK(rally(w)); w.run(1 * SEC, false, true);  // one is in the air
    const std::string stale = w.pa.files[STATE];
    std::string code = w.b->pair_new();
    CHECK(sc(*w.b).here() && sc(*w.b).throws().empty());
    CHECK(w.a->pair_with(code) && !sc(*w.a).here());
    w.run(1 * MIN); CHECK(same(w) && sc(*w.b).here() && sc(*w.b).count() == 0);
    // The power went after the new code was saved, but before the comet was.
    w.pa.files[STATE] = stale; w.power(true, false);
    CHECK(!sc(*w.a).here() && sc(*w.a).count() == 0);
    CHECK(sc(*w.b).throw_it(w.pb, flick())); w.run(20 * SEC); CHECK(same(w) && sc(*w.a).here());
}

static void alone_it_stays_here_and_nothing_is_sent() {
    World w; w.b.begin(); w.run(10 * SEC);
    CHECK(sc(w.b).here() && sc(w.b).known() && !sc(w.b).linked() && !sc(w.b).arriving() && sc(w.b).count() == 0);
    CHECK(!sc(w.b).throw_it(w.p, flick()) && sc(w.b).here());  // the screen plays this with Kirby instead
    sc(w.b).hear(w.p, w.b, "1 9 404 196 -400 -100 0 0 0", 0);
    w.run(1 * DAY, 30 * SEC); CHECK(sc(w.b).here() && w.b.pal.link.outbox().empty() && !w.p.files.count(STATE));
}

static void time_and_time_zones_make_no_difference() {
    Pair w(23); w.run(50 * MIN);  // near midnight
    CHECK(rally(w)); w.run(20 * MIN); CHECK(same(w) && sc(*w.b).arriving());
    CHECK(w.a->set_setting("timezone", "GMT0BST,M3.5.0/1,M10.5.0"));
    CHECK(rally(w)); w.run(1 * MIN); CHECK(same(w));
    Pair u;
    u.pa.time_server_works = u.pb.time_server_works = false; u.pa.chip = u.pb.chip = 0;
    u.power(true, true); u.run(10 * SEC);
    CHECK(u.a->utc() == 0 && u.a->quiet());
    CHECK(rally(u)); u.run(30 * SEC); CHECK(same(u) && sc(*u.b).arriving());
}

static void a_waiting_clock_asks_at_most_once_a_night() {
    Pair w; w.run(1 * MIN);
    size_t before = w.relay.seen.size();
    std::set<std::string> asked;
    for (int h = 0; h < 24 * 10; h++) for (int m = 0; m < 6; m++) { w.pa.ms += 10 * MIN - 5 * SEC; w.pb.ms += 10 * MIN - 5 * SEC; w.run(5 * SEC); }
    for (size_t i = before; i < w.relay.seen.size(); i++) {
        std::istringstream in(w.relay.seen[i]);
        std::string word, box, slot;
        if (in >> word >> box >> slot && word == "SEND" && slot[0] == 'm') asked.insert(slot);
    }
    const size_t sends = asked.size();
    CHECK(sends >= 7 && sends <= 14 && same(w));
}

static void it_keeps_going_for_a_year() {
    Pair w; w.run(20 * SEC);
    int last = 0;
    for (int i = 0; i < 800; i++) { w.pa.ms += 11 * HOUR; w.pb.ms += 11 * HOUR; w.run(1 * SEC); rally(w); w.run(90 * SEC); CHECK(holders(w) <= 1); last = sc(*w.a).count(); }
    CHECK(last > 700 && same(w) && sc(*w.a).throws().size() == SlowCatch::KEEP && sc(*w.a).throws().back().n == last);
    CHECK(w.pa.files[STATE].size() < 400 && w.pa.files.size() < 12);
}

// ---- Flying ----

// The hardest, most bent ones dip over the top for a moment.
static void every_throw_lands_and_stays_in_sight() {
    int tried = 0;
    float left = 480, right = 0, top = 320, bottom = 0, longest = 0;
    for (int n = 1; n <= 5; n++) for (int angle = 0; angle < 360; angle += 7) for (int speed : {230, 330, 480, 680}) for (int bend : {-180, -60, 0, 60, 180}) {
        Throw t = flick((int)(speed * cosf(angle / 57.3f)), (int)(speed * sinf(angle / 57.3f)), bend);
        t.n = n; t.x = 60 + angle; t.y = 100 + n * 25;
        const bool leaves = Flight::leaves(t);
        tried++;
        for (int kind = leaves ? 0 : 2; kind < (leaves ? 2 : 3); kind++) {
            Flight f = kind == 0 ? Flight::arriving(t) : kind == 1 ? Flight::to_kirby(t) : Flight::home((float)t.x, (float)t.y, (float)t.vx, (float)t.vy);
            for (int i = 0; i < 1200 && !f.over(); i++) {
                f.step();
                if (f.ms() < 400) continue;  // still coming in
                left = std::min(left, f.x); right = std::max(right, f.x);
                top = std::min(top, f.y); bottom = std::max(bottom, f.y);
            }
            CHECK(f.over());
            CHECK(kind == 1 || (f.x == Flight::HOOK_X && f.y == Flight::HOOK_Y));
            longest = std::max(longest, (float)f.ms());
        }
    }
    CHECK(tried > 3000 && left > -Flight::EDGE && right < 480 + Flight::EDGE && top > -45 && bottom <= Flight::FLOOR + 1 && longest < 9000);
    if (left <= -Flight::EDGE || right >= 480 + Flight::EDGE || top <= -45 || longest >= 9000) printf("  %d flights: x %.0f to %.0f, y %.0f to %.0f, %.0f ms\n", tried, left, right, top, bottom, longest);
}

static void it_arrives_the_way_it_left() {
    for (auto [vx, vy, bend] : {std::tuple{-420, -120, 0}, {300, -200, 90}, {-650, 40, -150}, {500, 100, 60}}) {
        const Throw t = flick(vx, vy, bend);
        Flight out = Flight::thrown(t);
        while (!out.gone() && out.ms() < Flight::LONGEST_MS) out.step();
        Flight in = Flight::arriving(t);
        CHECK(in.vx == out.vx && (vx < 0) == (in.x > 240) && (in.x > 480 || in.x < 0));  // out one side, in at the other
        CHECK(in.vy == out.vy && fabsf(in.y - out.y) < 24);
    }
    Flight up = Flight::arriving(flick(-60, -600));
    CHECK(up.y < 0 && up.vy > 0 && up.vx < 0);  // over the top comes down from the top
    CHECK(Flight::leaves(flick(-420, -120)) && !Flight::leaves(flick(0, -230)));  // a little toss comes straight back
}

static bool flung(std::vector<std::pair<int, int>> way, int each_ms, int hold_ms, int wait_ms, Throw &t) {
    Grip g;
    int64_t now = 1000;
    g.down(way[0].first, way[0].second, now);
    for (int64_t end = now + hold_ms; now < end;) g.move(way[0].first, way[0].second, now += 15);
    for (auto [x, y] : way) g.move(x, y, now += each_ms);
    for (int64_t end = now + wait_ms; now < end;) g.move(way.back().first, way.back().second, now += 15);
    return g.release(now + 5, t);
}

static void a_flick_is_not_a_swipe_a_tap_or_letting_go() {
    Throw t;
    const std::vector<std::pair<int, int>> left = {{404, 196}, {380, 190}, {340, 182}, {290, 172}, {230, 160}, {170, 148}};
    CHECK(!flung(left, 15, 0, 0, t));                      // straight off: a swipe between rooms
    CHECK(flung(left, 15, 250, 0, t) && t.vx < -300 && t.vy < 0 && t.vy > -200);
    CHECK(!flung(left, 15, 250, 200, t));                  // held still before letting go: put down
    CHECK(!flung({{404, 196}, {405, 197}}, 15, 40, 0, t));  // a tap
    CHECK(!flung({{404, 196}, {400, 196}, {396, 196}, {392, 196}, {388, 196}, {384, 196}}, 40, 250, 0, t));  // a slow drag
    // Pulling back first doesn't count against it.
    CHECK(flung({{404, 196}, {430, 200}, {450, 204}, {440, 202}, {380, 190}, {310, 176}, {240, 162}, {170, 148}}, 15, 250, 0, t) && t.vx < -400);
    Throw gentle, hard;
    CHECK(flung({{404, 196}, {390, 196}, {376, 196}, {362, 196}, {348, 196}, {334, 196}, {320, 196}, {306, 196}}, 15 * 2, 250, 0, gentle));
    CHECK(flung({{404, 196}, {344, 196}, {284, 196}, {224, 196}, {164, 196}, {104, 196}}, 15, 250, 0, hard));
    CHECK(hard.vx < 2 * gentle.vx && hard.vx >= -690 && gentle.bend == 0);
    Throw up, down;
    CHECK(flung({{404, 196}, {370, 196}, {330, 192}, {290, 180}, {256, 160}, {230, 132}, {212, 100}}, 15, 250, 0, up));
    CHECK(flung({{404, 100}, {370, 100}, {330, 104}, {290, 116}, {256, 136}, {230, 164}, {212, 196}}, 15, 250, 0, down));
    CHECK(up.bend > 30 && down.bend < -30);
}

// ---- The clock comes first ----

static void the_alarm_and_timer_ring_whatever_the_comet_does() {
    for (int trouble = 0; trouble < 3; trouble++) {
        Pair w(6); w.run(20 * SEC);
        w.a->alarm.hour = 7; w.a->alarm.minute = 0; w.a->alarm.on = true; w.a->alarm_changed(); w.run(3 * SEC);
        if (trouble == 1) w.pa.storage_works = false;
        if (trouble == 2) { w.run(11 * MIN); w.pa.files[STATE] = std::string(9000, '7'); w.power(true, false); }
        bool rang = false;
        for (int i = 0; i < 70 * 6 && !rang; i++) {  // someone is throwing it about all the while
            rally(w);
            w.a->feature_busy(true);
            for (int j = 0; j < 5; j++) sc(*w.a).hear(w.pa, *w.a, "1 -1", 0);
            w.run(10 * SEC);
            rang = w.a->ringing() == Ringing::Alarm;
        }
        CHECK(rang && w.a->hour() == 7);
        w.a->dismiss();
        w.a->timer.minutes = 1; w.a->timer.seconds = 0; w.a->timer.start(w.pa.ms);
        rally(w); w.run(62 * SEC); CHECK(w.a->ringing() == Ringing::Timer);
    }
}

std::vector<Test> slow_catch_tests() {
    return {T(a_throw_reaches_the_other_clock_as_it_was_thrown), T(there_is_never_a_second_comet_on_a_bad_relay_with_power_cuts),
            T(waiting_throws_leave_room_for_notes_and_a_full_outbox_only_delays_it), T(unknown_messages_do_not_block_the_rest),
            T(a_crash_loop_switches_features_off_but_not_the_clock), T(the_timer_survives_a_restart),
            T(both_throwing_at_once_is_one_throw), T(late_repeated_and_odd_messages_change_nothing), T(a_throw_can_wait_two_weeks),
            T(a_power_cut_at_any_point_keeps_one_comet), T(a_throw_that_vanished_is_told_again), T(a_clock_that_forgot_everything_asks),
            T(a_full_disk_refuses_the_throw_and_keeps_the_comet), T(pairing_afresh_leaves_one_comet), T(alone_it_stays_here_and_nothing_is_sent),
            T(time_and_time_zones_make_no_difference), T(a_waiting_clock_asks_at_most_once_a_night), T(it_keeps_going_for_a_year),
            T(every_throw_lands_and_stays_in_sight), T(it_arrives_the_way_it_left), T(a_flick_is_not_a_swipe_a_tap_or_letting_go),
            T(the_alarm_and_timer_ring_whatever_the_comet_does)};
}
