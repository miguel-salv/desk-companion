// Next Time: dates for one or for both. The feature-layer tests that used the
// example are here too, in terms of this feature.
#include <cstdlib>
#include "core/dates.h"
#include "core/next_time.h"
#include "pair.h"

using Mode = NextCard::Mode;
static const char *const NEW_YORK = "EST5EDT,M3.2.0,M11.1.0", *const LONDON = "GMT0BST,M3.5.0/1,M10.5.0";
static const int64_t H = 3600, D = 86400;

static NextTime &nt(Brain &b) { return *(NextTime *)b.features.find("next"); }
static std::vector<NextCard> cards(Brain &b) { return nt(b).cards(b.utc()); }
static bool is(Brain &b, NextKind k, Mode m, bool shared = true) {
    for (const NextCard &c : cards(b)) if (c.kind == k && c.shared == shared) return c.mode == m;
    return false;
}
static NextCard get(Brain &b, NextKind k) {
    for (const NextCard &c : cards(b)) if (c.kind == k) return c;
    return {};
}
static bool answer(FakePlatform &p, Brain &b, NextKind k, bool yes) { return yes ? nt(b).yes(p, b, get(b, k)) : nt(b).no(p, b, get(b, k)); }
static bool ask(FakePlatform &p, Brain &b, NextKind k, int64_t at) { return nt(b).set(p, b, true, k, {false, at, 0}); }
static NextPlan in_days(Brain &b, int days) { return {true, nt(b).ours().day(b.utc()) + days, 0}; }

// Both clocks have the same cards about the same plans, seen from each side.
static bool agree(Brain &a, Brain &b) {
    auto x = cards(a), y = cards(b);
    if (x.size() != y.size()) return false;
    for (const NextCard &c : x) {
        const NextCard d = get(b, c.kind);
        const Mode want = c.mode == Mode::Ask ? Mode::Asked : c.mode == Mode::Asked ? Mode::Ask : c.mode;
        if (!d.plan.same(c.plan) || d.mode != want || !d.instead_of.same(c.instead_of)) return false;
    }
    return true;
}

// Two clocks in different countries. Midday in New York on 1 July 2026.
struct Apart : Pair {
    std::string toasts_a, toasts_b;
    Apart() { settle(); }
    void settle() {
        b->set_setting("timezone", LONDON);
        nt(*a).opened();
        run(20 * SEC);
    }
    void go(int64_t ms, bool a_on = true, bool b_on = true) {
        for (int64_t t = 0; t < ms; t += SEC) {
            run(SEC, a_on, b_on);
            note(*a, toasts_a); note(*b, toasts_b);
        }
    }
    static void note(Brain &c, std::string &all) {
        const std::string t = nt(c).toast();
        if (!t.empty() && (all.size() < t.size() + 1 || all.substr(all.size() - t.size() - 1) != t + "|")) all += t + "|";
    }
    static bool said(const std::string &all, const char *what) { return all.find(what) != std::string::npos; }
};

// ---- Time zones ----

static void zones_match_the_system() {
    static const char *const all[] = {NEW_YORK, LONDON, "UTC0", "JST-9", "IST-5:30", "<+0545>-5:45", "CET-1CEST,M3.5.0,M10.5.0/3",
        "AEST-10AEDT,M10.1.0,M4.1.0/3", "NZST-12NZDT,M9.5.0,M4.1.0/3", "IST-1GMT0,M10.5.0,M3.5.0/1",
        "<-03>3", "<+1030>-10:30<+11>-11,M10.1.0,M4.1.0", "EET-2EEST,M3.4.4/50,M10.4.4/50", "<+1245>-12:45<+1345>,M9.5.0/2:45,M4.1.0/3:45",
        "EST5EDT", "CST6CDT,J60/2,J300/2", "PST8PDT,59/2,299/2", "<-04>4<-03>,M9.1.6/24,M4.1.6/24"};
    for (const char *tz : all) {
        NextZone z;
        CHECK(z.set(tz));
        timezone_apply(tz);
        int bad = 0;
        for (int64_t t = 1767225600; t < 1767225600 + 4 * 366 * D; t += 1789) {
            const time_t at = (time_t)t;
            struct tm l;
            localtime_r(&at, &l);
            if (z.day(t) != day_number(l) || z.minute(t) != l.tm_hour * 60 + l.tm_min) bad++;
            const int64_t back = z.utc(z.day(t), z.minute(t));  // the same minute, or its first time round
            if (back / 60 != t / 60 && back / 60 != t / 60 - 60 && back / 60 != t / 60 - 30) bad++;
        }
        if (bad) printf("  %s: %d wrong\n", tz, bad);
        CHECK(!bad);
    }
    NextZone z;
    for (const char *tz : {"", "X", "EST", "EST5EDT,M13.1.0,M1.1.0", "EST5EDT,M3.2.0", "EST5EDT,M3.2.0,M11.1.0 ", "EST99", "\n", "<+0"}) CHECK(!z.set(tz));
    CHECK(!z.known());
    z.set(NEW_YORK);
    const int spring = day_number(2027, 3, 14), autumn = day_number(2026, 11, 1);
    CHECK(z.minute(z.utc(spring, 150)) == 210);                                     // 2:30 is skipped, so 3:30
    CHECK(z.utc(autumn, 90) == z.utc(autumn, 0) + 90 * 60);                         // 1:30 the first time
    CHECK(z.utc(spring + 1, 0) - z.utc(spring, 0) == 23 * H && z.utc(autumn + 1, 0) - z.utc(autumn, 0) == 25 * H);
    z.set("<-02>2<-01>,M3.5.0/-1,M10.5.0/0");  // Greenland: 11 PM the night before. Not every system can read this one
    const int64_t change = (int64_t)day_number(2027, 3, 28) * D + H;
    CHECK(z.offset(change - 1) == -2 * H && z.offset(change) == -H);
    for (int d = 20000; d < 60000; d += 13) { const NextDate n = next_date(d); CHECK(day_number(n.year, n.month, n.day) == d); }
}

