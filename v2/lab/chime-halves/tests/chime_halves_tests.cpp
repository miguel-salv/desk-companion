// Tests for the hourly chime, and for the feature layer it plugs into.
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <mutex>
#include <set>
#include "core/bells.h"
#include "core/chime_halves.h"
#include "core/voice.h"
#include "pair.h"
// The whole sound engine, kept apart so another test file may do the same.
namespace engine {
#include "audio/sound.cpp"
}

using On = ChimeHalves::On;
using Whose = ChimeHalves::Whose;
using Tune4 = std::array<int, 4>;
static ChimeHalves &ch(Brain &b) { return *(ChimeHalves *)b.features.find("chime"); }
static const char *const NEW_YORK = "EST5EDT,M3.2.0,M11.1.0", *const INDIA = "IST-5:30";

// Our two stars, from 0, whichever half is ours.
static void pick(FakePlatform &p, Brain &b, int first, int second) {
    const int at = ch(b).first_of_mine(b);
    ch(b).move(p, b, at, first);
    ch(b).move(p, b, at + 1, second);
}
static bool agree(Pair &w) { return ch(*w.a).tune(*w.a) == ch(*w.b).tune(*w.b); }
static int messages(Pair &w) {  // numbered ones that the relay was given
    int n = 0;
    for (const std::string &s : w.relay.seen) n += s.rfind("SEND ", 0) == 0 && s[s.find(' ', 5) + 1] == 'm';
    return n;
}
static bool settled(Pair &w) { return agree(w) && !ch(*w.a).waiting(*w.a) && !ch(*w.b).waiting(*w.b); }

// A clock that starts at this time and knows it at once.
struct Alone : World {
    Alone(int h, int mi, const char *tz = NEW_YORK, int mo = 7, int d = 1) : World(true, tz) {
        starts_at(2026, mo, d, h, mi);
        p.chip = p.real_utc;
        b.begin();
    }
    unsigned rung() { return ch(b).rung(); }
    unsigned rings_in(int64_t ms, int64_t step = 250) { const unsigned was = rung(); run(ms, step); return rung() - was; }
};

// ---- When it rings ----

static void it_rings_once_at_each_chosen_hour_and_never_at_night() {
    Alone w(0, 30);
    std::set<int> hours;
    for (int i = 0; i < 2 * 24 * 60; i++) {
        const unsigned n = w.rings_in(MIN);
        CHECK(n <= 1);
        if (!n) continue;
        CHECK(w.hhmm().substr(3) == "00" || w.hhmm().substr(3) == "01");
        hours.insert(w.b.hour());
    }
    CHECK(w.rung() == 20 && *hours.begin() == 9 && *hours.rbegin() == 18);  // 9 AM to 6 PM, twice
    ch(w.b).set_hours(w.p, 0xFFFFFFFF);  // the most anyone can ask for
    CHECK(w.rings_in(DAY) == 14 && ch(w.b).hours() == ChimeHalves::ALL_HOURS);
    ch(w.b).set_hours(w.p, ChimeHalves::NOON_AND_SIX); CHECK(w.rings_in(DAY) == 2);
    ch(w.b).set_hours(w.p, 0); CHECK(w.rings_in(DAY) == 0);
    for (int h = -1; h < 24; h++) CHECK(!ch(w.b).rings_at(h) && (h < 0 || DisplayPolicy::night(h) == (h < ChimeHalves::FIRST_HOUR || h > ChimeHalves::LAST_HOUR)));
}

static void it_rings_on_the_dot() {
    Alone w(9, 59);
    CHECK(w.rings_in(59 * SEC) == 0);
    CHECK(w.rings_in(2 * SEC) == 1);  // the pretend internet's time is up to a second behind
    Alone india(9, 59, INDIA);  // the hour there isn't the hour in UTC
    CHECK(india.rings_in(59 * SEC) == 0 && india.rings_in(2 * SEC) == 1);
}

