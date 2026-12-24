// Tests for Tomorrow Card, and for the feature layer it plugs into.
#include "core/dates.h"
#include "core/tomorrow_card.h"
#include "pair.h"

using Did = TomorrowCard::Did;
static TomorrowCard &card(Brain &b) { return *(TomorrowCard *)b.features.find("card"); }
static int coming(Brain &b) { return b.alarm.coming(b.utc()); }
static Did choose(FakePlatform &p, Brain &b, int at) { return card(b).choose(p, b, coming(b), at); }
static constexpr int at(int h, int m = 0) { return h * 60 + m; }

// A clock with the usual alarm at 7:00, starting at this moment.
struct Evening : World {
    std::unique_ptr<Brain> now;
    explicit Evening(int hour = 21, int minute = 0, int day = 1, int month = 7, const char *tz = "EST5EDT,M3.2.0,M11.1.0") : World(true, tz) {
        starts_at(2026, month, day, hour, minute);
        restart();
        now->alarm.on = true;
        now->alarm_changed();
        pass(5 * SEC);
    }
    Brain &c() { return *now; }
    void restart() { p.chip = p.utc(); now = std::make_unique<Brain>(p, SCREEN_W, SCREEN_H, 160); now->begin(); }
    // Every ring within this long, as "2 09:00" (day of the month and time).
    std::vector<std::string> pass(int64_t ms, int64_t step = 5 * SEC) {
        std::vector<std::string> rang;
        for (const int64_t end = p.ms + ms; p.ms < end;) {
            p.ms += step;
            now->tick();
            if (now->ringing() != Ringing::Alarm) continue;
            struct tm t;
            now->local_time(t);
            char s[16];
            snprintf(s, sizeof s, "%d %02d:%02d", t.tm_mday, t.tm_hour, t.tm_min);
            rang.push_back(s);
            now->dismiss();
        }
        return rang;
    }
};
using Rings = std::vector<std::string>;

// ---- The alarm comes first ----

static void ignoring_the_card_changes_nothing() {
    Evening w;
    CHECK(card_out(w.c()) && alarm_corner(w.c()) == "7:00 AM" && alarm_night(w.c()) == "ALARM 7:00 AM");
    CHECK((w.pass(4 * DAY, 20 * SEC) == Rings{"2 07:00", "3 07:00", "4 07:00", "5 07:00"}));
}

static void a_choice_is_for_one_morning_only() {
    Evening later; CHECK(choose(later.p, later.c(), at(9)) == Did::Ok);
    CHECK(alarm_corner(later.c()) == "9:00 AM" && alarm_line(later.c()) == "TOMORROW 9:00 AM, JUST ONCE" && alarm_night(later.c()) == "ALARM 9:00 AM, JUST ONCE");
    CHECK((later.pass(3 * DAY, 20 * SEC) == Rings{"2 09:00", "3 07:00", "4 07:00"}));
    Evening early; choose(early.p, early.c(), at(5, 30));
    CHECK((early.pass(2 * DAY, 20 * SEC) == Rings{"2 05:30", "3 07:00"}));
    Evening none; choose(none.p, none.c(), Alarm::NONE);
    CHECK(alarm_corner(none.c()) == "NO ALARM" && alarm_night(none.c()) == "NO ALARM UNTIL FRI 7:00 AM");
    CHECK((none.pass(3 * DAY, 20 * SEC) == Rings{"3 07:00", "4 07:00"}));
    Evening off; off.c().alarm.on = false; off.c().alarm_changed();
    CHECK(alarm_night(off.c()).empty() && alarm_line(off.c()) == "NO ALARM SET");
    choose(off.p, off.c(), at(8)); CHECK(alarm_corner(off.c()) == "8:00 AM");
    CHECK((off.pass(3 * DAY, 20 * SEC) == Rings{"2 08:00"}));
}

