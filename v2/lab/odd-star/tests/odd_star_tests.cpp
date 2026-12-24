// The Odd Star, and the feature layer under it (what was in feature_tests.cpp).
#include "core/odd_star.h"
#include <cmath>
#include <numeric>
#include <set>
#include "core/dates.h"
#include "pair.h"

static OddStars &odd(Brain &b) { return *(OddStars *)b.features.find("odd"); }
static const char *STATE = "f-odd-state";
static OddStars::Hid hide(Pair &w, bool a, int page, int x, int y, const std::string &words, int trick = 3) {
    return odd(a ? *w.a : *w.b).hide(a ? w.pa : w.pb, a ? *w.a : *w.b, page, x, y, trick, words);
}
// The first star of someone's on this page, tapped.
static OddStars::Found tap(Brain &b, Platform &p, int page) {
    OddStar s;
    if (!odd(b).on(b, page, s)) return {};
    return odd(b).find(p, b, s.key);
}
static bool there(Brain &b, int page, const std::string &words) {
    OddStar s;
    return odd(b).on(b, page, s) && s.words == words;
}
static int own_page(Brain &b) {  // where the clock's own star is, or -1
    OddStar s;
    for (int i = 0; i < ODD_PAGES; i++) if (odd(b).on(b, i, s) && s.from == OddStar::Clock) return i;
    return -1;
}
static bool in_a_zone(int page, int x, int y) {
    for (int i = 0; i < ODD_ZONE_COUNT; i++) {
        const OddZone &z = ODD_ZONES[i];
        if (z.page == page && x >= z.x1 && x <= z.x2 && y >= z.y1 && y <= z.y2) return true;
    }
    return false;
}

// ---- The feature layer ----

static void a_hidden_star_turns_up_in_the_same_place_on_the_other_clock() {
    Pair w; w.run(5 * SEC);
    CHECK(hide(w, true, 1, 60, 90, "LOOK UP", 10) == OddStars::Hid::Ok);
    OddStar s;
    CHECK(!there(*w.a, 1, "LOOK UP"));  // not in my own sky
    w.run(20 * SEC);
    CHECK(odd(*w.b).on(*w.b, 1, s) && s.words == "LOOK UP" && s.x == 60 && s.y == 90 && s.trick == 10 && s.from == OddStar::Them);
    CHECK(w.b->pal.toast().empty() && w.b->pal.unread() == 0 && w.b->pal.chimes() == 0);  // no announcement
    CHECK(odd(*w.a).to_send() == 0 && w.a->pal.link.outbox().empty());
}

static void hidden_stars_survive_power_cuts_and_a_bad_relay_once_each() {
    Pair w; w.relay.lose = w.relay.repeat = w.relay.shuffle = true;
    std::multiset<std::string> sent, got;
    for (int i = 0; i < 24; i++) {
        const std::string words = "STAR " + std::to_string(i);
        if (hide(w, true, i % ODD_PAGES, 60, 90, words) == OddStars::Hid::Ok) sent.insert(words);
        w.run(7 * SEC);
        if (i % 4 == 0) w.power(i % 8 == 0, i % 8 != 0);
        if (i % 3 == 2) { w.pa.ms += DAY; w.pb.ms += DAY; w.run(5 * SEC); }
    }
    w.relay.lose = false; w.run(15 * MIN);
    for (const OddStar &s : odd(*w.b).sky()) got.insert(s.words);
    for (const OddKept &k : odd(*w.b).kept()) got.insert(k.words);
    CHECK(sent.size() >= 20 && got == sent);
}