static void days_are_counted_on_the_calendar_of_each_clock() {
    Apart w;
    NextTime &a = nt(*w.a), &b = nt(*w.b);
    // Over the end of summer time in both places, a week apart: 27 March trip, 8 PM call on 2 November.
    const int nov2 = day_number(2026, 11, 2);
    CHECK(ask(w.pa, *w.a, NextKind::Call, a.ours().utc(nov2, 20 * 60)));
    CHECK(a.set(w.pa, *w.a, true, NextKind::Trip, {true, day_number(2027, 3, 27), 0}));
    w.go(5 * SEC); answer(w.pb, *w.b, NextKind::Call, true); answer(w.pb, *w.b, NextKind::Trip, true); w.go(5 * SEC);
    const NextPlan call = get(*w.a, NextKind::Call).plan, trip = get(*w.b, NextKind::Trip).plan;
    CHECK(a.ours().minute(call.at) == 20 * 60 && b.ours().minute(call.at) == 60 && b.ours().day(call.at) == nov2 + 1);
    CHECK(b.theirs().minute(call.at) == 20 * 60);  // they know our winter time too, though it is July
    const int64_t july1 = a.ours().day(w.pa.utc());
    CHECK(a.days_to(call, w.pa.utc()) == nov2 - july1 && b.days_to(call, w.pb.utc()) == nov2 + 1 - july1);
    CHECK(trip.at == day_number(2027, 3, 27));
    // One step each midnight, never two and never none, right through both changes.
    const int64_t noon = a.ours().utc((int)july1, 720);
    for (int i = 0; i < 200; i++) {
        const int64_t late = a.ours().utc((int)july1 + i, 23 * 60 + 59), early = late + 60;
        CHECK(a.days_to(trip, late) - a.days_to(trip, early) == 1);
        CHECK(a.days_to(trip, noon + i * D) == trip.at - july1 - i);
    }
    // At 8 PM in New York it is already tomorrow in London, so they are a day nearer.
    const int64_t evening = a.ours().utc((int)july1, 20 * 60);
    CHECK(a.days_to(trip, evening) == b.days_to(trip, evening) + 1 && a.days_to(trip, evening, a.theirs()) == b.days_to(trip, evening));
}

static void a_new_time_zone_keeps_the_moment_and_the_date() {
    Apart w;
    const int64_t at = w.pa.utc() + 30 * H;
    ask(w.pa, *w.a, NextKind::Call, at); nt(*w.a).set(w.pa, *w.a, true, NextKind::Visit, in_days(*w.a, 9));
    w.go(5 * SEC); answer(w.pb, *w.b, NextKind::Call, true); answer(w.pb, *w.b, NextKind::Visit, true); w.go(5 * SEC);
    const int64_t day = get(*w.a, NextKind::Visit).plan.at;
    w.a->set_setting("timezone", "JST-9"); w.go(10 * SEC);
    CHECK(get(*w.a, NextKind::Call).plan.at == at && get(*w.a, NextKind::Visit).plan.at == day);
    CHECK(nt(*w.b).theirs().text() == "JST-9");  // and the other clock knows
    CHECK(nt(*w.a).ours().text() == "JST-9" && agree(*w.a, *w.b));
}

// ---- One clock alone ----

static void works_alone_and_unpaired() {
    World w; w.starts_at(2026, 12, 23, 14, 0); w.b.begin(); w.run(10 * SEC);
    NextTime &n = nt(w.b);
    CHECK(n.cards(w.b.utc()).empty() && n.glance(w.b.utc()).what.empty());
    CHECK(!n.set(w.p, w.b, true, NextKind::Call, {false, w.p.utc() + H, 0}));  // nobody to ask
    CHECK(n.set(w.p, w.b, false, NextKind::Trip, in_days(w.b, 21)));
    CHECK(is(w.b, NextKind::Trip, Mode::Ahead, false) && n.glance(w.b.utc()).when == "21 DAYS");
    CHECK(!n.set(w.p, w.b, false, NextKind::Trip, in_days(w.b, -1)) && !n.set(w.p, w.b, false, NextKind::Trip, {}));
    int last = n.walked(get(w.b, NextKind::Trip).plan, w.b.utc());
    CHECK(last == 0);
    for (int d = 1; d <= 20; d++) {
        w.p.ms += DAY; w.run(2 * SEC);
        const int now = n.walked(get(w.b, NextKind::Trip).plan, w.b.utc());
        CHECK(now > last && now <= 940);  // a little nearer every day
        last = now;
    }
    CHECK(n.glance(w.b.utc()).when == "TOMORROW");
    CHECK(n.days_to(get(w.b, NextKind::Trip).plan, w.b.utc()) == 1);
    w.p.ms += DAY; std::string toast;
    for (int i = 0; i < 60 && toast.empty(); i++) { w.run(SEC); toast = n.toast(); }
    CHECK(toast == "TRIP IS TODAY!" && is(w.b, NextKind::Trip, Mode::Now, false) && n.glance(w.b.utc()).when == "TODAY");
    w.run(MIN); CHECK(n.toast().empty());  // once
    w.p.ms += DAY; w.run(2 * SEC); CHECK(is(w.b, NextKind::Trip, Mode::Over, false) && n.glance(w.b.utc()).what.empty());
    w.p.ms += 2 * DAY; w.run(2 * SEC); CHECK(n.cards(w.b.utc()).empty());  // tidies itself away
}