static void switching_it_off() {
    Alone w(9, 30); w.run(SEC);
    ch(w.b).set_on(w.p, On::NotToday);
    CHECK(ch(w.b).on() == On::NotToday && ch(w.b).next(w.b) == "BACK\nTOMORROW");
    CHECK(w.rings_in(14 * HOUR) == 0);
    CHECK(w.rings_in(10 * HOUR + 40 * MIN) == 2);  // back by itself: 9 and 10 AM
    CHECK(ch(w.b).on() == On::Yes);
    ch(w.b).set_on(w.p, On::No);
    CHECK(w.rings_in(3 * DAY) == 0);
    w.p.chip = w.p.utc();
    Brain again(w.p, SCREEN_W, SCREEN_H, 160); again.begin();
    CHECK(ch(again).on() == On::No);
}

static void off_today_without_knowing_the_day_means_off() {
    World w; w.p.wifi_exists = false; w.b.begin(); w.run(5 * SEC);
    ch(w.b).set_on(w.p, On::NotToday);
    CHECK(ch(w.b).on() == On::No);
}

static void other_sounds_come_first() {
    { Alone w(8, 58); w.b.alarm.hour = 9; w.b.alarm.minute = 0; w.b.alarm.on = true; w.b.alarm_changed();
      CHECK(w.rings_in(5 * MIN) == 0 && w.b.ringing() == Ringing::Alarm);
      w.b.dismiss(); CHECK(w.rings_in(30 * MIN) == 0); }                                          // not afterwards either
    { Alone w(9, 58); w.b.timer.minutes = 5; w.b.timer.start(w.p.ms); CHECK(w.rings_in(4 * MIN) == 0); }  // it could be taken for the timer
    { Alone w(9, 58); w.b.timer.minutes = 1; w.b.timer.start(w.p.ms); CHECK(w.rings_in(4 * MIN) == 0 && w.b.ringing() == Ringing::Timer); }
    { Alone w(9, 58); ch(w.b).hold(true); CHECK(w.rings_in(3 * MIN) == 0); ch(w.b).hold(false); CHECK(w.rings_in(50 * MIN) == 0); CHECK(w.rings_in(10 * MIN) == 1); }
    { Alone w(9, 58); w.b.feature_busy(true); CHECK(w.rings_in(3 * MIN) == 0); }
    { Alone w(9, 58); w.run(118 * SEC); w.b.game.state = StarCatch::State::Playing; CHECK(w.rings_in(4 * SEC) == 0); }
}

static void an_unknown_time_is_silent() {
    World w; w.p.wifi_exists = false; w.b.begin(); w.run(DAY);
    CHECK(ch(w.b).rung() == 0 && ch(w.b).next(w.b) == "NO TIME\nYET");
    w.p.wifi_exists = true; w.run(3 * MIN);
    CHECK(ch(w.b).rung() == 0);  // it learned the time. It didn't pass an hour
    w.run(5 * HOUR); CHECK(ch(w.b).rung() > 0);
}

static void a_restart_over_the_hour_is_skipped() {
    for (int back_at : {1, 5, 60, 600}) {  // seconds after the hour
        Alone w(9, 59); w.run(50 * SEC);
        w.p.ms += (10 + back_at) * SEC;    // no power
        w.p.chip = w.p.utc();
        Brain b(w.p, SCREEN_W, SCREEN_H, 160); b.begin();
        for (int i = 0; i < 40 * 60 * 2; i++) { w.p.ms += 500; b.tick(); }
        CHECK(ch(b).rung() == 0);
        for (int i = 0; i < 20 * 60 * 2; i++) { w.p.ms += 500; b.tick(); }
        CHECK(ch(b).rung() == 1);
    }
}

