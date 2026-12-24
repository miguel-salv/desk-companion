// Tests for Say It Later, and for the feature layer under it.
#include "core/say_later.h"
#include "core/voice.h"
#include "pair.h"

using Way = SayLater::Way;
using Post = SayLater::Post;
using Item = SayLater::Item;
static constexpr int DAY_MIN = SayLater::DAY_MIN;
static SayLater &sl(Brain &b) { return *(SayLater *)b.features.find("later"); }

static std::string sound(int seconds, int seed = 1) {
    Voice v((size_t)VOICE_RATE * seconds);
    uint32_t n = (uint32_t)seed;
    for (int16_t &s : v) s = (int16_t)((n = n * 1103515245u + 12345u) >> 18);
    return voice_pack(v);
}

// One clock that can lose power. The chip keeps the time.
struct Solo1 {
    FakePlatform p;
    std::unique_ptr<Brain> b;
    explicit Solo1(int h = 12, int mi = 0, const char *tz = "EST5EDT,M3.2.0,M11.1.0", int y = 2026, int mo = 7, int d = 1) {
        World w(true, tz);
        w.starts_at(y, mo, d, h, mi);
        p.texts = w.p.texts;
        p.real_utc = w.p.real_utc;
        power();
        run(3 * SEC);
    }
    void power(int64_t off_ms = 0) { b.reset(); p.ms += off_ms; p.chip = p.utc(); b = std::make_unique<Brain>(p, SCREEN_W, SCREEN_H, 160); b->begin(); }
    void run(int64_t ms, int64_t step = 500) { for (int64_t end = p.ms + ms; p.ms < end;) { p.ms += step; b->tick(); } }
    SayLater &l() { return sl(*b); }
    int32_t now() { return SayLater::wall(*b); }
    std::string keep(int in, const std::string &words, const std::string &voice = "", bool them = false) {
        l().keep(*b, voice, voice.empty() ? 0 : 3000, words, (them ? l().their_wall(*b) : now()) + in, them);
        run(10 * SEC, 250);
        return l().problem();
    }
};
static void keep(Brain &b, int in, const std::string &words, const std::string &voice, bool them) {
    sl(b).keep(b, voice, voice.empty() ? 0 : 3000, words, (them ? sl(b).their_wall(b) : SayLater::wall(b)) + in, them);
}
static size_t count(Brain &b, Way w) { size_t n = 0; for (const Item &i : sl(b).items()) n += i.way == w; return n; }
static const Item &first(Brain &b) { return sl(b).items().front(); }
static size_t pieces(const FakePlatform &p) { size_t n = 0; for (auto &f : p.files) n += f.first.rfind("f-later-", 0) == 0 && f.first != "f-later-list"; return n; }

// ---- For yourself ----

static void it_calls_at_its_time_and_waits_to_be_heard() {
    Solo1 s; const std::string v = sound(10);
    CHECK(s.keep(30, "", v).empty() && s.l().items().size() == 1 && pieces(s.p) == 7);
    CHECK(s.l().voice(s.p, first(*s.b)) == v);
    s.run(28 * MIN); CHECK(s.l().call().count == 0 && s.l().to_hear(*s.b).empty());
    s.run(3 * MIN); CHECK(s.l().call().count == 1 && s.l().call().chime && s.l().call().speak && s.b->display() == DisplayMode::Awake);
    s.run(12 * MIN); CHECK(s.l().call().count == 2);  // once more
    s.run(5 * HOUR, 2000); CHECK(s.l().call().count == 2 && s.l().to_hear(*s.b).size() == 1 && s.l().news(*s.b) == "1 TO HEAR");
    s.l().got_it(s.p, first(*s.b)); s.run(10 * SEC);
    CHECK(s.l().items().empty() && pieces(s.p) == 0);  // and the sound is tidied away
}