static void an_unknown_time_is_never_guessed() {
    World w; w.b.begin(); w.run(10 * SEC);
    nt(w.b).set(w.p, w.b, false, NextKind::Visit, in_days(w.b, 3));
    w.p.time_server_works = false; w.p.chip = 0;
    Brain b(w.p, SCREEN_W, SCREEN_H, 160); b.begin();
    for (int i = 0; i < 100; i++) { w.p.ms += 500; b.tick(); }
    CHECK(b.utc() == 0 && nt(b).cards(0).size() == 1 && nt(b).cards(0)[0].mode == Mode::Ahead);  // still there
    CHECK(nt(b).glance(0).what.empty() && nt(b).toast().empty());                                // but no count
    CHECK(!nt(b).set(w.p, b, false, NextKind::Call, {false, w.p.utc() + H, 0}));
    w.p.time_server_works = true;
    for (int i = 0; i < 2000; i++) { w.p.ms += 500; b.tick(); }
    CHECK(nt(b).glance(b.utc()).when == "3 DAYS");
}

static void midnight_tonight_and_the_last_hour() {
    World w; w.starts_at(2026, 12, 23, 22, 30); w.b.begin(); w.run(10 * SEC);
    NextTime &n = nt(w.b);
    n.set(w.p, w.b, false, NextKind::Call, {false, w.p.utc() + 3 * H, 0});  // 1:30 AM, so tomorrow by the calendar
    CHECK(n.glance(w.b.utc()).when == "1:30 AM");                          // not "TOMORROW": it's three hours off
    w.run(2 * HOUR + 30 * MIN + 5 * SEC, 5000); CHECK(n.glance(w.b.utc()).when == "30 MIN");
    CHECK(n.toast().empty());
    w.run(40 * MIN, 5000); CHECK(n.glance(w.b.utc()).when == "NOW" && is(w.b, NextKind::Call, Mode::Now, false));
    w.run(HOUR, 5000); CHECK(is(w.b, NextKind::Call, Mode::Over, false));
}

static void chimes_by_day_and_at_night_only_if_asked() {
    for (int run = 0; run < 3; run++) {
        const bool night = run > 0, chosen = run == 2;
        World w; w.starts_at(2026, 12, 23, night ? 21 : 14, 30); w.b.begin(); w.run(10 * SEC);
        NextTime &n = nt(w.b);
        n.set(w.p, w.b, false, NextKind::Call, {false, w.p.utc() + H, 0});
        CHECK(get(w.b, NextKind::Call).chime == !night);
        if (chosen) CHECK(n.toggle_chime(w.p, get(w.b, NextKind::Call)) && get(w.b, NextKind::Call).chime);
        int rang = 0, lit = 0; int64_t when = 0;
        for (int i = 0; i < 3700; i++) {
            w.run(SEC);
            if (n.take_chime() == NextTime::Chime::Soon) { rang++; when = get(w.b, NextKind::Call).plan.at - w.p.utc(); CHECK(n.toast() == "CALL IN 5 MIN"); }
            if (i > 200) lit += w.b.display() == DisplayMode::Awake;
        }
        CHECK(rang == (!night || chosen) && (!rang || (when > 298 && when <= 300)));
        CHECK((lit > 0) == (rang > 0));  // the screen stayed dark all night unless asked
    }
}

static void a_restart_does_not_chime_twice_or_lose_anything() {
    World w; w.b.begin(); w.run(10 * SEC);
    nt(w.b).set(w.p, w.b, false, NextKind::Call, {false, w.p.utc() + 10 * 60, 0}); w.run(6 * MIN);
    w.p.chip = w.p.utc();
    Brain b(w.p, SCREEN_W, SCREEN_H, 160); b.begin();
    int rang = 0;
    for (int i = 0; i < 1000; i++) { w.p.ms += 250; b.tick(); rang += nt(b).take_chime() == NextTime::Chime::Soon; }
    CHECK(!rang && is(b, NextKind::Call, Mode::Now, false));
}