static void a_time_jump_is_skipped() {
    // The time is put right every 6 hours. Each jump is applied there.
    for (int jump : {-7200, -3600, -61, -10, 10, 61, 3600, 7200}) {
        Alone w(8, 30); w.run(2 * MIN);
        const unsigned before = w.rung();
        int64_t was = w.b.utc(), last_hour = -1;
        w.p.real_utc += jump;
        for (int i = 0; i < 12 * 3600 * 2; i++) {
            const unsigned n = w.rung();
            w.run(500);
            const int64_t utc = w.b.utc();
            const bool jumped = std::llabs(utc - was) > 4;
            was = utc;
            if (jumped) CHECK(w.rung() == n);
            if (w.rung() == n) continue;
            CHECK(utc % 3600 <= 2 && utc / 3600 != last_hour);
            last_hour = utc / 3600;
        }
        CHECK(w.rung() > before);
    }
    // Small corrections either side of the hour: once, not twice.
    Alone w(9, 59); w.run(58 * SEC); CHECK(w.rung() == 0);
    w.run(3 * SEC); CHECK(w.rung() == 1);
    for (int by : {-3, 2, -2, 3}) { w.p.chip = w.p.utc() + by; w.b.clock.begin(w.p); w.run(4 * SEC); }
    CHECK(w.rung() == 1);
}

static void a_slow_loop_or_a_long_stall() {
    Alone w(9, 30);
    CHECK(w.rings_in(3 * HOUR, 1700) == 3);  // slow, but still passing each hour
    Alone stalled(9, 59); stalled.run(50 * SEC);
    CHECK(stalled.rings_in(30 * SEC, 30 * SEC) == 0);
}

static void changing_the_time_zone_is_not_passing_an_hour() {
    Alone w(9, 59);
    w.run(58 * SEC);
    w.b.set_setting("timezone", "CST6CDT,M3.2.0,M11.1.0");  // 8:59:58 there
    CHECK(w.rings_in(1 * SEC) == 0);
    CHECK(w.rings_in(3 * SEC) == 1);  // 9 AM there, properly
    w.b.set_setting("timezone", NEW_YORK);  // 10 AM again, in the same second or so
    CHECK(w.rings_in(30 * MIN) == 0);
    w.b.set_setting("timezone", INDIA);  // lands half an hour away
    CHECK(w.rings_in(5 * MIN) == 0);
}

static void the_clocks_changing() {
    // Lord Howe Island moves by half an hour. 2 AM is always night, so try a made-up zone that changes at 10 AM too.
    for (const char *tz : {"EST5EDT,M3.2.0,M11.1.0", "LHST-10:30LHDT-11,M10.1.0,M4.1.0", "AAA5BBB,M3.2.0/10,M11.1.0/10"}) {
        for (int month : {3, 11}) {
            Alone w(0, 5, tz, month, month == 3 ? 8 : 1);
            std::vector<int> hours;
            for (int i = 0; i < 25 * 60; i++) if (w.rings_in(MIN, 500)) hours.push_back(w.b.hour());
            const std::set<int> once(hours.begin(), hours.end());
            CHECK(hours.size() == (tz[0] == 'A' && month == 3 ? 8 : 10));  // 10 AM never came, and 11 AM was jumped to
            CHECK(once.size() == hours.size());
        }
    }
}

// ---- The notes ----

static void any_notes_sound_well_together() {
    for (int a = 0; a < 8; a++) for (int b = 0; b < a; b++) {
        const int steps = (int)lround(12 * log2((double)ChimeHalves::hz(a) / ChimeHalves::hz(b)));
        const int within = steps % 12;
        CHECK(steps > 0 && within != 1 && within != 6 && within != 11);  // nothing that grates
        CHECK(fabs(12 * log2((double)ChimeHalves::hz(a) / ChimeHalves::hz(b)) - steps) < 0.03);
    }
    // Clock towers everywhere use orders of so, do, re and mi, with so below. Only one can be spelled here.
    static const int famous[][4] = {{4, 2, 0, -5}, {0, 4, 2, -5}, {0, 2, 4, 0}, {4, 0, 2, -5}, {-5, 2, 4, 0}, {-5, 0, 2, 4}};
    int playable = 0;
    for (auto &f : famous) for (int n = 0; n < 4096; n++) {
        bool same = true;
        for (int i = 0; i < 4; i++) {
            const double steps = 12 * log2((double)ChimeHalves::hz(n >> i * 3 & 7) / ChimeHalves::hz(n & 7));
            same = same && lround(steps) == f[i] - f[0];
        }
        playable += same;
    }
    CHECK(playable == 1);  // only do re mi do, and only if two people pick it
}