static void an_answer_stops_the_second_call() {
    Solo1 s; s.keep(5, "TIME TO GO"); s.run(6 * MIN); CHECK(s.l().call().count == 1);
    s.l().not_now(s.p, first(*s.b)); s.run(1 * HOUR);
    CHECK(s.l().call().count == 1 && s.l().to_hear(*s.b).size() == 1);
}

static void next_week_and_later_keep_the_same_one() {
    Solo1 s; s.keep(5, "TAKE THE BINS OUT"); s.run(6 * MIN);
    const int32_t was = first(*s.b).when;
    s.l().next_week(s.p, *s.b, first(*s.b));
    CHECK(first(*s.b).when == was + 7 * DAY_MIN && first(*s.b).calls == 0 && s.l().to_hear(*s.b).empty());
    s.run(7 * DAY + 2 * MIN, 5000); CHECK(s.l().call().count == 2);
    CHECK(s.l().move(s.p, *s.b, first(*s.b), s.now() + 60) && s.l().to_hear(*s.b).empty());
    s.run(61 * MIN); CHECK(s.l().call().count == 3);
    CHECK(!s.l().move(s.p, *s.b, first(*s.b), s.now()) && !s.l().problem().empty());
    s.run(30 * DAY, 60000); s.l().next_week(s.p, *s.b, first(*s.b));  // away for a month
    CHECK(first(*s.b).when > s.now() && first(*s.b).when <= s.now() + 7 * DAY_MIN);
}

static void nights_are_quiet_unless_you_asked() {
    Solo1 s(20); s.keep(150, "TAKE YOUR PILLS");  // for 10:30 at night
    s.run(3 * HOUR); CHECK(s.l().call().count == 2);  // it was meant for the night
    Solo1 t(20); t.keep(30, "FOR 8:30"); t.power(4 * HOUR);  // off until midnight
    t.run(6 * HOUR); CHECK(t.l().call().count == 0 && t.l().to_hear(*t.b).size() == 1);
    t.run(80 * MIN); CHECK(t.l().call().count == 1 && !t.l().call().speak && t.l().call().chime);  // 7 AM
}

static void the_clock_being_off_at_that_moment() {
    Solo1 s; s.keep(30, "ONE", sound(3)); s.keep(40, "TWO"); s.keep(50, "THREE");
    s.power(5 * HOUR); s.run(20 * SEC); CHECK(s.l().call().count == 0);  // give it a moment
    s.run(2 * HOUR);
    CHECK(s.l().call().count == 1 && !s.l().call().speak && s.l().to_hear(*s.b).size() == 3);  // one sound, not three
    CHECK(s.l().to_hear(*s.b).front().words == "ONE");
    Solo1 t; t.keep(30, "JUST MISSED"); t.power(35 * MIN); t.run(1 * MIN); CHECK(t.l().call().count == 1 && t.l().call().speak);
}

static void it_waits_for_the_alarm_timer_and_microphone() {
    Solo1 s(6, 50); s.b->alarm.hour = 7; s.b->alarm.minute = 0; s.b->alarm.on = true; s.b->alarm_changed();
    s.keep(10, "TIME TO GO"); s.run(12 * MIN);
    CHECK(s.b->ringing() == Ringing::Alarm && s.l().call().count == 0);
    s.b->dismiss(); s.run(2 * SEC); CHECK(s.l().call().count == 0); s.run(4 * SEC); CHECK(s.l().call().count == 1);
    // The timer goes off while it speaks: that call didn't count.
    s.l().got_it(s.p, first(*s.b)); s.keep(2, "AGAIN"); s.b->timer.minutes = 0; s.b->timer.seconds = 59;
    while (s.l().call().count == 1) s.run(500);
    s.b->timer.seconds = 5; s.b->timer.start(s.p.ms); s.run(10 * SEC);
    CHECK(s.b->ringing() == Ringing::Timer); s.b->dismiss(); s.run(10 * SEC); CHECK(s.l().call().count == 3);
    for (int i = 0; i < 3; i++) {  // someone is in the middle of something
        Solo1 t; t.keep(2, "WAIT");
        auto busy = [&](bool yes) { if (i == 0) t.b->feature_busy(yes); else if (i == 1) t.b->pal.composing = yes; else t.l().hold(yes); };
        busy(true); t.run(20 * MIN); CHECK(t.l().call().count == 0 && t.l().to_hear(*t.b).size() == 1);
        busy(false); t.run(5 * SEC); CHECK(t.l().call().count == 1);
    }
}