static void again_is_one_touch() {
    Apart w; NextTime &a = nt(*w.a);
    const int oct30 = day_number(2026, 10, 30);
    NextCard c; c.kind = NextKind::Call; c.plan = {false, a.ours().utc(oct30, 20 * 60), 0};
    NextPlan p = a.again(c, c.plan.at + 2 * H);
    CHECK(a.ours().day(p.at) == oct30 + 7 && a.ours().minute(p.at) == 20 * 60 && p.at - c.plan.at == 7 * D + H);  // still 8 PM
    c.kind = NextKind::Birthday; c.plan = {true, day_number(2028, 2, 29), 0};
    p = a.again(c, a.ours().utc(day_number(2028, 3, 1), 600));
    CHECK(p.at == day_number(2029, 3, 1));
    c.kind = NextKind::Visit; CHECK(!a.again(c, w.pa.utc()));
    // The first guess at a time is one when both are up, and never in the past.
    for (int d = 0; d < 400; d++) {
        const int day = a.ours().day(w.pa.utc()) + d, m = a.suggest(NextKind::Call, day, w.pa.utc());
        const int64_t at = a.ours().utc(day, m);
        const int there = a.theirs().minute(at);
        CHECK(at > w.pa.utc() && m >= 480 && there >= 480 && there < 21 * 60);
    }
    CHECK(a.suggest(NextKind::Call, a.ours().day(w.pa.utc()), a.ours().utc(a.ours().day(w.pa.utc()), 23 * 60 + 50)) == 23 * 60 + 55);
}

// ---- Between the two ----

static void asking_and_saying_yes() {
    Apart w;
    const int64_t at = w.pa.utc() + 8 * H;  // 8 PM in New York, 1 AM in London
    CHECK(ask(w.pa, *w.a, NextKind::Call, at));
    CHECK(get(*w.a, NextKind::Call).on_way);
    w.go(10 * SEC);
    CHECK(is(*w.a, NextKind::Call, Mode::Asked) && !get(*w.a, NextKind::Call).on_way);
    CHECK(is(*w.b, NextKind::Call, Mode::Ask) && nt(*w.b).glance(w.b->utc()).what == "CALL?" && nt(*w.a).glance(w.a->utc()).what.empty());
    CHECK(w.said(w.toasts_b, "CALL? TOMORROW 1:00 AM"));
    CHECK(answer(w.pb, *w.b, NextKind::Call, true));
    w.go(10 * SEC);
    CHECK(is(*w.a, NextKind::Call, Mode::Ahead) && agree(*w.a, *w.b) && w.said(w.toasts_a, "THEY SAID YES: CALL"));
    CHECK(nt(*w.a).glance(w.a->utc()).when == "8:00 PM" && nt(*w.b).glance(w.b->utc()).when == "1:00 AM");
    CHECK(w.a->pal.link.outbox().empty() && w.b->pal.link.outbox().empty());
}

static void no_and_other_time_and_off() {
    Apart w; NextTime &a = nt(*w.a), &b = nt(*w.b);
    a.set(w.pa, *w.a, true, NextKind::Visit, in_days(*w.a, 20)); w.go(10 * SEC);
    CHECK(answer(w.pb, *w.b, NextKind::Visit, false)); w.go(10 * SEC);
    CHECK(is(*w.a, NextKind::Visit, Mode::Off) && get(*w.a, NextKind::Visit).declined && cards(*w.b).empty());
    CHECK(w.said(w.toasts_a, "VISIT: NOT THIS TIME") && a.put_away(w.pa, get(*w.a, NextKind::Visit)) && cards(*w.a).empty());
    // Another go, moved by the other, then agreed.
    a.set(w.pa, *w.a, true, NextKind::Visit, in_days(*w.a, 20)); w.go(10 * SEC);
    b.set(w.pb, *w.b, true, NextKind::Visit, in_days(*w.b, 25)); w.go(10 * SEC);
    CHECK(is(*w.a, NextKind::Visit, Mode::Ask) && w.said(w.toasts_a, "NEW DAY FOR THE VISIT?"));
    answer(w.pa, *w.a, NextKind::Visit, true); w.go(10 * SEC);
    CHECK(is(*w.b, NextKind::Visit, Mode::Ahead) && agree(*w.a, *w.b));
    // Asked to move it: what was agreed stays on both clocks until there's an answer.
    const int64_t first = get(*w.a, NextKind::Visit).plan.at;
    a.set(w.pa, *w.a, true, NextKind::Visit, {true, first + 3, 0}); w.go(10 * SEC);
    CHECK(get(*w.b, NextKind::Visit).instead_of.at == first && agree(*w.a, *w.b) && a.glance(w.a->utc()).when == "25 DAYS");
    answer(w.pb, *w.b, NextKind::Visit, false); w.go(10 * SEC);
    CHECK(is(*w.a, NextKind::Visit, Mode::Ahead) && get(*w.a, NextKind::Visit).plan.at == first && w.said(w.toasts_a, "LET'S KEEP IT AS IT WAS") && agree(*w.a, *w.b));
    // Taking it back before they answer
    a.set(w.pa, *w.a, true, NextKind::Visit, {true, first + 5, 0}); w.go(10 * SEC);
    CHECK(answer(w.pa, *w.a, NextKind::Visit, false)); w.go(10 * SEC);
    CHECK(is(*w.b, NextKind::Visit, Mode::Ahead) && agree(*w.a, *w.b));
    // Off altogether
    CHECK(b.call_off(w.pb, *w.b, get(*w.b, NextKind::Visit))); w.go(10 * SEC);
    CHECK(is(*w.a, NextKind::Visit, Mode::Off) && !get(*w.a, NextKind::Visit).declined && cards(*w.b).empty() && w.said(w.toasts_a, "VISIT IS OFF FOR NOW"));
}