static void it_survives_restarts() {
    Evening w; choose(w.p, w.c(), at(9)); w.restart();  // at once: nothing waits to be saved
    w.pass(5 * SEC); CHECK(alarm_corner(w.c()) == "9:00 AM");
    CHECK(w.pass(12 * HOUR - 10 * MIN).empty());
    w.p.ms += 14 * MIN; w.restart();  // the power was off at 9:00
    CHECK(w.pass(1 * MIN).size() == 1);
    w.restart(); CHECK(w.pass(10 * MIN).empty());
    Evening none; choose(none.p, none.c(), Alarm::NONE); none.pass(9 * HOUR + 59 * MIN);
    none.p.ms += 4 * MIN; none.restart(); CHECK(none.pass(20 * MIN).empty());  // the usual one isn't "late"
}

// Whatever was being saved when the power went, the next alarm is the old one or the new one.
static void a_power_cut_at_any_point_leaves_an_alarm() {
    for (int kind = 0; kind < 4; kind++) for (int n = 0; n < 14; n++) {
        Evening w;
        if (kind > 1) choose(w.p, w.c(), at(9));
        const int before = w.c().alarm.at(coming(w.c()));
        w.p.writes_left = n;
        if (kind == 0) choose(w.p, w.c(), at(8, 15));
        if (kind == 1) card(w.c()).every(w.p, w.c(), 4, at(8, 15));
        if (kind == 2) choose(w.p, w.c(), Alarm::USUAL);
        if (kind == 3) { w.c().alarm.minute = 45; w.c().alarm_changed(); }
        const int shown = w.c().alarm.at(coming(w.c()));
        w.pass(kind == 3 ? 3 * SEC : 0);
        w.p.writes_left = -1;
        w.restart();
        w.pass(5 * SEC);
        const int after = w.c().alarm.at(coming(w.c()));
        CHECK(after == before || after == shown || (kind == 3 && after == at(7)));
        if (kind < 3) CHECK(after == shown);  // what the card said is what was kept
        CHECK(w.pass(13 * HOUR).size() == 1);
    }
}

static void a_full_disk_refuses_and_says_so() {
    Evening w; w.p.writes_left = 0; w.p.storage_works = false;
    CHECK(choose(w.p, w.c(), Alarm::NONE) == Did::NotSaved && card(w.c()).every(w.p, w.c(), 4, at(10)) == Did::NotSaved);
    CHECK(!card(w.c()).share(w.p, true) && !card(w.c()).sharing());
    CHECK(alarm_corner(w.c()) == "7:00 AM");
    CHECK((w.pass(2 * DAY, 20 * SEC) == Rings{"2 07:00", "3 07:00"}));
}

static void only_the_files_being_full_does_not_matter() {
    Evening w; w.p.storage_works = false;
    CHECK(choose(w.p, w.c(), at(9)) == Did::Ok); w.restart();
    CHECK((w.pass(2 * DAY, 20 * SEC) == Rings{"2 09:00", "3 07:00"}));
}

static void nonsense_in_storage_means_the_usual() {
    for (const int32_t v : {-1, 1, 2047, 2147483647, (int32_t)0x80000000, 20636 * 2048 + 1500}) {
        Evening w; w.pass(5 * SEC); w.p.ints["alarm_once"] = v; w.p.texts["alarm_week"] = "9999 x"; w.restart();
        CHECK((w.pass(1 * DAY, 20 * SEC) == Rings{"2 07:00"}));
    }
    Alarm a;
    for (const char *s : {"", "1 2 3", "-3 0 0 0 0 0 0", "0 0 0 0 0 0 1440", "a b c d e f g"}) { a.unpack_week(s); for (int d : a.week) CHECK(d == Alarm::USUAL); }
    a.unpack_week("-1 -2 0 1439 540 -2 -1"); CHECK(a.pack_week() == "-1 -2 0 1439 540 -2 -1");
}