static void the_alarm_and_timer_ring_whatever_happens_here() {
    Solo1 s(6, 58); s.b->alarm.hour = 7; s.b->alarm.minute = 0; s.b->alarm.on = true; s.b->alarm_changed();
    for (int i = 0; i < 12; i++) keep(*s.b, 2 + i % 2, "BUSY", sound(10, i), false), s.run(5 * SEC, 250);
    s.p.storage_works = false; s.l().hold(true); s.b->feature_busy(true);
    s.run(70 * SEC); CHECK(s.b->ringing() == Ringing::Alarm); s.b->dismiss();
    s.l().keep(*s.b, sound(10), 3000, "", s.now() + 5, false);
    s.b->timer.minutes = 0; s.b->timer.seconds = 10; s.b->timer.start(s.p.ms); s.run(11 * SEC);
    CHECK(s.b->ringing() == Ringing::Timer);
}

static void several_at_once_take_turns() {
    Solo1 s; for (const char *w : {"A", "B", "C"}) { s.l().keep(*s.b, "", 0, w, s.now() / 10 * 10 + 10, false); s.run(1 * SEC); }
    s.run(10 * MIN + 5 * SEC); CHECK(s.l().call().count == 1); s.run(70 * SEC); CHECK(s.l().call().count == 3);
    CHECK(s.l().to_hear(*s.b).size() == 3);
}

// ---- Times ----

static void an_unknown_time_makes_nothing_happen() {
    Solo1 s; s.keep(30, "SOON");
    s.b.reset(); s.p.ms += 2 * HOUR; s.p.chip = 0; s.p.time_server_works = false; s.p.wifi_exists = false;
    s.b = std::make_unique<Brain>(s.p, SCREEN_W, SCREEN_H, 160); s.b->begin(); s.run(3 * HOUR);
    CHECK(s.now() == -1 && s.l().call().count == 0 && s.l().items().size() == 1 && s.l().news(*s.b).empty());
    s.l().keep(*s.b, "", 0, "X", 99999999, false); CHECK(!s.l().saving() && !s.l().problem().empty());
    CHECK(!s.l().move(s.p, *s.b, first(*s.b), 99999999));
    s.p.wifi_exists = s.p.time_server_works = true; s.run(10 * MIN); CHECK(s.l().call().count == 1);
}

static void midnight_and_days() {
    Solo1 s(23, 50); const int32_t now = s.now();
    CHECK(SayLater::day_text(now, now) == "TODAY" && SayLater::day_text(now + 10, now) == "TOMORROW" && SayLater::day_text(now + DAY_MIN * 2, now) == "FRI JUL 3");
    CHECK(SayLater::time_text(now + 10) == "12:00 AM" && SayLater::time_text(now + 730) == "12:00 PM");
    s.keep(15, "PAST MIDNIGHT"); s.run(14 * MIN); CHECK(s.l().call().count == 0); s.run(2 * MIN); CHECK(s.l().call().count == 1);
}

static void the_hour_that_is_skipped_or_repeated() {
    Solo1 s(0, 30, "EST5EDT,M3.2.0,M11.1.0", 2026, 3, 8);  // 2:30 doesn't happen
    s.keep(120, "IN THE GAP"); s.run(89 * MIN); CHECK(s.l().call().count == 0); s.run(3 * MIN); CHECK(s.l().call().count == 1);
    Solo1 t(0, 30, "EST5EDT,M3.2.0,M11.1.0", 2026, 11, 1);  // 1:30 happens twice
    t.keep(60, "TWICE"); t.run(62 * MIN); CHECK(t.l().call().count == 1);
    t.run(50 * MIN); CHECK(t.l().call().count == 2 && t.l().to_hear(*t.b).size() == 1);
    t.l().got_it(t.p, first(*t.b)); t.run(2 * HOUR); CHECK(t.l().call().count == 2);
}