static void both_ask_at_once() {
    Apart w;
    const int64_t t = w.pa.utc() + 30 * H;
    ask(w.pa, *w.a, NextKind::Call, t); ask(w.pb, *w.b, NextKind::Call, t - H);  // different: the sooner one stands
    w.go(15 * SEC);
    CHECK(agree(*w.a, *w.b) && is(*w.a, NextKind::Call, Mode::Ask) && get(*w.a, NextKind::Call).plan.at == t - H && get(*w.a, NextKind::Call).clash);
    CHECK(w.said(w.toasts_a, "THEIRS IS SOONER") && w.said(w.toasts_b, "YOURS IS SOONER"));
    answer(w.pa, *w.a, NextKind::Call, true); w.go(10 * SEC);
    CHECK(agree(*w.a, *w.b) && is(*w.b, NextKind::Call, Mode::Ahead));

    ask(w.pa, *w.a, NextKind::Night, t); ask(w.pb, *w.b, NextKind::Night, t);  // the same: that's a yes
    w.go(15 * SEC);
    CHECK(agree(*w.a, *w.b) && is(*w.a, NextKind::Night, Mode::Ahead) && is(*w.b, NextKind::Night, Mode::Ahead));
    CHECK(w.said(w.toasts_a, "YOU BOTH PICKED THE SAME TIME") && w.said(w.toasts_b, "YOU BOTH PICKED THE SAME TIME"));

    // Different kinds don't get in each other's way.
    nt(*w.a).set(w.pa, *w.a, true, NextKind::Trip, in_days(*w.a, 5)); nt(*w.b).set(w.pb, *w.b, true, NextKind::Visit, in_days(*w.b, 6));
    w.go(15 * SEC);
    CHECK(agree(*w.a, *w.b) && is(*w.a, NextKind::Trip, Mode::Asked) && is(*w.a, NextKind::Visit, Mode::Ask));
}

static void crossed_answers_end_the_same_on_both() {
    // Every pair of things two people could do at the same moment, from every
    // starting point, agrees afterwards. So does the pair after that.
    const int64_t H2 = 2 * H;
    auto act = [&](FakePlatform &p, Brain &b, int what, int64_t base) {
        const NextCard c = get(b, NextKind::Call);
        NextTime &n = nt(b);
        if (what == 0) n.yes(p, b, c);
        if (what == 1) n.no(p, b, c);
        if (what == 2) n.call_off(p, b, c);
        if (what >= 3) n.set(p, b, true, NextKind::Call, {false, base + what * H2, 0});
    };
    for (int start = 0; start < 4; start++) for (int x = 0; x < 6; x++) for (int y = 0; y < 6; y++) {
        Apart w;
        const int64_t base = w.pa.utc() + 48 * H;
        if (start) { ask(w.pa, *w.a, NextKind::Call, base); w.run(3 * SEC); }
        if (start >= 2) { answer(w.pb, *w.b, NextKind::Call, true); w.run(3 * SEC); }
        if (start == 3) { ask(w.pb, *w.b, NextKind::Call, base + H); w.run(3 * SEC); }
        CHECK(agree(*w.a, *w.b));
        act(w.pa, *w.a, x, base); act(w.pb, *w.b, y, base); w.run(12 * SEC);
        auto same = [&] {  // "off" cards are a note to one person, so they may differ
            const NextCard p = get(*w.a, NextKind::Call), q = get(*w.b, NextKind::Call);
            const bool pa = p.plan && p.mode != Mode::Off, qa = q.plan && q.mode != Mode::Off;
            return pa == qa && (!pa || (p.plan.same(q.plan) && p.instead_of.same(q.instead_of) && (p.mode == Mode::Ahead) == (q.mode == Mode::Ahead) && (p.mode != q.mode || p.mode == Mode::Ahead)));
        };
        if (!same()) printf("  start %d, %d against %d\n", start, x, y);
        CHECK(same());
        act(w.pa, *w.a, y, base + H); act(w.pb, *w.b, x, base + H); w.run(12 * SEC);
        CHECK(same());
    }
}

static void a_changed_question_is_not_answered_by_mistake() {
    Apart w;
    const int64_t t = w.pa.utc() + 30 * H;
    ask(w.pa, *w.a, NextKind::Call, t); w.go(10 * SEC);
    const NextCard seen = get(*w.b, NextKind::Call);  // what is on their screen
    ask(w.pa, *w.a, NextKind::Call, t + H); w.go(10 * SEC);
    CHECK(!nt(*w.b).yes(w.pb, *w.b, seen) && is(*w.b, NextKind::Call, Mode::Ask));
    CHECK(answer(w.pb, *w.b, NextKind::Call, true)); w.go(10 * SEC);
    CHECK(get(*w.a, NextKind::Call).plan.at == t + H && agree(*w.a, *w.b));
}