static void kirby_fills_in_with_something_new_each_day() {
    Alone w(12, 0);
    std::set<Tune4> tunes;
    Tune4 last = {};
    for (int i = 0; i < 250; i++) {
        const Tune4 t = ch(w.b).tune(w.b);
        for (int h : t) CHECK(h >= 0 && h < 8);
        CHECK(t != last && t[0] != t[1] && t[2] != t[3] && std::abs(t[0] - t[1]) <= 3 && std::abs(t[2] - t[3]) <= 3);
        CHECK((t != Tune4{1, 2, 3, 1}));  // the one famous phrase that could be spelled
        tunes.insert(last = t);
        w.run(DAY, 30 * MIN);
    }
    CHECK(tunes.size() > 20);
    CHECK(ch(w.b).whose(w.b, 0) == Whose::Mine && ch(w.b).whose(w.b, 2) == Whose::Kirby && !ch(w.b).chosen());
    pick(w.p, w.b, 3, 5);
    for (int i = 0; i < 5; i++) { w.run(DAY, 60 * SEC); const Tune4 t = ch(w.b).tune(w.b); CHECK(t[0] == 3 && t[1] == 5); }  // ours stay put
}

static void only_your_own_stars_move() {
    Alone w(12, 0); w.run(SEC);
    const Tune4 t = ch(w.b).tune(w.b);
    ch(w.b).move(w.p, w.b, 2, 0); ch(w.b).move(w.p, w.b, 3, 7);
    ch(w.b).move(w.p, w.b, -1, 0); ch(w.b).move(w.p, w.b, 4, 0); ch(w.b).move(w.p, w.b, 0, 8); ch(w.b).move(w.p, w.b, 0, -1);
    CHECK(ch(w.b).tune(w.b) == t && !ch(w.b).chosen());
    ch(w.b).move(w.p, w.b, 1, t[1]);  // keeping what Kirby picked is a choice too
    CHECK(ch(w.b).tune(w.b) == t && ch(w.b).chosen());
}

// ---- Between the clocks ----

static void the_tune_is_the_same_on_both() {
    Pair w; w.run(5 * SEC);
    CHECK(agree(w) && ch(*w.a).first_of_mine(*w.a) == 0 && ch(*w.b).first_of_mine(*w.b) == 2);  // Kirby's, on both
    pick(w.pa, *w.a, 1, 6); w.run(20 * SEC);
    CHECK(settled(w));
    CHECK(ch(*w.b).whose(*w.b, 0) == Whose::Theirs && ch(*w.a).whose(*w.a, 2) == Whose::Kirby);
    CHECK(ch(*w.b).fresh(*w.b, 0) && ch(*w.b).fresh(*w.b, 1) && ch(*w.b).news(*w.b) == "NEW NOTES");
    ch(*w.b).heard(w.pb);
    ch(*w.a).move(w.pa, *w.a, 1, 5); w.run(20 * SEC);
    CHECK(!ch(*w.b).fresh(*w.b, 0) && ch(*w.b).fresh(*w.b, 1));  // only the one that moved
    CHECK(w.b->pal.toast().empty() && w.b->pal.chimes() == 0);   // no banner, no sound, no light
}

static void both_change_at_once() {
    Pair w; w.run(5 * SEC);
    for (int i = 0; i < 30; i++) {
        pick(w.pa, *w.a, i % 8, i * 3 % 8);
        pick(w.pb, *w.b, i * 5 % 8, i * 7 % 8);
        w.run(i % 3 * SEC);
    }
    w.run(MIN);
    CHECK(settled(w));
    const Tune4 want = {29 % 8, 29 * 3 % 8, 29 * 5 % 8, 29 * 7 % 8};
    CHECK(ch(*w.a).tune(*w.a) == want);
}