static void an_unknown_time_leaves_the_usual() {
    World w; w.p.wifi_exists = false; w.p.ints = {{"alarm_on", 1}, {"alarm_hour", 7}}; w.starts_at(2026, 7, 1, 21, 0);
    w.b.begin(); w.run(1 * MIN);
    CHECK(card(w.b).choose(w.p, w.b, 0, Alarm::NONE) == Did::NoTime && !card_out(w.b));
    CHECK(alarm_corner(w.b) == "7:00 AM" && w.b.features.find("card")->news(w.b) == "7:00 AM" && card(w.b).theirs(w.b).empty());
    w.p.wifi_exists = true;
    w.run(9 * HOUR + 58 * MIN); CHECK(w.b.ringing() == Ringing::No);
    w.run(2 * MIN); CHECK(w.b.ringing() == Ringing::Alarm);
}

static void a_crash_loop_switches_features_off_but_not_the_choice() {
    Evening w; choose(w.p, w.c(), at(6));
    for (int i = 0; i < 6; i++) { w.restart(); CHECK(!w.c().features.off()); }  // only unplugged
    w.p.after_crash = true;
    for (int i = 0; i < 4; i++) w.restart();
    CHECK(w.c().features.off() && alarm_corner(w.c()) == "6:00 AM");
    CHECK((w.pass(2 * DAY, 20 * SEC) == Rings{"2 06:00", "3 07:00"}));
    w.c().features.try_again(w.p, w.c()); CHECK(!w.c().features.off());
    w.pass(100 * SEC); CHECK(w.p.loadInt("feat_starts", -1) == 0);
}

// ---- Which morning ----

static void after_midnight_it_is_about_today() {
    Evening w(23, 50); const int day = coming(w.c());
    CHECK(alarm_line(w.c()) == "TOMORROW 7:00 AM");
    w.pass(20 * MIN);
    CHECK(coming(w.c()) == day && alarm_line(w.c()) == "TODAY 7:00 AM");
    CHECK(card(w.c()).choose(w.p, w.c(), day, at(8)) == Did::Ok);  // opened before midnight, tapped after
    CHECK((w.pass(2 * DAY, 20 * SEC) == Rings{"2 08:00", "3 07:00"}));
    Evening up(5, 0); choose(up.p, up.c(), Alarm::NONE);  // awake early: skip today's
    CHECK((up.pass(2 * DAY, 20 * SEC) == Rings{"2 07:00"}));
}

static void a_card_left_open_cannot_change_the_wrong_day() {
    Evening w(6, 59); const int day = coming(w.c());
    CHECK((w.pass(2 * MIN) == Rings{"1 07:00"}));
    CHECK(card(w.c()).choose(w.p, w.c(), day, Alarm::NONE) == Did::NewDay);
    CHECK(coming(w.c()) == day + 1 && (w.pass(1 * DAY, 20 * SEC) == Rings{"2 07:00"}));
}

static void a_time_that_has_gone_is_refused() {
    Evening w(1, 0); choose(w.p, w.c(), at(9)); w.pass(7 * HOUR);  // 8:00, waiting for 9:00
    CHECK(choose(w.p, w.c(), Alarm::USUAL) == Did::Gone && choose(w.p, w.c(), at(7, 59)) == Did::Gone);
    CHECK(alarm_corner(w.c()) == "9:00 AM");
    CHECK(choose(w.p, w.c(), Alarm::NONE) == Did::Ok && choose(w.p, w.c(), at(9)) == Did::Ok);  // a slip can be put right
    CHECK((w.pass(1 * DAY, 20 * SEC) == Rings{"1 09:00", "2 07:00"}));
}

static void minds_can_change() {
    Evening w;
    for (int i = 0; i < 40; i++) for (int t : {at(9), (int)Alarm::NONE, at(5), (int)Alarm::USUAL}) { CHECK(choose(w.p, w.c(), t) == Did::Ok); w.pass(5 * SEC); }
    CHECK(w.c().alarm.once.day == 0);
    choose(w.p, w.c(), at(7)); CHECK(w.c().alarm.once.day == 0);  // the usual time is the usual
    CHECK((w.pass(1 * DAY, 20 * SEC) == Rings{"2 07:00"}));
}