static void a_new_time_zone_moves_it_with_the_wall() {
    Solo1 s; s.keep(5 * 60, "AT 5 PM");
    CHECK(s.b->set_setting("timezone", "PST8PDT,M3.2.0,M11.1.0"));  // now 9 AM
    s.run(5 * HOUR + 5 * MIN, 1000); CHECK(s.l().call().count == 0);
    s.run(3 * HOUR, 1000); CHECK(s.l().call().count > 0);
}

// ---- Storage ----

static void twelve_is_the_most() {
    Solo1 s; for (int i = 0; i < 12; i++) CHECK(s.keep(60 + i, "N" + std::to_string(i), sound(10, i)).empty());
    CHECK(s.l().full() && !s.keep(99, "ONE MORE").empty() && s.l().items().size() == 12 && pieces(s.p) == 84);
    s.power(); s.run(5 * SEC); CHECK(s.l().items().size() == 12);
    for (int i = 0; i < 12; i++) CHECK(s.l().voice(s.p, s.l().items()[(size_t)i]) == sound(10, i));
    s.l().drop(s.p, *s.b, first(*s.b)); s.run(10 * SEC); CHECK(pieces(s.p) == 77 && s.keep(99, "ROOM NOW").empty());
}

static void a_full_disk_keeps_none_of_it() {
    for (int room = 0; room <= 7; room++) {
        Solo1 s; s.keep(60, "OLD", sound(2)); const size_t had = pieces(s.p);
        s.p.saves_left = room; CHECK(!s.keep(30, "", sound(10)).empty());
        CHECK(s.l().items().size() == 1 && pieces(s.p) == had);
        s.p.saves_left = -1; CHECK(s.keep(30, "", sound(10)).empty() && s.l().voice(s.p, s.l().items().back()) == sound(10));
    }
}

static void a_power_cut_while_keeping_or_deleting() {
    for (int ticks = 0; ticks < 12; ticks++) {
        Solo1 s; s.l().keep(*s.b, sound(10), 9000, "", s.now() + 60, false);
        for (int i = 0; i < ticks; i++) s.run(250, 250);
        s.power(); s.run(10 * SEC);
        CHECK(s.l().items().size() == (ticks >= 8 ? 1 : 0));
        CHECK(s.keep(90, "", sound(8, 5)).empty() && s.l().voice(s.p, s.l().items().back()) == sound(8, 5));
        const size_t all = pieces(s.p);
        s.l().drop(s.p, *s.b, s.l().items().back()); for (int i = 0; i < ticks; i++) s.run(250, 250);
        s.power(); s.run(10 * SEC); CHECK(pieces(s.p) == all - 6);  // nothing left behind
    }
}

static void a_spoiled_list_does_no_harm() {
    Solo1 s; s.keep(60, "FINE");
    for (const char *bad : {"", "x", "1", "2 5 1 0 0\n", "1 5 1 0 0\nI 9 9 9 9 9 9 9 9 9 9 z\nI\nR -4 x\nS\nF\nI 0 7 -5 0 0 0 0 0 0 0 a\n"}) {
        s.p.files["f-later-list"] = bad; s.power(); s.run(1 * MIN); CHECK(s.l().items().empty() && s.keep(60, "NEW").empty());
    }
}

// ---- Between the clocks ----