static void trying_things_out_sends_one_message() {
    Pair w; w.run(5 * SEC);
    pick(w.pa, *w.a, 2, 2); w.run(20 * SEC);
    const int before = messages(w);
    auto sends = [&] { return messages(w) - before; };
    for (int i = 0; i < 40; i++) { pick(w.pa, *w.a, i % 8, 7 - i % 8); w.run(500); }
    w.run(20 * SEC);
    CHECK(settled(w) && sends() == 1);
    ch(*w.a).move(w.pa, *w.a, 0, 3); ch(*w.a).move(w.pa, *w.a, 0, 7); w.run(20 * SEC);  // and back again
    CHECK(sends() == 1);
}

static void the_other_clock_is_off_for_a_month() {
    Pair w; w.run(5 * SEC);
    pick(w.pb, *w.b, 4, 6); w.run(20 * SEC);
    for (int day = 0; day < 30; day++) {
        pick(w.pa, *w.a, day % 8, 3);
        w.run(MIN, true, false);
        w.pa.ms += DAY; w.pb.ms += DAY;
        CHECK(w.a->pal.link.outbox().size() <= 1);
        const Tune4 t = ch(*w.a).tune(*w.a);
        CHECK(t[2] == 4 && t[3] == 6);  // theirs still plays
    }
    CHECK(ch(*w.a).waiting(*w.a));
    w.run(5 * MIN);
    CHECK(settled(w) && ch(*w.b).tune(*w.b)[0] == 29 % 8);
}

static void power_cuts_and_a_bad_relay() {
    Pair w; w.relay.lose = w.relay.repeat = w.relay.shuffle = true;
    srand(4);
    for (int i = 0; i < 120; i++) {
        if (rand() % 2) pick(w.pa, *w.a, rand() % 8, rand() % 8);
        if (rand() % 2) pick(w.pb, *w.b, rand() % 8, rand() % 8);
        w.run(rand() % 40 * 250);
        const int cut = rand() % 4;
        if (cut) w.power(cut & 1, cut & 2);
    }
    pick(w.pa, *w.a, 1, 2); pick(w.pb, *w.b, 3, 4);
    w.run(5 * SEC); w.relay.lose = false; w.run(15 * MIN);
    CHECK(settled(w));
    CHECK((ch(*w.a).tune(*w.a) == Tune4{1, 2, 3, 4}));
}

static void storage_full() {
    Pair w; w.run(5 * SEC);
    pick(w.pa, *w.a, 1, 2); w.run(20 * SEC); CHECK(settled(w));
    w.pa.storage_works = false;
    pick(w.pa, *w.a, 5, 6); w.run(MIN);
    CHECK(!ch(*w.a).saved() && ch(*w.a).waiting(*w.a));
    CHECK(ch(*w.a).tune(*w.a)[0] == 5 && ch(*w.b).tune(*w.b)[0] == 1);  // not sent, as a power cut would lose it here
    w.power(true, false); w.run(20 * SEC);
    CHECK(agree(w) && ch(*w.a).tune(*w.a)[0] == 1);
    pick(w.pa, *w.a, 5, 6); w.run(20 * SEC);
    w.pa.storage_works = true; w.run(3 * MIN);
    CHECK(settled(w) && ch(*w.a).saved() && ch(*w.b).tune(*w.b)[0] == 5);
}

static void a_lost_message_is_noticed() {
    Pair w; w.run(5 * SEC);
    pick(w.pa, *w.a, 1, 2); pick(w.pb, *w.b, 3, 4); w.run(20 * SEC); CHECK(settled(w));
    // The other clock loses what it was told, as if the power went at just the wrong moment.
    ch(*w.b).hear(w.pb, *w.b, "7 7", 0);
    CHECK(!agree(w));
    pick(w.pb, *w.b, 3, 5); w.run(30 * SEC);  // its next change says what it thinks ours is
    CHECK(settled(w) && (ch(*w.a).tune(*w.a) == Tune4{1, 2, 3, 5}));
    const int sent = messages(w);
    w.run(5 * MIN);
    CHECK(messages(w) == sent);  // and they don't go on answering each other
}