static void stars_wait_while_the_other_is_off_and_leave_room_for_notes() {
    Pair w; w.run(5 * SEC);
    int sent = 0;
    for (int day = 0; day < 15; day++) {
        for (int i = 0; i < 4; i++) { sent += hide(w, true, 0, 50, 90, std::to_string(sent)) == OddStars::Hid::Ok; w.run(5 * SEC, true, false); }
        w.pa.ms += DAY; w.pb.ms += DAY; w.run(5 * SEC, true, false);
    }
    CHECK(sent > 30 && w.a->pal.link.outbox().size() <= Link::MAX_WAITING - Features::LEAVE_FREE && w.a->send_note("still room"));
    w.run(5 * MIN);
    CHECK((int)(odd(*w.b).sky().size() + odd(*w.b).kept().size()) == sent && odd(*w.b).sky().size() == OddStars::MAX_SKY && w.read_b.size() == 1);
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

// ---- The clock's own star ----

static void there_is_one_odd_star_a_day_and_it_stays_put() {
    World w; w.starts_at(2026, 7, 1, 9, 0); w.b.begin(); w.run(10 * SEC);
    OddStar one, two;
    const int page = own_page(w.b);
    CHECK(page >= 0 && odd(w.b).on(w.b, page, one) && in_a_zone(page, one.x, one.y));
    int count = 0;
    for (int i = 0; i < ODD_PAGES; i++) count += odd(w.b).on(w.b, i, two);
    CHECK(count == 1);
    w.p.chip = w.p.utc();
    Brain again(w.p, SCREEN_W, SCREEN_H, 160); again.begin();
    for (int i = 0; i < 20; i++) { w.p.ms += 500; again.tick(); }
    CHECK(own_page(again) == page && odd(again).on(again, page, two) && two.x == one.x && two.y == one.y && two.trick == one.trick);
    const OddStars::Found f = tap(again, w.p, page);
    CHECK(f.ok && f.star.words.size() > 10 && odd(again).kept().size() == 1 && own_page(again) < 0);
    CHECK(!odd(again).find(w.p, again, 0).ok);  // a second tap finds nothing
    w.p.chip = w.p.utc();
    Brain third(w.p, SCREEN_W, SCREEN_H, 160); third.begin();
    for (int i = 0; i < 20; i++) { w.p.ms += 500; third.tick(); }
    CHECK(own_page(third) < 0 && odd(third).kept().size() == 1);  // nor after a power cut
}

static void a_year_of_days_uses_every_page_and_trick_without_repeating_itself() {
    World w; w.starts_at(2026, 7, 1, 9, 0); w.b.begin(); w.run(10 * SEC);
    std::set<int> pages, tricks;
    std::set<std::string> lines;
    int same_trick = 0, last = -1, moons = 0;
    for (int day = 0; day < 365; day++) {
        OddStar s;
        const int page = own_page(w.b);
        CHECK(page >= 0);
        if (page < 0) return;
        odd(w.b).on(w.b, page, s);
        CHECK(in_a_zone(page, s.x, s.y) && s.trick >= 0 && s.trick < ODD_TRICKS && s.also < ODD_TRICKS && s.also != s.trick);
        same_trick += s.trick == last;
        last = s.trick;
        pages.insert(page);
        tricks.insert(s.trick);
        const std::string words = tap(w.b, w.p, page).star.words;
        CHECK(!words.empty() && words.size() <= 96 && words[0] != '&');
        const bool moon = words == odd_moon_line(w.b.utc());
        moons += moon;
        if (!moon && lines.size() < 55) CHECK(lines.insert(words).second);  // about two months before one comes back
        w.p.ms += DAY - 4000; w.run(4000);
    }
    CHECK(pages.size() == ODD_PAGES && tricks.size() == ODD_TRICKS && same_trick == 0);
    CHECK(moons >= 45 && moons <= 65 && odd(w.b).kept().size() == OddStars::MAX_KEPT);
}

static void a_star_nobody_saw_comes_to_the_clock_page_and_then_is_simply_gone() {
    World w; w.starts_at(2026, 7, 1, 9, 0); w.b.begin(); w.run(10 * SEC);
    for (int day = 0; day < 20; day++) {
        w.p.ms += 9 * HOUR; w.run(2 * SEC); CHECK(own_page(w.b) == 0);  // 6 PM
        w.p.ms += 15 * HOUR; w.run(2 * SEC);
    }
    CHECK(odd(w.b).kept().empty() && w.b.pal.toast().empty() && odd(w.b).news(w.b).empty());
}

static void days_that_jump_about_neither_lose_nor_flood() {
    World w; w.starts_at(2026, 7, 1, 1, 0); w.b.begin(); w.run(10 * SEC);
    CHECK(tap(w.b, w.p, own_page(w.b)).ok);
    const int day = odd(w.b).today();
    w.b.set_setting("timezone", "PST8PDT,M3.2.0,M11.1.0"); w.run(5 * SEC);  // yesterday again
    CHECK(odd(w.b).today() == day && own_page(w.b) < 0);
    w.b.set_setting("timezone", "EST5EDT,M3.2.0,M11.1.0"); w.run(5 * SEC);
    CHECK(own_page(w.b) < 0);
    odd(w.b).debug(w.p, w.b, "put 1 2 200 45 3 0 STILL HERE");
    const int64_t real = w.p.real_utc;
    w.p.real_utc = real + 400 * 86400LL; w.p.ms += 7 * HOUR; w.run(MIN);  // a wrong time server, a year ahead
    CHECK(odd(w.b).today() > day + 300 && there(w.b, 2, "STILL HERE"));
    w.p.real_utc = real; w.p.ms += 7 * HOUR; w.run(MIN);
    CHECK(odd(w.b).today() <= day + 1 && own_page(w.b) >= 0);
    CHECK(odd(w.b).sky().size() == 1 && odd(w.b).sky()[0].days <= 3);  // it still ages from here
    const int days = odd(w.b).sky()[0].days;
    w.p.ms += 2 * DAY; w.run(2 * SEC);
    CHECK(odd(w.b).sky()[0].days == days + 1);
}

static void without_the_time_there_is_no_daily_star_but_a_hidden_one_still_shows() {
    World w; w.p.time_server_works = false; w.b.begin(); w.run(MIN);
    CHECK(own_page(w.b) < 0 && odd(w.b).hint(w.b).find("TIME") != std::string::npos);
    odd(w.b).hear(w.p, w.b, "1\nH 4 0 50 90 3 0 HELLO", 0);
    const OddStars::Found f = tap(w.b, w.p, 0);
    CHECK(f.ok && f.star.words == "HELLO" && f.star.utc == 0);
    CHECK(odd(w.b).hide(w.p, w.b, 1, 60, 90, 0, "FOR LATER") == OddStars::Hid::Ok);
}

// ---- Hidden by people ----

static void a_star_nobody_finds_glows_then_comes_closer_and_is_never_lost() {
    Pair w; w.run(5 * SEC);
    hide(w, true, 10, 200, 44, "UNDER THE SETTINGS"); w.run(20 * SEC);
    const auto wait = [&](int days) { for (int i = 0; i < days; i++) { w.pa.ms += DAY; w.pb.ms += DAY; w.run(3 * SEC); } };
    OddStar s;
    CHECK(odd(*w.b).on(*w.b, 10, s) && !s.glow());
    wait(3); CHECK(odd(*w.b).on(*w.b, 10, s) && s.glow());
    wait(3); CHECK(!there(*w.b, 10, "UNDER THE SETTINGS") && odd(*w.b).on(*w.b, 0, s) && s.x == OddStars::HOME_X && s.glow());
    wait(60); CHECK(there(*w.b, 0, "UNDER THE SETTINGS"));
    CHECK(odd(*w.a).sky().empty() && odd(*w.a).kept().empty());  // the one who hid it hears nothing, either way
    const OddStars::Found f = tap(*w.b, w.pb, 0);
    CHECK(f.ok && f.star.page == 10 && f.star.words == "UNDER THE SETTINGS");
    w.run(MIN); CHECK(odd(*w.a).sky().empty() && w.a->pal.link.inbox().empty());
}

static void the_finder_may_say_so_and_the_answer_is_a_star_in_the_same_place() {
    Pair w; w.run(5 * SEC);
    hide(w, true, 4, 50, 80, "GOOD LUCK"); w.run(20 * SEC);
    const OddStars::Found f = tap(*w.b, w.pb, 4);
    CHECK(f.ok && odd(*w.b).tell(w.pb, f.star));
    w.run(20 * SEC);
    OddStar s;
    CHECK(odd(*w.a).on(*w.a, 4, s) && s.from == OddStar::Answer && s.words == "GOOD LUCK" && s.x == 50 && s.y == 80 && s.days == 0);
    const OddStars::Found back = tap(*w.a, w.pa, 4);
    CHECK(back.ok && !odd(*w.a).tell(w.pa, back.star));  // an answer has no answer
    CHECK(odd(*w.b).hint(*w.b) != "" && !odd(*w.b).enough());  // answering doesn't use up the day
}

static void both_hiding_in_one_place_and_several_on_one_page() {
    Pair w; w.run(5 * SEC);
    hide(w, true, 3, 60, 100, "FROM A"); hide(w, false, 3, 70, 90, "FROM B");  // before either arrived
    hide(w, true, 3, 60, 100, "FROM A TOO");
    w.run(20 * SEC);
    CHECK(there(*w.b, 3, "FROM A") && there(*w.a, 3, "FROM B"));
    OddStars::Found f = tap(*w.b, w.pb, 3); CHECK(f.ok && f.same_place);
    CHECK(tap(*w.a, w.pa, 3).same_place);
    OddStar s;
    CHECK(!odd(*w.b).on(*w.b, 3, s));  // not straight away, under the same finger
    w.run(OddStars::GAP_MS + SEC); CHECK(there(*w.b, 3, "FROM A TOO"));
    hide(w, true, 1, 60, 90, "FAR OFF"); w.run(20 * SEC);
    CHECK(there(*w.b, 1, "FAR OFF") && there(*w.b, 3, "FROM A TOO") && !tap(*w.b, w.pb, 1).same_place);
}

static void one_that_arrives_at_night_comes_out_in_the_morning() {
    Pair w(22); w.run(5 * SEC);
    hide(w, true, 0, 50, 90, "SLEEP WELL"); w.run(20 * SEC);
    CHECK(odd(*w.b).sky().size() == 1 && !there(*w.b, 0, "SLEEP WELL") && w.b->brightness() <= 30);
    w.pa.ms += 9 * HOUR; w.pb.ms += 9 * HOUR; w.run(5 * SEC);
    CHECK(there(*w.b, 0, "SLEEP WELL"));
}

static void three_a_day_and_the_draft_is_not_taken() {
    Pair w; w.run(5 * SEC);
    for (int i = 0; i < 3; i++) CHECK(hide(w, true, 0, 50, 90, "X") == OddStars::Hid::Ok);
    CHECK(odd(*w.a).enough() && hide(w, true, 0, 50, 90, "X") == OddStars::Hid::Enough);
    w.power(true, false); w.run(5 * SEC); CHECK(odd(*w.a).enough());
    w.pa.ms += DAY; w.run(5 * SEC); CHECK(!odd(*w.a).enough() && hide(w, true, 0, 50, 90, "X") == OddStars::Hid::Ok);
}

static void alone_a_hidden_star_comes_back_some_days_later() {
    World w; w.starts_at(2026, 7, 1, 9, 0); w.b.begin(); w.run(10 * SEC);
    CHECK(odd(w.b).hide(w.p, w.b, 7, 200, 24, 2, "WELL DONE") == OddStars::Hid::Ok);
    int day = 0;
    for (; day < 20 && !there(w.b, 7, "WELL DONE"); day++) { w.p.ms += DAY; w.run(2 * SEC); }
    CHECK(day >= 3 && day <= 12);
    const OddStars::Found f = tap(w.b, w.p, 7);
    CHECK(f.ok && f.star.from == OddStar::Mine && !odd(w.b).tell(w.p, f.star));
}

static void odd_messages_from_another_version_are_made_safe() {
    World w; w.starts_at(2026, 7, 1, 9, 0); w.b.begin(); w.run(10 * SEC);
    OddStars &o = odd(w.b);
    o.hear(w.p, w.b, "2\nZ something new\nH 1 99 -50 9000 77 5 IN A ROOM I DON'T HAVE\nH 2 3\nH\n\nA 3 1 100000 -4 -3 0", 0);
    CHECK(o.sky().size() == 2);
    for (const OddStar &s : o.sky()) CHECK(s.page < ODD_PAGES && s.trick >= 0 && s.trick < ODD_TRICKS && (in_a_zone(s.page, s.x, s.y) || s.x == OddStars::HOME_X));
    o.hear(w.p, w.b, "1\nH 9 0 50 90 1 5 " + std::string(500, 'w') + "\x01\xff", 0);
    CHECK(o.sky().back().words.size() == OddStars::WORDS);
    o.hear(w.p, w.b, "", 0); o.hear(w.p, w.b, "garbage", 0);
    o.hear(w.p, w.b, "1\nH 9 0 50 90 1 5 AGAIN\nH 9 0 50 90 1 5 AGAIN", 0);
    CHECK(o.sky().size() == 4);  // once each
    w.p.files[STATE] = "D x y\nS 9 9\nS 1 40 1 1 1 1 0 0 0 OLD\nK 8 1 a\nnonsense\nR a b";
    Brain b(w.p, SCREEN_W, SCREEN_H, 160); b.begin();
    CHECK(odd(b).sky().size() == 1 && odd(b).sky()[0].page == 0 && odd(b).kept().empty());
}

static void a_full_disk_refuses_politely_and_keeps_what_arrived() {
    Pair w; w.run(5 * SEC);
    w.pa.storage_works = false;
    CHECK(hide(w, true, 0, 50, 90, "KEEP ME") == OddStars::Hid::NotSaved && odd(*w.a).to_send() == 0 && !odd(*w.a).enough());
    w.pa.storage_works = true;
    CHECK(hide(w, true, 0, 50, 90, "KEEP ME") == OddStars::Hid::Ok);
    odd(*w.b).hear(w.pb, *w.b, "1\nH 50 1 60 90 1 5 BEFORE", 0);
    w.pb.storage_works = false;
    odd(*w.b).hear(w.pb, *w.b, "1\nH 51 2 60 45 1 5 NO ROOM", 0);
    CHECK(there(*w.b, 2, "NO ROOM"));
    const OddStars::Found f = tap(*w.b, w.pb, 1);
    CHECK(f.ok && !odd(*w.b).tell(w.pb, f.star));
    w.pb.storage_works = true; w.run(40 * SEC);  // it tries again by itself
    w.power(false, true); w.run(5 * SEC);
    CHECK(there(*w.b, 2, "NO ROOM") && !there(*w.b, 1, "BEFORE"));
}

// The power goes after every possible save, on both sides.
static void a_power_cut_at_any_point_leaves_each_star_in_one_place() {
    for (int cut = 0; cut < 12; cut++) {
        Pair w; w.run(5 * SEC);
        w.pa.saves_left = w.pb.saves_left = cut;
        const bool ok = hide(w, true, 1, 60, 90, "ONCE") == OddStars::Hid::Ok;
        w.run(3500);
        w.pa.saves_left = w.pb.saves_left = -1;
        w.power(true, true); w.run(3 * MIN);
        int copies = 0;
        for (const OddStar &s : odd(*w.b).sky()) copies += s.words == "ONCE";
        CHECK(copies == (ok ? 1 : 0));
    }
}

static void pairing_afresh_drops_their_words_but_not_the_clocks_or_mine() {
    Pair w; w.run(5 * SEC);
    hide(w, true, 1, 60, 90, "OLD WORDS"); hide(w, true, 2, 60, 45, "FOUND WORDS"); w.run(20 * SEC);
    tap(*w.b, w.pb, 2); CHECK(odd(*w.b).find(w.pb, *w.b, 0).ok);
    odd(*w.b).debug(w.pb, *w.b, "put 2 7 200 24 1 0 MY OWN");
    hide(w, false, 3, 60, 90, "NOT SENT YET");
    CHECK(!w.b->pair_new().empty());
    CHECK(odd(*w.b).sky().size() == 1 && odd(*w.b).sky()[0].words == "MY OWN" && odd(*w.b).kept().size() == 1 && odd(*w.b).to_send() == 0);
    w.power(false, true); CHECK(odd(*w.b).sky().size() == 1);
}

static void the_day_waits_while_its_star_is_being_tapped() {
    World w; w.starts_at(2026, 7, 1, 23, 59); w.b.begin(); w.run(40 * SEC);
    const int day = odd(w.b).today(), page = own_page(w.b);
    odd(w.b).finger(true); w.run(MIN);
    CHECK(odd(w.b).today() == day && tap(w.b, w.p, page).ok);
    odd(w.b).finger(false); w.run(5 * SEC);
    CHECK(odd(w.b).today() == day + 1 && odd(w.b).kept().size() == 1);
}

static void the_alarm_and_timer_ring_whatever_the_stars_are_doing() {
    World w; w.starts_at(2026, 7, 1, 6, 58);
    w.b.begin(); w.b.alarm.hour = 7; w.b.alarm.minute = 0; w.b.alarm.on = true; w.b.alarm_changed();
    w.run(5 * SEC);
    w.p.storage_works = false;  // every save fails
    w.b.feature_busy(true);     // words are being written
    odd(w.b).finger(true);
    for (int i = 0; i < 200; i++) odd(w.b).hear(w.p, w.b, "1\nH " + std::to_string(i) + " 0 50 90 1 5 MANY", 0);
    w.b.timer.minutes = 1; w.b.timer.seconds = 0; w.b.timer.start(w.p.ms);
    w.run(62 * SEC); CHECK(w.b.ringing() == Ringing::Timer);
    w.b.dismiss(); w.run(MIN); CHECK(w.b.ringing() == Ringing::Alarm && w.hhmm() == "07:00");
    CHECK(odd(w.b).sky().size() == OddStars::MAX_SKY && odd(w.b).kept().size() == OddStars::MAX_KEPT);
}

static void the_largest_state_is_small() {
    World w; w.starts_at(2026, 7, 1, 9, 0); w.b.begin(); w.run(10 * SEC);
    for (int i = 0; i < 200; i++) odd(w.b).hear(w.p, w.b, "1\nH " + std::to_string(i) + " 0 50 90 1 1782907200 " + std::string(40, 'W'), 0);
    CHECK(w.p.files[STATE].size() < 8000);
    printf("  the most it saves: %d bytes\n", (int)w.p.files[STATE].size());
}

// ---- Tricks and lines ----

static void every_trick_is_visible_calm_and_ends_where_it_began() {
    std::set<std::string> names, shapes;
    for (int t = 0; t < ODD_TRICKS; t++) {
        const OddLook rest = odd_trick(t, -1, 2);
        CHECK(rest == OddLook() && odd_trick(t, odd_trick_ms(t), 2) == rest);
        CHECK(odd_trick_ms(t) >= 1000 && odd_trick_ms(t) <= 4000 && strlen(odd_trick_name(t)) <= 7);
        std::string shape;
        int changes = 0;
        OddLook last = rest;
        for (int ms = 0; ms < odd_trick_ms(t); ms += 100) for (int size : {3, 2}) {
            const OddLook l = odd_trick(t, ms, size);
            CHECK(std::abs(l.x) <= ODD_REACH && std::abs(l.y) <= ODD_REACH && std::abs(l.other_x) <= ODD_REACH && std::abs(l.other_y) <= ODD_REACH && l.size <= 4 && l.other <= 4 && l.colour < 4);
            if (size == 3) continue;
            changes += !(l == last);
            last = l;
            for (int v : {(int)l.x, (int)l.y, (int)l.size, (int)l.colour, (int)l.turned, (int)l.other, (int)l.other_x, (int)l.other_y}) shape += std::to_string(v) + ",";
        }
        CHECK(changes >= 4);
        CHECK(names.insert(odd_trick_name(t)).second && shapes.insert(shape).second);
    }
    CHECK(odd_trick(-5, 100, 2).size <= 4 && odd_trick(999, 100, 2).size <= 4);
}

static void lines_fit_the_card_and_all_get_their_turn() {
    CHECK(std::gcd(29, odd_line_count()) == 1);
    std::set<std::string> all;
    for (int i = 0; i < odd_line_count(); i++) {
        const std::string s = odd_line(i);
        CHECK(s.size() <= 96 && all.insert(s).second && s == OddStars::clean(s, 96));
        for (int width : {26, 28}) {  // letters in a line, on the card and on the shelf
            int rows = 1, at = 0;
            std::istringstream in(s);
            for (std::string word; in >> word;) {
                CHECK((int)word.size() <= width);
                if (at && at + 1 + (int)word.size() > width) { rows++; at = 0; }
                at += (at > 0) + (int)word.size();
            }
            CHECK(rows <= 4);
            if (rows > 4) printf("  %s\n", s.c_str());
        }
    }
    // Known moons: full 3 Jan 2026 10:03 UTC, new 17 Feb 2026 12:01, first quarter 24 Feb 2026 12:28.
    CHECK(odd_moon_line(1767434580).find("FULL") != std::string::npos);
    CHECK(odd_moon_line(1771329660).find("MOON") != std::string::npos && odd_moon_line(1771329660).find("HALF") == std::string::npos);
    CHECK(odd_moon_line(1771936080).find("GROWING") != std::string::npos);
    CHECK(odd_moon_line(1767434580 + 4 * 86400).empty() && odd_moon_line(0).empty());
}

std::vector<Test> odd_star_tests() {
    return {T(a_hidden_star_turns_up_in_the_same_place_on_the_other_clock), T(hidden_stars_survive_power_cuts_and_a_bad_relay_once_each),
            T(stars_wait_while_the_other_is_off_and_leave_room_for_notes), T(unknown_messages_do_not_block_the_rest),
            T(a_crash_loop_switches_features_off_but_not_the_clock), T(the_timer_survives_a_restart),
            T(there_is_one_odd_star_a_day_and_it_stays_put), T(a_year_of_days_uses_every_page_and_trick_without_repeating_itself),
            T(a_star_nobody_saw_comes_to_the_clock_page_and_then_is_simply_gone), T(days_that_jump_about_neither_lose_nor_flood),
            T(without_the_time_there_is_no_daily_star_but_a_hidden_one_still_shows), T(a_star_nobody_finds_glows_then_comes_closer_and_is_never_lost),
            T(the_finder_may_say_so_and_the_answer_is_a_star_in_the_same_place), T(both_hiding_in_one_place_and_several_on_one_page),
            T(one_that_arrives_at_night_comes_out_in_the_morning), T(three_a_day_and_the_draft_is_not_taken),
            T(alone_a_hidden_star_comes_back_some_days_later), T(odd_messages_from_another_version_are_made_safe),
            T(a_full_disk_refuses_politely_and_keeps_what_arrived), T(a_power_cut_at_any_point_leaves_each_star_in_one_place),
            T(pairing_afresh_drops_their_words_but_not_the_clocks_or_mine), T(the_day_waits_while_its_star_is_being_tapped),
            T(the_alarm_and_timer_ring_whatever_the_stars_are_doing), T(the_largest_state_is_small),
            T(every_trick_is_visible_calm_and_ends_where_it_began), T(lines_fit_the_card_and_all_get_their_turn)};
}