static void a_parcel_arrives_early_and_opens_on_time() {
    Pair w; w.run(10 * SEC); const std::string v = sound(10);
    keep(*w.a, 60, "", v, true); w.run(30 * SEC);
    CHECK(count(*w.b, Way::Theirs) == 1 && first(*w.b).whole() && !first(*w.b).opened && first(*w.a).post == Post::There);
    CHECK(sl(*w.b).voice(w.pb, first(*w.b)) == v && pieces(w.pa) == 0 && sl(*w.b).call().count == 0);
    w.run(55 * MIN); CHECK(sl(*w.b).to_hear(*w.b).empty());
    w.run(6 * MIN); CHECK(sl(*w.b).call().count == 1 && !sl(*w.b).call().speak && sl(*w.b).call().chime);  // it isn't opened for them
    CHECK(sl(*w.a).items().empty());
    sl(*w.b).open(w.pb, first(*w.b)); sl(*w.b).got_it(w.pb, first(*w.b)); w.run(10 * SEC);
    CHECK(sl(*w.b).items().empty() && pieces(w.pb) == 0);
}

// The time zone belongs to the whole program, so each clock puts on its own before it ticks.
static void a_quarter_to_nine_is_theirs() {
    Pair w; const char *here = "EST5EDT,M3.2.0,M11.1.0", *there = "GMT0BST,M3.5.0/1,M10.5.0";
    auto run = [&](int64_t ms) {
        for (int64_t t = 0; t < ms; t += 250) {
            w.pa.ms += 250; w.pb.ms += 250;
            timezone_apply(there); w.b->tick(); timezone_apply(here); w.a->tick();
        }
    };
    run(15 * MIN);
    const int32_t mine = SayLater::wall(*w.a), theirs = sl(*w.a).their_wall(*w.a);
    CHECK(theirs == mine + 300);
    const int32_t when = theirs + 60;
    sl(*w.a).keep(*w.a, "", 0, "GOOD LUCK!", when, true); run(20 * SEC);
    CHECK(first(*w.b).when == when && sl(*w.b).call().count == 0);
    CHECK(sl(*w.a).hint(*w.a, when, true) == "TODAY THERE, " + SayLater::time_text(when - 300) + " HERE");
    w.power(true, false); run(1 * SEC); CHECK(sl(*w.a).their_wall(*w.a) == SayLater::wall(*w.a) + 300);  // remembered
    run(58 * MIN); CHECK(sl(*w.b).call().count == 0 && sl(*w.a).items().size() == 1);
    run(2 * MIN); CHECK(sl(*w.b).call().count == 1 && sl(*w.a).items().empty());
}

static void taking_one_back_or_moving_it() {
    Pair w; w.run(10 * SEC);
    keep(*w.a, 60, "ONE", "", true); w.run(10 * SEC); keep(*w.a, 60, "TWO", "", true); w.run(10 * SEC);
    CHECK(count(*w.b, Way::Theirs) == 2);
    const Item one = sl(*w.a).items()[0], two = sl(*w.a).items()[1];
    sl(*w.a).drop(w.pa, *w.a, one); CHECK(sl(*w.a).find(one.id, Way::Sent)->post == Post::TakingBack);
    CHECK(!sl(*w.a).move(w.pa, *w.a, one, two.when)); CHECK(sl(*w.a).move(w.pa, *w.a, two, two.when + 120)); w.run(10 * SEC);
    CHECK(sl(*w.a).items().size() == 1 && sl(*w.b).items().size() == 1 && first(*w.b).when == two.when + 120 && first(*w.b).words == "TWO");
    CHECK(sl(*w.a).notice == "TAKEN BACK, UNOPENED");
    w.run(70 * MIN); CHECK(sl(*w.b).call().count == 0); w.run(2 * HOUR); CHECK(sl(*w.b).call().count > 0);
}

static void taking_it_back_too_late() {
    Pair w; w.run(10 * SEC); keep(*w.a, 10, "HELLO", "", true); w.run(10 * SEC);
    w.pa.wifi_exists = false; w.run(1 * MIN); sl(*w.a).drop(w.pa, *w.a, first(*w.a)); w.run(15 * MIN);
    sl(*w.b).open(w.pb, first(*w.b)); sl(*w.b).got_it(w.pb, first(*w.b));
    w.pa.wifi_exists = true; w.run(3 * MIN);
    CHECK(sl(*w.a).items().empty() && sl(*w.a).notice == "TOO LATE. ITS TIME HAD COME" && sl(*w.b).items().empty());
}