static void answers_that_come_too_late() {
    Apart w;
    const int64_t t = w.pa.utc() + 2 * H;
    ask(w.pa, *w.a, NextKind::Call, t); w.go(10 * SEC);
    w.pb.wifi_exists = false; w.go(5 * SEC);
    CHECK(answer(w.pb, *w.b, NextKind::Call, true));
    CHECK(is(*w.b, NextKind::Call, Mode::Ahead) && get(*w.b, NextKind::Call).on_way);  // it says so
    w.go(2 * HOUR);
    CHECK(w.said(w.toasts_b, "CALL SOON, BUT NOT SENT YET") && is(*w.a, NextKind::Call, Mode::Passed) && !w.said(w.toasts_a, "CALL IN"));
    w.go(90 * MIN);
    CHECK(is(*w.b, NextKind::Call, Mode::Over) && get(*w.b, NextKind::Call).late);
    w.pb.wifi_exists = true; w.go(3 * MIN);
    CHECK(is(*w.a, NextKind::Call, Mode::Over) && get(*w.a, NextKind::Call).late && w.said(w.toasts_a, "YES, BUT THE TIME HAS PASSED"));
    // A question that arrives after its own time asks nothing.
    ask(w.pa, *w.a, NextKind::Night, w.pa.utc() + H); w.toasts_b.clear();
    w.go(10 * SEC, true, false); w.go(2 * HOUR, true, false); w.go(2 * MIN);
    CHECK(is(*w.b, NextKind::Night, Mode::Passed) && !w.said(w.toasts_b, "NIGHT") && nt(*w.b).glance(w.b->utc()).what.empty());
    CHECK(!answer(w.pb, *w.b, NextKind::Night, true));
    CHECK(answer(w.pb, *w.b, NextKind::Night, false)); w.go(10 * SEC);
    CHECK(!is(*w.a, NextKind::Night, Mode::Off));  // and nobody is told no about it
    // Only a few minutes late: it's still on.
    ask(w.pa, *w.a, NextKind::Trip, w.pa.utc() + H); w.go(10 * SEC);
}

static void a_yes_just_after_the_start_still_counts() {
    Apart w;
    ask(w.pa, *w.a, NextKind::Call, w.pa.utc() + 10 * 60); w.go(10 * SEC);
    w.pb.wifi_exists = false; answer(w.pb, *w.b, NextKind::Call, true);
    w.go(15 * MIN); CHECK(is(*w.a, NextKind::Call, Mode::Passed));
    w.pb.wifi_exists = true; w.go(4 * MIN);
    CHECK(is(*w.a, NextKind::Call, Mode::Now) && is(*w.b, NextKind::Call, Mode::Now) && w.said(w.toasts_a, "THEY SAID YES"));
}

static void the_sooner_of_two_gives_way_once_it_has_gone() {
    Apart w;
    w.pa.wifi_exists = w.pb.wifi_exists = false; w.go(5 * SEC);
    const int64_t t = w.pa.utc();
    ask(w.pa, *w.a, NextKind::Call, t + H); ask(w.pb, *w.b, NextKind::Call, t + 90 * H);
    w.go(2 * HOUR); w.pa.wifi_exists = w.pb.wifi_exists = true; w.go(3 * MIN);
    CHECK(agree(*w.a, *w.b) && is(*w.a, NextKind::Call, Mode::Ask) && get(*w.a, NextKind::Call).plan.at == t + 90 * H);
}

static void the_other_clock_is_off_for_a_week() {
    Apart w;
    const int64_t t = w.pa.utc() + 10 * D;
    ask(w.pa, *w.a, NextKind::Visit, t); w.go(10 * SEC); answer(w.pb, *w.b, NextKind::Visit, true); w.go(10 * SEC);
    for (int i = 0; i < 40; i++) { ask(w.pa, *w.a, NextKind::Call, w.pa.utc() + (30 + i) * H); w.go(20 * SEC, true, false); }
    CHECK(w.a->pal.link.outbox().size() <= 1 && w.a->send_note("still room"));  // forty changes, one message waiting
    for (int i = 0; i < 6 * 24; i++) { w.pa.ms += 60 * MIN - 5 * SEC; w.pb.ms += 60 * MIN - 5 * SEC; w.go(5 * SEC, true, false); }
    CHECK(nt(*w.a).glance(w.a->utc()).when == "4 DAYS");  // counts down alone
    w.go(3 * MIN);
    CHECK(agree(*w.a, *w.b) && nt(*w.b).glance(w.b->utc()).what == "VISIT");
}

static void power_cuts_and_a_bad_relay_still_agree() {
    Apart w; w.relay.lose = w.relay.repeat = w.relay.shuffle = true;
    const int64_t base = w.pa.utc() + 72 * H;
    uint32_t seed = 5;
    auto dice = [&](uint32_t n) { seed = seed * 1103515245u + 12345u; return (seed >> 16) % n; };
    for (int i = 0; i < 60; i++) {
        const bool first = dice(2);
        FakePlatform &p = first ? w.pa : w.pb; Brain &b = first ? *w.a : *w.b;
        const NextKind k = (NextKind)dice(NEXT_KINDS);
        const NextCard c = get(b, k);
        switch (dice(4)) {
            case 0: nt(b).yes(p, b, c); break;
            case 1: nt(b).no(p, b, c); break;
            default: ask(p, b, k, base + dice(8) * H);
        }
        w.run((1 + dice(8)) * SEC);
        if (dice(5) == 0) { p.chip = p.utc() - p.ms / 1000; const bool who = dice(2); w.pa.chip = w.pb.chip = 0; w.power(who, !who); w.run(5 * SEC); }
    }
    w.relay.lose = false; w.run(15 * MIN);
    for (int k = 0; k < NEXT_KINDS; k++) {
        const NextCard x = get(*w.a, (NextKind)k), y = get(*w.b, (NextKind)k);
        if (x.mode == Mode::Off || y.mode == Mode::Off) continue;
        CHECK(x.plan.same(y.plan) && x.instead_of.same(y.instead_of) && x.on_way == false);
    }
    CHECK(w.a->pal.link.outbox().empty() && w.b->pal.link.outbox().empty());
}