static void clocks_going_forward_and_back() {
    // 8 Mar 2026: 2:00 becomes 3:00. 1 Nov: 1:00 to 2:00 happens twice.
    Evening forward(21, 0, 7, 3); choose(forward.p, forward.c(), at(9));
    CHECK((forward.pass(2 * DAY, 20 * SEC) == Rings{"8 09:00", "9 07:00"}));
    Evening gap(21, 0, 7, 3); choose(gap.p, gap.c(), at(2, 30)); CHECK(gap.pass(1 * DAY).size() == 1);
    Evening back(21, 0, 31, 10); choose(back.p, back.c(), at(5, 30));
    CHECK((back.pass(2 * DAY, 20 * SEC) == Rings{"1 05:30", "2 07:00"}));
    Evening twice(21, 0, 31, 10); choose(twice.p, twice.c(), at(1, 30)); CHECK(twice.pass(1 * DAY).size() == 1);
}

static void a_new_time_zone_keeps_the_choice() {
    for (const char *tz : {"PST8PDT,M3.2.0,M11.1.0", "GMT0BST,M3.5.0/1,M10.5.0", "<+0530>-5:30", "<+13>-13"}) {
        Evening w; choose(w.p, w.c(), at(9)); w.pass(5 * SEC);
        CHECK(w.c().set_setting("timezone", tz)); w.pass(5 * SEC);
        const Alarm::Next n = w.c().alarm.next(w.c().utc());
        const Rings r = w.pass(3 * DAY, 20 * SEC);
        const int day = n.day - day_number(2026, 7, 1) + 1;  // it may already be the 2nd there, before or after 9:00
        CHECK(n.at == (day == 2 ? at(9) : at(7)) && !r.empty() && r[0] == std::to_string(day) + (day == 2 ? " 09:00" : " 07:00"));
        for (size_t i = 1; i < r.size(); i++) CHECK(r[i].substr(2) == "07:00" && r[i] != r[i - 1]);
        CHECK(r.size() >= 2);
    }
    Evening set(7, 30); CHECK(set.c().set_setting("timezone", "PST8PDT,M3.2.0,M11.1.0"));  // 4:30 there
    CHECK((set.pass(4 * HOUR) == Rings{"1 07:00"}));  // as v2 does
}

static void a_wrong_time_put_right_keeps_the_choice() {
    Evening w; choose(w.p, w.c(), at(9));
    w.p.chip = w.p.utc() - 100 * 86400; w.p.wifi_exists = false;  // the clock chip lost 100 days
    w.now = std::make_unique<Brain>(w.p, SCREEN_W, SCREEN_H, 160); w.now->begin(); w.pass(5 * MIN);
    CHECK(alarm_corner(w.c()) == "7:00 AM");
    w.p.wifi_exists = true;
    CHECK((w.pass(2 * DAY, 20 * SEC) == Rings{"2 09:00", "3 07:00"}));
}

// ---- Weekdays, and the alarm page ----

static void a_weekday_can_have_its_own_time() {
    Evening w(21, 0, 3);  // Friday 3 July 2026
    choose(w.p, w.c(), at(9)); CHECK(card(w.c()).every(w.p, w.c(), 6, at(9)) == Did::Ok);
    CHECK(w.c().alarm.once.day == 0 && alarm_line(w.c()) == "TOMORROW 9:00 AM");
    card(w.c()).every(w.p, w.c(), 0, Alarm::NONE); w.restart();
    CHECK((w.pass(9 * DAY, 20 * SEC) == Rings{"4 09:00", "6 07:00", "7 07:00", "8 07:00", "9 07:00", "10 07:00", "11 09:00"}));
    CHECK(alarm_night(w.c()) == "ALARM 7:00 AM");
    choose(w.p, w.c(), at(8)); CHECK((w.pass(6 * DAY, 20 * SEC) == Rings{"13 08:00", "14 07:00", "15 07:00", "16 07:00", "17 07:00", "18 09:00"}));
    CHECK(alarm_night(w.c()) == "NO ALARM UNTIL MON 7:00 AM");
    card(w.c()).every(w.p, w.c(), 0, Alarm::USUAL); card(w.c()).every(w.p, w.c(), 6, at(7));
    CHECK(w.c().alarm.pack_week() == "-2 -2 -2 -2 -2 -2 -2");
}