static void one_that_never_left_is_just_deleted() {
    Pair w; w.run(10 * SEC); w.pb.wifi_exists = false; w.pa.wifi_exists = false; w.run(1 * SEC);
    for (int i = 0; i < 5; i++) { keep(*w.a, 60, "", sound(10, i), true); w.run(5 * SEC); }
    size_t mine = 0; for (const Message &m : w.a->pal.link.outbox()) mine += m.kind == Kind::App;
    CHECK(mine == 3 && w.a->send_note("room for notes") && w.a->send_voice(sound(10)));
    const Item last = sl(*w.a).items().back(); CHECK(last.sent == 0);
    sl(*w.a).drop(w.pa, *w.a, last); sl(*w.a).drop(w.pa, *w.a, first(*w.a)); w.run(5 * SEC);
    CHECK(sl(*w.a).items().size() == 4);
    w.pa.wifi_exists = w.pb.wifi_exists = true; w.run(3 * MIN);
    CHECK(sl(*w.a).items().size() == 3 && count(*w.b, Way::Theirs) == 3 && pieces(w.pb) == 21);
    for (const Item &i : sl(*w.b).items()) CHECK(i.whole());
}

static void parcels_survive_a_bad_relay_and_power_cuts() {
    const char *seeds = getenv("SEEDS");
    for (int seed = 1; seed <= (seeds ? atoi(seeds) : 5); seed++) {
        Pair w; w.run(10 * SEC); w.relay.seed = (uint32_t)seed * 577; w.relay.lose = w.relay.repeat = w.relay.shuffle = true;
        std::vector<std::string> a, b;
        for (int i = 0; i < 4; i++) {
            a.push_back(sound(2 + i * 2, seed + i)); b.push_back(sound(8 - i, seed * 9 + i));
            keep(*w.a, 600 + i, "", a.back(), true); keep(*w.b, 600 + i, "", b.back(), true); w.run(3 * SEC);
            CHECK(count(*w.a, Way::Sent) == (size_t)i + 1);
            w.run(w.relay.dice(40) * SEC); w.power(w.relay.dice(2), w.relay.dice(2)); w.run(w.relay.dice(9) * 250); w.power(w.relay.dice(2), w.relay.dice(2));
        }
        w.relay.lose = false; w.run(40 * MIN);
        std::vector<std::string> got_a, got_b;
        for (const Item &i : sl(*w.a).in_order(*w.a)) if (i.way == Way::Theirs) got_a.push_back(sl(*w.a).voice(w.pa, i)); else CHECK(i.post == Post::There);
        for (const Item &i : sl(*w.b).in_order(*w.b)) if (i.way == Way::Theirs) got_b.push_back(sl(*w.b).voice(w.pb, i)); else CHECK(i.post == Post::There);
        CHECK(got_a == b && got_b == a && pieces(w.pa) + pieces(w.pb) > 0);
    }
}

// The link marks a message as done before the feature saves it. Losing power
// right there loses it, so it has to be asked for again.
static void a_part_lost_on_the_doorstep_is_sent_again() {
    Pair w; w.run(10 * SEC); keep(*w.a, 600, "", sound(10), true);
    for (int i = 0; i < 400 && (!count(*w.b, Way::Theirs) || first(*w.b).have < 3); i++) w.run(250);
    sl(*w.b).forget(w.pb, *w.b);  // as good as losing everything so far
    w.run(4 * MIN); CHECK(count(*w.b, Way::Theirs) == 0 && first(*w.a).post == Post::Sending);
    w.run(4 * MIN); CHECK(count(*w.b, Way::Theirs) == 1 && first(*w.b).whole() && first(*w.a).post == Post::There);
}