static void a_full_disk_refuses_and_a_lost_message_is_made_up_for() {
    Apart w;
    w.pa.storage_works = false;
    CHECK(!ask(w.pa, *w.a, NextKind::Call, w.pa.utc() + 30 * H) && cards(*w.a).empty() && nt(*w.a).toast() == "COULD NOT SAVE IT");
    CHECK(!nt(*w.a).set(w.pa, *w.a, false, NextKind::Trip, in_days(*w.a, 3)) && cards(*w.a).empty());
    w.pa.storage_works = true;
    CHECK(ask(w.pa, *w.a, NextKind::Call, w.pa.utc() + 30 * H)); w.go(10 * SEC);
    // The other clock hears a change but its power goes before it can save it.
    const std::string before = w.pb.files["f-next-dates"];
    ask(w.pa, *w.a, NextKind::Call, w.pa.utc() + 40 * H); w.go(10 * SEC);
    CHECK(agree(*w.a, *w.b));
    w.pb.files["f-next-dates"] = before; w.power(false, true); w.go(30 * SEC);
    CHECK(agree(*w.a, *w.b) && is(*w.b, NextKind::Call, Mode::Ask));
    CHECK(w.a->pal.link.outbox().empty() && w.b->pal.link.outbox().empty());  // and it stops there
    const size_t sent = w.relay.seen.size(); w.go(MIN);
    int posts = 0; for (size_t i = sent; i < w.relay.seen.size(); i++) posts += w.relay.seen[i].find(" m") != std::string::npos;
    CHECK(!posts);
}

static void power_cut_at_every_save() {
    for (int saves = 0; saves < 14; saves++) {
        Apart w;
        w.pa.saves_left = saves;  // the disk stops taking anything after this many, then the power goes
        ask(w.pa, *w.a, NextKind::Call, w.pa.utc() + 30 * H); w.run(3 * SEC);
        answer(w.pb, *w.b, NextKind::Call, true); w.run(3 * SEC);
        w.pa.saves_left = -1; w.power(true, false); w.run(3 * MIN);
        CHECK(agree(*w.a, *w.b));
        CHECK(!w.a->features.off() && w.a->clock.known());
    }
}

static void strange_and_newer_messages() {
    Apart w; NextTime &a = nt(*w.a);
    const std::string t = std::to_string(w.pa.utc() + 30 * H);
    for (const std::string &s : std::vector<std::string>{"", "x", "0 UTC0\n", "1", "1 EST5EDT\n0", "1 -\n0 5 0 0 0 5 0 0 5 0\n", "1 bad zone\n99 1 0 0 0 0 0 0 0 0\n",
             "1 UTC0\n-1 1 0 0 0 0 0 0 0 0", "1 UTC0\n0 4294967295 0 0 0 0 0 0 " + t + " 0", "1 UTC0\n0 nonsense", std::string(5000, '9'), std::string("1 \0\n0 1", 8)})
        a.hear(w.pa, *w.a, s, 0);
    for (const NextCard &c : cards(*w.a)) CHECK(!c.plan);
    // From a later version: more at the end of each line, another kind, and a line we can't read.
    a.hear(w.pa, *w.a, "7 " + std::string(LONDON) + " extra\n0 900 0 0 0 0 0 0 " + t + " 0 more words\n12 1 0 0 0 0 0 0 " + t + " 0\nnew thing\n", 0);
    CHECK(is(*w.a, NextKind::Call, Mode::Ask) && cards(*w.a).size() == 1);
    a.hear(w.pa, *w.a, "1 " + std::string(LONDON) + "\n0 899 0 0 0 0 0 0 0 0\n", 0);  // older than what we have
    CHECK(is(*w.a, NextKind::Call, Mode::Ask));
    // Nonsense saved: it starts anyway, and keeps what it can read.
    w.pa.files["f-next-dates"] = "Z\nS 0 1 2\nQ\nO 3 1 " + std::to_string(in_days(*w.a, 4).at) + " 1 -1 0 0\nO 99 1 1 1\nS";
    w.power(true, false); w.go(10 * SEC);
    CHECK(cards(*w.a).size() >= 1 && is(*w.a, NextKind::Trip, Mode::Ahead, false));
}

static void quiet_at_night_and_told_in_the_morning() {
    Apart w;
    w.go(9 * HOUR);  // 9 PM in New York, 2 AM in London
    CHECK(w.b->quiet());
    ask(w.pa, *w.a, NextKind::Night, w.pa.utc() + 20 * H); w.toasts_b.clear(); w.go(4 * HOUR);
    CHECK(w.toasts_b.empty() && w.b->display() == DisplayMode::Night && is(*w.b, NextKind::Night, Mode::Ask));
    w.power(false, true); w.settle(); w.go(2 * HOUR);
    CHECK(w.said(w.toasts_b, "DATE NIGHT? "));
}