static void a_weekday_time_that_has_gone_does_not_ring() {
    Evening w(8, 5, 2); // Thursday, after the alarm
    card(w.c()).every(w.p, w.c(), 4, at(8)); CHECK(w.pass(1 * HOUR).empty());
    Alarm a; a.on = true;  // changed in the very second it is due
    const int day = day_number(2026, 7, 2); const int64_t seven = Alarm::when(day, at(7));
    a.changed(seven - 60); a.set_week(4, at(6, 59), seven); CHECK(a.check(seven));
}

// Whatever is done on the alarm page is what happens next, as in v2.
static void the_alarm_page_always_wins() {
    auto by_hand = [](Evening &w, int h, bool on) { w.c().alarm.hour = h; w.c().alarm.on = on; w.c().alarm_changed(); };
    Evening w; choose(w.p, w.c(), Alarm::NONE); by_hand(w, 6, true);
    CHECK((w.pass(1 * DAY, 20 * SEC) == Rings{"2 06:00"}));
    Evening off; choose(off.p, off.c(), at(5)); by_hand(off, 7, false); CHECK(off.pass(2 * DAY, 20 * SEC).empty());
    Evening sat(21, 0, 3); card(sat.c()).every(sat.p, sat.c(), 6, Alarm::NONE);
    for (int h : {8, 22, 23, 6}) by_hand(sat, h, true);  // the wheel goes past tonight on its way
    CHECK(alarm_line(sat.c()) == "TOMORROW 6:00 AM, JUST ONCE");
    CHECK((sat.pass(8 * DAY, 20 * SEC) == Rings{"4 06:00", "5 06:00", "6 06:00", "7 06:00", "8 06:00", "9 06:00", "10 06:00"}));
}

// Thousands of random changes. What the clock says will ring next must be what rings next.
static void what_is_shown_is_what_rings() {
    uint32_t seed = 5;
    auto dice = [&](int n) { seed = seed * 1103515245u + 12345u; return (int)((seed >> 16) % n); };
    for (const char *tz : {"EST5EDT,M3.2.0,M11.1.0", "GMT0BST,M3.5.0/1,M10.5.0", "<+0545>-5:45"}) {
        Alarm a; a.on = true; timezone_apply(tz);
        int64_t t = 1772600000;  // March 2026, through the clocks changing
        a.by_hand(t);
        for (int i = 0; i < 4000; i++) {
            const int d = a.coming(t), wake = dice(6) ? dice(288) * 5 : (int)Alarm::NONE;
            switch (dice(6)) {
                case 0: case 1: if (wake == Alarm::NONE || Alarm::when(d, wake) > t) a.set_once({d, wake}); break;
                case 2: a.set_week(dice(7), dice(3) ? wake : (int)Alarm::USUAL, t); break;
                case 3: a.hour = dice(24); a.minute = dice(60); a.on = dice(4); a.by_hand(t); break;
                case 4: { Alarm b; b.hour = a.hour; b.minute = a.minute; b.on = a.on; b.last_rung_day = a.last_rung_day;  // a restart
                          b.unpack_once(a.pack_once()); b.unpack_week(a.pack_week()); a = b; break; }
                default: break;
            }
            CHECK(!a.check(t));  // no change makes it ring there and then
            const Alarm::Next n = a.next(t);
            const int64_t due = n.at == Alarm::NONE ? t + 86400 : Alarm::when(n.day, n.at), stop = dice(3) ? std::min(due, t + dice(86400)) : due;
            for (; t < stop; t = std::min(stop, t + 300)) CHECK(!a.check(t));
            if (n.at != Alarm::NONE && t == due) { CHECK(a.check(t) && a.rang_at == n.at); CHECK(!a.check(t)); }
            else CHECK(!a.check(t));
            t++;
        }
    }
}