static void parcels_wait_through_the_night() {
    Pair w(20); w.run(10 * SEC); keep(*w.a, 180, "GOOD NIGHT, SEE IT AT 7", sound(3), true);
    w.run(10 * HOUR); CHECK(sl(*w.b).call().count == 0 && sl(*w.b).to_hear(*w.b).size() == 1 && w.b->display() == DisplayMode::Night);
    w.run(65 * MIN); CHECK(sl(*w.b).call().count == 1);
    CHECK(sl(*w.a).hint(*w.a, 22 * 60 + 30000 * DAY_MIN, true).find("OPENS AFTER 7") != std::string::npos);
}

static void one_that_comes_after_its_time() {
    Pair w; w.run(10 * SEC); w.run(1 * SEC, true, false); keep(*w.a, 30, "", sound(4), true); w.run(3 * HOUR, true, false);
    CHECK(sl(*w.a).items().size() == 1); w.run(3 * MIN);
    CHECK(sl(*w.b).call().count == 1 && sl(*w.b).to_hear(*w.b).size() == 1 && sl(*w.a).items().empty());
}

static void no_room_there_is_said() {
    Pair w; w.run(10 * SEC);
    for (int i = 0; i < 12; i++) { sl(*w.b).hear(w.pb, *w.b, "1\nP " + std::to_string(50 + i) + " 99999999 0 0 X", 0); }
    keep(*w.a, 60, "", sound(3), true); w.run(20 * SEC);
    CHECK(count(*w.b, Way::Theirs) == 12 && first(*w.a).post == Post::NoRoom && pieces(w.pa) == 3 - (sound(3).size() <= 2 * SayLater::PIECE));
    sl(*w.b).forget(w.pb, *w.b); sl(*w.a).try_again(w.pa, first(*w.a)); w.run(20 * SEC);
    CHECK(count(*w.b, Way::Theirs) == 1 && first(*w.b).whole() && first(*w.a).post == Post::There);
    // Their disk fills up part way through.
    keep(*w.a, 60, "", sound(10), true); w.pb.saves_left = 9; w.run(20 * SEC); w.pb.saves_left = -1; w.run(20 * SEC);
    CHECK(sl(*w.a).items().back().post != Post::There || sl(*w.b).items().back().whole());
}

static void nonsense_and_newer_versions_are_ignored() {
    Pair w; w.run(10 * SEC); SayLater &l = sl(*w.b);
    for (std::string s : {"", "1", "2\nP 1 5 0 0 HI", "1\nP", "1\nP x", "1\nP 1 -5 0 0 HI", "1\nP 1 5 9 0 HI", "1\nP 1 5 0 0", "1\nQ 1 2", "1V", "1V 1 0\n", "1V 3 0\nabc",
                          "1\nM 9 100", "1\nG 4\nN 5\nB 6\nL 7\n\n\nM 1"}) l.hear(w.pb, *w.b, s, 0);
    CHECK(l.items().empty());
    l.hear(w.pb, *w.b, "1\nQ 9 new\nP 1 99999999 0 0 \x01h\xffi and this is far far longer than forty letters", 0);
    CHECK(l.items().size() == 1 && l.items()[0].words.size() == 40 && l.items()[0].words[0] == '?');
    l.hear(w.pb, *w.b, "1\nP 2 99999999 2 0 ", 0); l.hear(w.pb, *w.b, "1V 2 -1\nabc", 0); l.hear(w.pb, *w.b, "1V 2 2\nabc", 0);
    l.hear(w.pb, *w.b, "1V 2 1\nabc", 0); l.hear(w.pb, *w.b, "1V 2 1\nxyz", 0); CHECK(l.items()[1].have == 2 && !l.items()[1].whole());
}