static void pairing_afresh_drops_only_what_was_shared() {
    Apart w;
    nt(*w.a).set(w.pa, *w.a, false, NextKind::Birthday, in_days(*w.a, 30));
    ask(w.pa, *w.a, NextKind::Call, w.pa.utc() + 30 * H); w.go(10 * SEC); answer(w.pb, *w.b, NextKind::Call, true); w.go(10 * SEC);
    const std::string code = w.a->pair_new(); CHECK(w.b->pair_with(code)); w.go(5 * SEC); nt(*w.b).opened(); w.go(30 * SEC);
    CHECK(cards(*w.a).size() == 1 && is(*w.a, NextKind::Birthday, Mode::Ahead, false) && cards(*w.b).empty());
    CHECK(nt(*w.b).theirs().text() == NEW_YORK && nt(*w.a).theirs().text() == LONDON);  // told again
    ask(w.pb, *w.b, NextKind::Call, w.pb.utc() + 30 * H); w.go(10 * SEC); CHECK(is(*w.a, NextKind::Call, Mode::Ask) && !is(*w.b, NextKind::Call, Mode::Ask));
}

static void alarm_and_timer_ring_while_it_is_busy_or_failing() {
    World w; w.starts_at(2026, 7, 1, 6, 50); w.b.begin(); w.run(5 * SEC);
    w.b.alarm.hour = 7; w.b.alarm.minute = 0; w.b.alarm.on = true; w.b.alarm_changed();
    w.b.timer.minutes = 12; w.b.timer.seconds = 0; w.b.timer.start(w.p.ms);
    NextTime &n = nt(w.b);
    n.set(w.p, w.b, false, NextKind::Call, {false, w.p.utc() + 14 * 60, 0});  // its chime lands on the alarm
    if (!get(w.b, NextKind::Call).chime) n.toggle_chime(w.p, get(w.b, NextKind::Call));
    w.b.feature_busy(true); w.p.storage_works = false;
    bool alarm = false, timer = false, chimed = false;
    for (int i = 0; i < 15 * 60; i++) {
        w.run(SEC);
        n.hear(w.p, w.b, "1 UTC0\n0 " + std::to_string(i + 1) + " 0 0 0 0 0 0 " + std::to_string(w.p.utc() + 9000 + i) + " 0\n", 0);
        if (w.b.ringing() == Ringing::Alarm) { alarm = true; CHECK(n.toast().empty() || chimed); if (i % 90 == 0) w.b.dismiss(); }
        else if (w.b.ringing() == Ringing::Timer) { timer = true; w.b.dismiss(); }
        chimed |= n.take_chime() == NextTime::Chime::Soon;
    }
    CHECK(alarm && timer && chimed);  // the chime waited its turn, and nothing was lost
}

// ---- The feature layer itself, moved here from the example ----

static void a_feature_reaches_the_other_clock_and_leaves_room() {
    Pair w; w.run(20 * SEC);
    CHECK(w.pa.files.count("f-next-dates") == 0);  // nothing is saved or sent until someone opens it
    CHECK(nt(*w.a).theirs().known() && nt(*w.a).theirs().text() != NEW_YORK && nt(*w.a).theirs().offset(w.pa.utc()) == -4 * H);  // a guess
    nt(*w.a).opened(); w.run(20 * SEC);
    CHECK(nt(*w.a).theirs().text() == NEW_YORK && nt(*w.b).theirs().text() == NEW_YORK && w.a->pal.link.outbox().empty());
    for (int i = 0; i < 100; i++) { w.a->features.send(w.pa, *w.a, nt(*w.a), "1 -\n"); w.run(SEC, true, false); }
    CHECK(w.a->pal.link.outbox().size() == Link::MAX_WAITING - Features::LEAVE_FREE && w.a->send_note("still room"));
    w.run(5 * MIN);
    CHECK(w.read_b.size() == 1 && w.a->pal.link.outbox().empty());
}

static void unknown_messages_do_not_block_the_rest() {
    Pair w; w.run(20 * SEC);
    w.a->pal.link.send(w.pa, Kind::App, "nobody\nhello", 0);
    w.a->pal.link.send(w.pa, Kind::App, "no line break", 0);
    w.a->pal.link.send(w.pa, (Kind)99, "from the future", 0);
    w.a->send_note("after them");
    w.run(30 * SEC);
    CHECK(w.read_b.size() == 1 && w.b->pal.link.inbox().empty() && w.a->pal.link.outbox().empty());
}

std::vector<Test> next_time_tests() {
    return {T(zones_match_the_system), T(days_are_counted_on_the_calendar_of_each_clock), T(a_new_time_zone_keeps_the_moment_and_the_date),
            T(works_alone_and_unpaired), T(an_unknown_time_is_never_guessed), T(midnight_tonight_and_the_last_hour),
            T(chimes_by_day_and_at_night_only_if_asked), T(a_restart_does_not_chime_twice_or_lose_anything), T(again_is_one_touch),
            T(asking_and_saying_yes), T(no_and_other_time_and_off), T(both_ask_at_once), T(crossed_answers_end_the_same_on_both),
            T(a_changed_question_is_not_answered_by_mistake), T(answers_that_come_too_late), T(a_yes_just_after_the_start_still_counts),
            T(the_sooner_of_two_gives_way_once_it_has_gone), T(the_other_clock_is_off_for_a_week), T(power_cuts_and_a_bad_relay_still_agree),
            T(a_full_disk_refuses_and_a_lost_message_is_made_up_for), T(power_cut_at_every_save), T(strange_and_newer_messages),
            T(quiet_at_night_and_told_in_the_morning), T(pairing_afresh_drops_only_what_was_shared),
            T(alarm_and_timer_ring_while_it_is_busy_or_failing), T(a_feature_reaches_the_other_clock_and_leaves_room),
            T(unknown_messages_do_not_block_the_rest)};
}