static void strange_messages_do_no_harm() {
    Pair w; w.run(5 * SEC);
    pick(w.pb, *w.b, 3, 4); w.run(20 * SEC);
    ChimeHalves &c = ch(*w.a);
    const Tune4 t = c.tune(*w.a);
    for (const char *s : {"", " ", "x", "3", "8 1", "-1 2", "1 99999999999999", "3 x", "\n\n", "nan nan"}) c.hear(w.pa, *w.a, s, 0);
    CHECK(c.tune(*w.a) == t);
    c.hear(w.pa, *w.a, "5 6", 0); CHECK(c.tune(*w.a)[2] == 5);                            // an older version that says less
    c.hear(w.pa, *w.a, "6 5 -1 -1 7 8 something new", 0); CHECK(c.tune(*w.a)[2] == 6);    // a newer one that says more
    c.heard(w.pa);
    c.hear(w.pa, *w.a, "6 5 -1 -1", 0); CHECK(c.news(*w.a).empty());                      // the same again is not news
    w.pa.files["f-chime-state"] = "1 9 9 junk"; w.power(true, false); w.run(SEC);
    for (int h : ch(*w.a).tune(*w.a)) CHECK(h >= 0 && h < 8);
}

static void pairing_afresh() {
    Pair w; w.run(5 * SEC);
    pick(w.pa, *w.a, 1, 2); pick(w.pb, *w.b, 3, 4); w.run(20 * SEC); CHECK(settled(w));
    const std::string code = w.b->pair_new();  // the other way round this time
    CHECK(ch(*w.b).whose(*w.b, 2) == Whose::Kirby && ch(*w.b).chosen());
    CHECK(w.a->pair_with(code)); w.run(30 * SEC);
    CHECK(settled(w) && (ch(*w.a).tune(*w.a) == Tune4{3, 4, 1, 2}));
}

static void a_message_at_night_waits_for_a_chime() {
    Pair w(22); w.run(5 * SEC);
    pick(w.pa, *w.a, 1, 2); w.run(3 * MIN);
    CHECK(ch(*w.b).fresh(*w.b, 0) && w.b->display() == DisplayMode::Night && ch(*w.b).rung() == 0);
    for (int i = 0; i < 12 * 60 && !ch(*w.b).rung(); i++) w.run(MIN);
    CHECK(w.b->hour() == 9 && ch(*w.b).fresh(*w.b, 0));  // the screen clears it, once it has sounded
}

static void the_clock_keeps_working_whatever_the_chime_does() {
    Alone w(6, 50); w.p.saves_left = 0;  // a full disk, and someone who won't leave it alone
    w.b.alarm.hour = 7; w.b.alarm.minute = 0; w.b.alarm.on = true; w.b.alarm_changed();
    ch(w.b).set_hours(w.p, ChimeHalves::ALL_HOURS);
    auto until = [&](Ringing what, int64_t ms) {
        for (int64_t t = 0; t < ms && w.b.ringing() == Ringing::No; t += 250) {
            ch(w.b).move(w.p, w.b, (int)(t / 250 % 2), (int)(t / 250 % 8));
            if (t % 5000 == 0) { ch(w.b).debug(w.p, w.b, "ring"); ch(w.b).hear(w.p, w.b, "1 2 3 4", 0); }
            w.run(250, 250);
        }
        CHECK(w.b.ringing() == what);
        w.b.dismiss();
    };
    until(Ringing::Alarm, 11 * MIN);
    CHECK(w.hhmm() == "07:00");
    w.b.timer.minutes = 1; w.b.timer.seconds = 0; w.b.timer.start(w.p.ms);
    until(Ringing::Timer, 61 * SEC);
}

static void how_much_it_saves() {
    Alone w(12, 0);
    struct Count : FakePlatform { int saves = 0; bool saveFile(const std::string &n, const std::string &d) override { saves += n == "f-chime-state"; return FakePlatform::saveFile(n, d); } } p;
    p.texts = w.p.texts; p.real_utc = w.p.real_utc; p.chip = p.real_utc;
    Brain b(p, SCREEN_W, SCREEN_H, 160); b.begin();
    auto run = [&](int64_t ms, int64_t step) { for (int64_t t = 0; t < ms; t += step) { p.ms += step; b.tick(); } };
    run(7 * DAY, 1000);
    CHECK(p.saves == 0 && ch(b).rung() > 60);  // chiming alone writes nothing
    for (int i = 0; i < 50; i++) { ch(b).move(p, b, 0, i % 8); run(200, 200); }
    run(MIN, 500);
    CHECK(p.saves == 1 && p.files["f-chime-state"].size() < 64);
}