static void pairing_afresh_keeps_only_your_own() {
    Pair w; w.run(10 * SEC); keep(*w.a, 60, "MINE", sound(2), false); w.run(5 * SEC); keep(*w.a, 60, "", sound(9), true); keep(*w.b, 60, "", sound(9), true);
    w.run(30 * SEC); CHECK(sl(*w.a).items().size() == 3);
    CHECK(!w.a->pair_new().empty()); w.run(10 * SEC);
    CHECK(sl(*w.a).items().size() == 1 && first(*w.a).words == "MINE" && pieces(w.pa) == 2);
    Solo1 s; CHECK(!s.keep(60, "TO NOBODY", "", true).empty() && s.l().items().empty());
}

// ---- The feature layer, through this feature ----

static void a_feature_waits_while_the_other_is_off_and_leaves_room_for_notes() {
    Pair w; w.run(5 * SEC);
    for (int i = 0; i < 12; i++) { keep(*w.a, 600 + i, "", sound(10, i), true); w.run(6 * SEC, true, false); }
    CHECK(w.a->pal.link.outbox().size() == 3 && w.a->send_note("still room"));
    for (int i = 0; i < 100 && w.a->features.send(w.pa, *w.a, sl(*w.a), "1\nQ") == Sent::Ok; i++) {}
    CHECK(w.a->pal.link.outbox().size() == Link::MAX_WAITING - Features::LEAVE_FREE);
    w.run(10 * MIN); CHECK(count(*w.b, Way::Theirs) == 12 && pieces(w.pb) == 84 && w.read_b.size() == 1);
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
    keep(w.b, 60, "STILL HERE", "", false); w.run(5 * SEC);
    for (int i = 0; i < 6; i++) { Brain b(w.p, SCREEN_W, SCREEN_H, 160); b.begin(); CHECK(!b.features.off()); }  // only unplugged
    w.p.after_crash = true;
    for (int i = 0; i < 3; i++) { Brain b(w.p, SCREEN_W, SCREEN_H, 160); b.begin(); }  // dies at once, three times
    Brain b(w.p, SCREEN_W, SCREEN_H, 160); b.begin();
    CHECK(b.features.off());
    for (int i = 0; i < 400 && b.ringing() == Ringing::No; i++) { w.p.ms += 500; b.tick(); }
    CHECK(b.ringing() == Ringing::Alarm);
    b.features.try_again(w.p, b); CHECK(!b.features.off() && sl(b).items().size() == 1);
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
    return {T(it_calls_at_its_time_and_waits_to_be_heard), T(an_answer_stops_the_second_call), T(next_week_and_later_keep_the_same_one),
            T(nights_are_quiet_unless_you_asked), T(the_clock_being_off_at_that_moment), T(it_waits_for_the_alarm_timer_and_microphone),
            T(the_alarm_and_timer_ring_whatever_happens_here), T(several_at_once_take_turns), T(an_unknown_time_makes_nothing_happen),
            T(midnight_and_days), T(the_hour_that_is_skipped_or_repeated), T(a_new_time_zone_moves_it_with_the_wall), T(twelve_is_the_most),
            T(a_full_disk_keeps_none_of_it), T(a_power_cut_while_keeping_or_deleting), T(a_spoiled_list_does_no_harm),
            T(a_parcel_arrives_early_and_opens_on_time), T(a_quarter_to_nine_is_theirs), T(taking_one_back_or_moving_it), T(taking_it_back_too_late),
            T(one_that_never_left_is_just_deleted), T(parcels_survive_a_bad_relay_and_power_cuts), T(a_part_lost_on_the_doorstep_is_sent_again),
            T(parcels_wait_through_the_night), T(one_that_comes_after_its_time), T(no_room_there_is_said), T(nonsense_and_newer_versions_are_ignored),
            T(pairing_afresh_keeps_only_your_own), T(a_feature_waits_while_the_other_is_off_and_leaves_room_for_notes),
            T(unknown_messages_do_not_block_the_rest), T(a_crash_loop_switches_features_off_but_not_the_clock), T(the_timer_survives_a_restart)};
}