static void the_second_button_remembers() {
    Evening w; const int d = coming(w.c());
    CHECK(card(w.c()).other(w.c(), d) == at(9));
    choose(w.p, w.c(), at(8, 35)); w.restart(); w.pass(5 * SEC); CHECK(card(w.c()).other(w.c(), d) == at(8, 35));
    w.c().alarm.hour = 8; w.c().alarm.minute = 35; w.c().alarm_changed(); CHECK(card(w.c()).other(w.c(), d) == at(10, 35));
    w.c().alarm.hour = 23; w.c().alarm.minute = 0; CHECK(card(w.c()).other(w.c(), d) == at(8, 35));
}

static void the_card_is_quiet_and_only_out_when_useful() {
    Evening w(14); CHECK(!card_out(w.c()));
    w.pass(6 * HOUR); CHECK(card_out(w.c()));
    CHECK(w.c().display() == DisplayMode::Resting && w.c().pal.chimes() == 0);
    w.pass(3 * HOUR); CHECK(w.c().display() == DisplayMode::Night);
    choose(w.p, w.c(), at(9)); w.pass(1 * MIN); CHECK(w.c().display() == DisplayMode::Night);  // a choice doesn't light it either
    w.pass(9 * HOUR); CHECK(card_out(w.c())); w.pass(3 * HOUR); CHECK(!card_out(w.c()));
}

static void the_alarm_and_timer_ring_whatever_the_card_is_doing() {
    Evening w(6, 55); w.p.storage_works = false;
    w.c().timer.minutes = 5; w.c().timer.seconds = 0; w.c().timer.start(w.p.ms);
    bool alarm = false, timer = false;
    for (int i = 0; i < 1200; i++) {
        w.p.ms += 500; w.c().tick();
        w.c().feature_busy(true); card(w.c()).share(w.p, i % 2);
        card(w.c()).hear(w.p, w.c(), i % 3 ? "1 UP 99999999999999999999" : "rubbish", 0);
        choose(w.p, w.c(), i % 2 ? at(9) : (int)Alarm::USUAL);
        if (w.c().ringing() == Ringing::Alarm) { alarm = true; w.c().dismiss(); }
        if (w.c().ringing() == Ringing::Timer) { timer = true; w.c().dismiss(); }
        if (w.hhmm() == "23:59") break;
    }
    CHECK(timer);
    CHECK(alarm == (w.c().alarm.last_rung_day == day_number(2026, 7, 1)));
    Evening plain(6, 59); card(plain.c()).share(plain.p, true); plain.c().feature_busy(true); CHECK(plain.pass(2 * MIN).size() == 1);
}

static void the_timer_survives_a_restart() {
    Evening w; w.c().timer.minutes = 5; w.c().timer.seconds = 0; w.c().timer.start(w.p.ms); w.pass(1 * MIN); w.restart();
    w.pass(3 * MIN + 50 * SEC); CHECK(w.c().ringing() == Ringing::No);
    w.pass(20 * SEC); CHECK(w.c().ringing() == Ringing::Timer);
    w.c().dismiss(); w.restart(); w.pass(1 * MIN); CHECK(!w.c().timer.running() && w.c().ringing() == Ringing::No);
}

// ---- The other clock ----

static void set_on(Brain &b) { b.alarm.on = true; b.alarm_changed(); }
static std::string seen_by_b(Pair &w) { return card(*w.b).theirs(*w.b); }