// ---- The sound ----

struct Heard { std::vector<int16_t> s; int peak = 0, step = 0; };
static void measure(Heard &h) {
    for (size_t i = 0; i < h.s.size(); i++) {
        h.peak = std::max(h.peak, std::abs((int)h.s[i]));
        if (i) h.step = std::max(h.step, std::abs(h.s[i] - h.s[i - 1]));
    }
}
static Heard listen(Bells &b, int samples, bool others = false) {
    Heard h; h.s.resize((size_t)samples);
    for (int at = 0; at < samples; at += 240) b.mix(&h.s[(size_t)at], std::min(240, samples - at), others);
    measure(h);
    return h;
}
// The steepest a sine can be: its height, times how far it turns in one sample. Anything steeper is a click.
static double steepest(double peak, double hz) { return peak * 6.2832 * hz / Bells::RATE; }

static void it_never_clips_and_never_clicks() {
    int loudest[3] = {};
    for (int loud = 0; loud < 3; loud++) {
        for (int n = 0; n < 4096; n += loud == 2 ? 1 : 7) {
            uint16_t hz[4];
            int top = 0;
            for (int i = 0; i < 4; i++) top = std::max(top, (int)(hz[i] = (uint16_t)ChimeHalves::hz(n >> i * 3 & 7)));
            Bells b; b.play(hz, 4, loud);
            const Heard h = listen(b, Bells::RATE * 3);
            loudest[loud] = std::max(loudest[loud], h.peak);
            CHECK(h.peak < 32767);
            CHECK(h.step < steepest(h.peak, top) * 1.7);          // its overtones make it a little steeper
            CHECK(std::abs(h.s[0]) < 20 && h.s.back() == 0 && !b.ringing());
        }
    }
    printf("       loudest sample: soft %d, medium %d, loud %d of 32767\n", loudest[0], loudest[1], loudest[2]);
    CHECK(loudest[0] < 4096 && loudest[2] < 16384);
}

static void it_dies_away_without_a_click_whenever_it_is_cut() {
    const uint16_t hz[4] = {494, 1319, 880, 1175}, one = 740;
    for (int at = 100; at < 60000; at += 977) {
        for (int how = 0; how < 3; how++) {
            Bells b; b.play(hz, 4, 2);
            Heard h = listen(b, at);
            if (how == 0) b.stop();
            if (how == 1) b.play(&one, 1, 2);
            const Heard after = listen(b, Bells::RATE * 2, how == 2);
            if (how != 1) for (size_t i = (size_t)Bells::RATE * 30 / 1000; i < after.s.size(); i++) if (after.s[i]) { CHECK(!"still ringing"); break; }
            h.s.insert(h.s.end(), after.s.begin(), after.s.end());
            h.peak = h.step = 0;
            measure(h);
            CHECK(h.step < steepest(h.peak, 1319) * 1.7);
        }
    }
}

static void a_restless_finger_makes_no_click() {
    Bells b; Heard all;
    for (int i = 0; i < 400; i++) {
        const uint16_t hz = (uint16_t)ChimeHalves::hz(i * 5 % 8);
        b.play(&hz, 1, 2);
        const Heard h = listen(b, 110 * (1 + i % 9));  // a new note every 5 to 45 ms
        all.s.insert(all.s.end(), h.s.begin(), h.s.end());
    }
    measure(all);
    CHECK(all.peak > 1000 && all.peak < 20000 && all.step < steepest(all.peak, 1319) * 1.7);
}

static std::vector<int16_t> engine_run(int ms) {
    std::vector<int16_t> s((size_t)(ms * 22050 / 1000));
    for (size_t at = 0; at < s.size(); at += 110) engine::sound_fill(&s[at], (int)std::min<size_t>(110, s.size() - at));
    return s;
}
static int loudness(const std::vector<int16_t> &s) { int p = 0; for (int16_t v : s) p = std::max(p, std::abs((int)v)); return p; }