static void nothing_is_shared_unless_asked() {
    Pair w(21); w.run(5 * SEC); set_on(*w.a); choose(w.pa, *w.a, at(9)); w.run(5 * MIN);
    CHECK(!card(*w.a).sharing() && seen_by_b(w).empty() && w.a->pal.link.outbox().empty());
    const int chimes = (int)w.b->pal.chimes();
    card(*w.a).share(w.pa, true); w.run(2 * MIN);
    CHECK(seen_by_b(w) == "THEY'RE UP AT 9:00 AM" && card(*w.a).theirs(*w.a).empty());  // it isn't mutual
    choose(w.pa, *w.a, Alarm::NONE); w.run(2 * MIN); CHECK(seen_by_b(w) == "THEY CAN SLEEP IN");
    card(*w.a).share(w.pa, false); w.run(1 * MIN); CHECK(seen_by_b(w).empty());
    CHECK((int)w.b->pal.chimes() == chimes && w.b->pal.toast().empty());  // never a sound or a banner
}

static void it_says_nothing_about_waking_up() {
    Pair w(21); w.run(5 * SEC); set_on(*w.a); card(*w.a).share(w.pa, true); w.run(2 * MIN);
    CHECK(seen_by_b(w) == "THEY'RE UP AT 7:00 AM");
    w.run(9 * HOUR); const size_t said = w.relay.seen.size();
    int apps = 0;
    for (int i = 0; i < 4 * 60; i++) {  // through the alarm: nothing at all is sent
        w.run(1 * MIN); w.a->dismiss();
        for (const Message &m : w.a->pal.link.outbox()) apps += m.kind == Kind::App;
    }
    CHECK(apps == 0 && said > 0 && seen_by_b(w).empty());
    w.run(12 * HOUR); CHECK(seen_by_b(w) == "THEY'RE UP AT 7:00 AM");  // the next evening
}

// The tests can only be in one zone at a time, so the clocks in two places are checked in the simulator.
static void it_is_shown_in_your_own_time() {
    Evening w(21, 0, 1, 7, "GMT0BST,M3.5.0/1,M10.5.0");
    card(w.c()).hear(w.p, w.c(), "1 UP " + std::to_string(w.p.utc() + 15 * 3600), 0);
    CHECK(card(w.c()).theirs(w.c()) == "THEY'RE UP AT 12:00 PM HERE");
}

static void both_share_at_once_over_a_bad_relay_with_power_cuts() {
    Pair w(21); w.relay.lose = w.relay.repeat = w.relay.shuffle = true; w.run(5 * SEC);
    set_on(*w.a); set_on(*w.b); card(*w.a).share(w.pa, true); card(*w.b).share(w.pb, true); w.run(5 * SEC);
    for (int i = 0; i < 12; i++) {
        choose(w.pa, *w.a, at(5, i * 5)); choose(w.pb, *w.b, i % 2 ? at(6) : (int)Alarm::NONE); w.run(40 * SEC);
        if (i % 4 == 0) { w.pa.chip = w.pa.utc(); w.pb.chip = w.pb.utc(); w.power(i % 8 == 0, i % 8 != 0); }
    }
    w.relay.lose = false; w.run(20 * MIN);
    CHECK(seen_by_b(w) == "THEY'RE UP AT 5:55 AM" && card(*w.a).theirs(*w.a) == "THEY'RE UP AT 6:00 AM");
}

static void one_waits_while_the_other_is_off() {
    Pair w(21); w.run(5 * SEC); set_on(*w.a); card(*w.a).share(w.pa, true); w.run(5 * SEC);
    for (int i = 0; i < 30; i++) { choose(w.pa, *w.a, at(5, i)); w.run(40 * SEC, true, false); }
    CHECK(w.a->pal.link.outbox().size() == 1 && w.a->send_note("still room"));
    w.run(5 * MIN); CHECK(seen_by_b(w) == "THEY'RE UP AT 5:29 AM" && w.b->pal.unread() == 1);
    choose(w.pa, *w.a, at(6)); w.run(2 * MIN, true, false);
    w.pb.chip = 0; w.run(9 * HOUR, true, false); w.run(10 * MIN); CHECK(seen_by_b(w).empty());  // it arrived too late to matter
}