static void it_gives_way_to_every_other_sound() {
    using namespace engine;
    const uint16_t hz[4] = {494, 587, 740, 880};
    engine_run(3000);
    sound_play(Sfx::Click); sound_bells(hz, 4, 0);      // after a button's click it starts
    engine_run(100); CHECK(loudness(engine_run(200)) > 500);

    sound_loop(Tune::Alarm); engine_run(40);            // the alarm: gone in a moment, and the alarm sounds as ever
    CHECK(!bells.ringing() && loudness(engine_run(300)) > 5000);
    sound_bells(hz, 4, 0); engine_run(400); CHECK(!bells.ringing());  // it can't start over the alarm, and doesn't wait for it to end
    sound_loop(Tune::None); engine_run(1500); CHECK(loudness(engine_run(500)) == 0);

    sound_bells(hz, 4, 0); engine_run(500);
    sound_hush(true); engine_run(40);                   // recording
    CHECK(loudness(engine_run(500)) == 0);
    sound_bells(hz, 4, 0); CHECK(loudness(engine_run(500)) == 0);
    sound_hush(false); CHECK(loudness(engine_run(500)) == 0);

    sound_voice(::Voice(11025, 1000)); engine_run(100); // a voice note is heard untouched
    sound_bells(hz, 4, 2);
    const auto v = engine_run(500);
    CHECK(std::all_of(v.begin(), v.end(), [](int16_t x) { return x == 1000; }));
    sound_voice_stop(); engine_run(500);
    CHECK(loudness(engine_run(500)) == 0);
}

// ---- The feature layer, as in the shared starting copy ----

static void a_feature_leaves_room_for_notes() {
    Pair w; w.run(5 * SEC);
    for (int i = 0; i < 40; i++) w.a->features.send(w.pa, *w.a, ch(*w.a), "3 4");
    CHECK(w.a->pal.link.outbox().size() == Link::MAX_WAITING - Features::LEAVE_FREE);
    pick(w.pa, *w.a, 5, 6);  // has to wait its turn
    CHECK(w.a->send_note("still room"));
    w.run(5 * MIN);
    CHECK(settled(w) && w.read_b.size() == 1 && ch(*w.b).tune(*w.b)[0] == 5);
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

std::vector<Test> chime_tests() {
    return {T(it_rings_once_at_each_chosen_hour_and_never_at_night),
            T(it_rings_on_the_dot),
            T(switching_it_off),
            T(off_today_without_knowing_the_day_means_off),
            T(other_sounds_come_first),
            T(an_unknown_time_is_silent),
            T(a_restart_over_the_hour_is_skipped),
            T(a_time_jump_is_skipped),
            T(a_slow_loop_or_a_long_stall),
            T(changing_the_time_zone_is_not_passing_an_hour),
            T(the_clocks_changing),
            T(any_notes_sound_well_together),
            T(kirby_fills_in_with_something_new_each_day),
            T(only_your_own_stars_move),
            T(the_tune_is_the_same_on_both),
            T(both_change_at_once),
            T(trying_things_out_sends_one_message),
            T(the_other_clock_is_off_for_a_month),
            T(power_cuts_and_a_bad_relay),
            T(storage_full),
            T(a_lost_message_is_noticed),
            T(strange_messages_do_no_harm),
            T(pairing_afresh),
            T(a_message_at_night_waits_for_a_chime),
            T(the_clock_keeps_working_whatever_the_chime_does),
            T(how_much_it_saves),
            T(it_never_clips_and_never_clicks),
            T(it_dies_away_without_a_click_whenever_it_is_cut),
            T(a_restless_finger_makes_no_click),
            T(it_gives_way_to_every_other_sound),
            T(a_feature_leaves_room_for_notes),
            T(unknown_messages_do_not_block_the_rest),
            T(a_crash_loop_switches_features_off_but_not_the_clock),
            T(the_timer_survives_a_restart)};
}