static void strange_messages_are_ignored() {
    Pair w(21); w.run(5 * SEC); const int64_t soon = w.b->utc() + 3600;
    TomorrowCard &c = card(*w.b);
    c.hear(w.pb, *w.b, "1 UP " + std::to_string(soon), 0); const std::string good = c.theirs(*w.b); CHECK(!good.empty());
    for (const char *s : {"", "1", "2 UP 5 new things", "1 UP", "1 UP x", "1 UP -5", "1 DANCE 7"}) { c.hear(w.pb, *w.b, s, 0); CHECK(c.theirs(*w.b) == good); }
    c.hear(w.pb, *w.b, "1 UP " + std::to_string(soon + 90 * 86400), 0); CHECK(c.theirs(*w.b).empty());
    w.a->pal.link.send(w.pa, Kind::App, "nobody\nhello", 0); w.a->pal.link.send(w.pa, Kind::App, "no line break", 0);
    w.a->pal.link.send(w.pa, (Kind)99, "from the future", 0); w.a->send_note("after them"); w.run(30 * SEC);
    CHECK(w.a->pal.link.outbox().empty() && w.b->pal.unread() + (int)w.read_b.size() == 1);
}

static void pairing_afresh_stops_sharing_but_keeps_the_alarm() {
    Pair w(21); w.run(5 * SEC); set_on(*w.a); set_on(*w.b); choose(w.pa, *w.a, at(9));
    card(*w.a).share(w.pa, true); card(*w.b).share(w.pb, true); w.run(2 * MIN); CHECK(!seen_by_b(w).empty());
    const std::string code = w.a->pair_new(); w.b->pair_with(code); w.run(3 * MIN);
    CHECK(!card(*w.a).sharing() && !card(*w.b).sharing() && seen_by_b(w).empty() && alarm_corner(*w.a) == "9:00 AM");
    w.power(true, true); w.run(5 * SEC); CHECK(!card(*w.a).sharing());
}

static void a_full_disk_cannot_turn_sharing_back_on() {
    Pair w(21); w.run(5 * SEC); set_on(*w.a); card(*w.a).share(w.pa, true); w.run(2 * MIN);
    w.pa.storage_works = false; CHECK(card(*w.a).share(w.pa, false)); w.power(true, false); w.run(5 * SEC);
    CHECK(!card(*w.a).sharing());
}

std::vector<Test> tomorrow_card_tests() {
    return {T(ignoring_the_card_changes_nothing), T(a_choice_is_for_one_morning_only), T(it_survives_restarts),
            T(a_power_cut_at_any_point_leaves_an_alarm), T(a_full_disk_refuses_and_says_so), T(only_the_files_being_full_does_not_matter),
            T(nonsense_in_storage_means_the_usual), T(an_unknown_time_leaves_the_usual), T(a_crash_loop_switches_features_off_but_not_the_choice),
            T(after_midnight_it_is_about_today), T(a_card_left_open_cannot_change_the_wrong_day), T(a_time_that_has_gone_is_refused),
            T(minds_can_change), T(clocks_going_forward_and_back), T(a_new_time_zone_keeps_the_choice), T(a_wrong_time_put_right_keeps_the_choice),
            T(a_weekday_can_have_its_own_time), T(a_weekday_time_that_has_gone_does_not_ring), T(the_alarm_page_always_wins),
            T(what_is_shown_is_what_rings), T(the_second_button_remembers), T(the_card_is_quiet_and_only_out_when_useful),
            T(the_alarm_and_timer_ring_whatever_the_card_is_doing), T(the_timer_survives_a_restart),
            T(nothing_is_shared_unless_asked), T(it_says_nothing_about_waking_up), T(it_is_shown_in_your_own_time),
            T(both_share_at_once_over_a_bad_relay_with_power_cuts), T(one_waits_while_the_other_is_off), T(strange_messages_are_ignored),
            T(pairing_afresh_stops_sharing_but_keeps_the_alarm), T(a_full_disk_cannot_turn_sharing_back_on)};
}
