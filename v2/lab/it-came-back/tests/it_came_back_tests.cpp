// It Came Back, and the feature layer under it (what was in feature_tests.cpp).
#include "core/it_came_back.h"
#include <algorithm>
#include <cstdlib>
#include <set>
#include "core/doodle.h"
#include "core/voice.h"
#include "pair.h"

using Item = ItCameBack::Item;
using Result = ItCameBack::Result;
static ItCameBack &back(Brain &b) { return *(ItCameBack *)b.features.find("back"); }

static std::string doodle(int n = 0) {
    Doodle d;
    d.start(1, 40 + n, 50);
    for (int i = 0; i < 60; i++) d.extend(40 + n + i * 6, 50 + i % 7 * 20);
    return d.encode();
}
static std::string voice(int ms = 10000) {
    Voice v((size_t)VOICE_RATE * ms / 1000);
    for (size_t i = 0; i < v.size(); i++) v[i] = (int16_t)(i * 37 % 9000);
    return voice_pack(v);
}

// Days pass, with both clocks looked at for a few seconds in each.
static void days(Pair &w, int n, bool a_on = true, bool b_on = true, const std::function<void()> &each = nullptr) {
    for (int i = 0; i < n; i++) {
        w.pa.ms += DAY; w.pb.ms += DAY;
        w.run(8 * SEC, a_on, b_on);
        if (each) each();
    }
}
static void catch_up(Pair &w) { w.run(3 * MIN); }
// Waits for a message to open on this clock, without closing it.
static bool opens(Pair &w, Brain &b) {
    for (int i = 0; i < 40 && !b.pal.reading(); i++) w.run(SEC, true, true, false);
    return b.pal.reading() != nullptr;
}
// One clock sends it, and it is kept on the other.
static uint64_t keep_one(Pair &w, bool a_sends, const std::string &body, Kind kind = Kind::Note) {
    Brain &from = a_sends ? *w.a : *w.b, &to = a_sends ? *w.b : *w.a;
    FakePlatform &p = a_sends ? w.pb : w.pa;
    CHECK(kind == Kind::Note ? from.send_note(body) : kind == Kind::Doodle ? from.send_doodle(body) : from.send_voice(body));
    if (!opens(w, to)) { CHECK(!"it never opened"); return 0; }
    const uint64_t id = ItCameBack::reading_id(to);
    CHECK(back(to).keep(p, to) == Result::Kept && back(to).has(id));
    to.close_note();
    return id;
}
static bool same_boxes(Pair &w) { return back(*w.a).box() == back(*w.b).box(); }
static uint64_t star(Brain &b) { const Item *i = back(b).star(b); return i ? i->id : 0; }
static std::string id_text(uint64_t id) { char s[20]; snprintf(s, sizeof s, "%016llx", (unsigned long long)id); return s; }
static void fill(Pair &w, int n) { for (int i = 0; i < n; i++) keep_one(w, i % 2, "memory " + std::to_string(i)); catch_up(w); }
// Kept straight into one clock's box, as if weeks ago.
static uint64_t put_in(FakePlatform &p, Brain &b, uint64_t id, int days_ago, const std::string &text = "hello") {
    const int64_t at = b.utc() - days_ago * ItCameBack::DAY_S;
    CHECK(back(b).keep(p, id, Kind::Note, text, at, at) == Result::Kept);
    return id;
}

// ---- Keeping ----

static void keeping_puts_a_copy_on_both_clocks() {
    Pair w; w.run(5 * SEC);
    const std::string v = voice(), d = doodle();
    const uint64_t note = keep_one(w, true, "under the blue cup"), draw = keep_one(w, false, d, Kind::Doodle), talk = keep_one(w, true, v, Kind::Voice);
    catch_up(w);
    CHECK(back(*w.a).box().size() == 3 && same_boxes(w) && w.a->pal.link.outbox().empty() && w.b->pal.link.outbox().empty());
    for (auto &[id, body] : std::map<uint64_t, std::string>{{note, "under the blue cup"}, {draw, d}, {talk, v}}) {
        const Item *a = back(*w.a).find(id), *b = back(*w.b).find(id);
        if (!a || !b) { CHECK(!"missing"); continue; }
        CHECK(back(*w.a).body(w.pa, *a) == body && back(*w.b).body(w.pb, *b) == body);
        CHECK(a->mine != b->mine && a->mine == (id != draw) && a->sent == b->sent && a->kept == b->kept && a->kind == b->kind);
    }
    w.power(true, true); w.run(10 * SEC);
    CHECK(back(*w.a).box().size() == 3 && same_boxes(w));
}

static void a_mistaken_keep_can_be_undone_and_is_never_sent() {
    Pair w; w.run(5 * SEC);
    w.a->send_note("oops"); CHECK(opens(w, *w.b));
    CHECK(back(*w.b).keep(w.pb, *w.b) == Result::Kept && back(*w.b).keep(w.pb, *w.b) == Result::Kept);  // twice is once
    w.run(2 * MIN, true, true, false);  // still open, so not sent yet
    CHECK(back(*w.b).box().size() == 1 && back(*w.a).box().empty());
    back(*w.b).take_out(w.pb, *w.b);
    CHECK(back(*w.b).box().empty());
    CHECK(back(*w.b).keep(w.pb, *w.b) == Result::Kept);  // and changed again
    back(*w.b).take_out(w.pb, *w.b);
    catch_up(w);
    CHECK(back(*w.a).box().empty() && back(*w.b).box().empty());
    for (auto &f : w.pb.files) CHECK(f.first.find("f-back-") != 0 || f.first == "f-back-box");  // nothing left behind
}

static void keeping_never_holds_up_the_inbox() {
    Pair w; w.run(5 * SEC);
    for (int i = 0; i < 12; i++) keep_one(w, true, voice(9000 + i * 10), Kind::Voice);
    // B now has a pile to send back. A note from B goes in front of nearly all of it.
    w.read_a.clear();
    CHECK(w.b->send_note("dinner?"));
    w.run(30 * SEC);
    CHECK(w.read_a.size() == 1 && back(*w.a).box().size() < 12);
    w.relay.up = false; w.run(MIN);
    CHECK(w.b->pal.link.outbox().size() <= 1);  // never a queue while the other is away
    for (int i = 0; i < 15; i++) CHECK(w.b->send_note("n" + std::to_string(i)));
    w.relay.up = true; w.run(10 * MIN);
    CHECK(w.read_a.size() == 16 && w.read_a.back() == "n14" && same_boxes(w) && back(*w.a).box().size() == 12);
}

static void its_own_messages_are_not_counted_as_yours() {
    Pair w; w.run(5 * SEC);
    keep_one(w, true, "one");
    w.relay.up = false; w.run(MIN);
    w.relay.up = true; w.relay.boxes.clear();
    w.run(5 * SEC, false, true);
    CHECK(w.b->pal.delivery(w.pb.ms) == "");
    w.run(MIN, false, true);
    CHECK(w.b->pal.link.outbox().size() == 1 && w.b->pal.delivery(w.pb.ms) == "");
    CHECK(w.b->send_note("hello"));
    CHECK(w.b->pal.delivery(w.pb.ms).rfind("1 ", 0) == 0);
}

static void what_cannot_be_shown_cannot_be_kept() {
    Pair w; w.run(5 * SEC);
    CHECK(back(*w.b).keep(w.pb, *w.b) == Result::Nothing);  // nothing is open
    CHECK(back(*w.b).keep(w.pb, 5, Kind::Doodle, "junk", 0, 0) == Result::Nothing);
    CHECK(back(*w.b).keep(w.pb, 5, Kind::Hi, "x", 0, 0) == Result::Nothing);
    CHECK(back(*w.b).keep(w.pb, 5, Kind::Note, "", 0, 0) == Result::Nothing && back(*w.b).box().empty());
}

// ---- Coming back ----

static void the_same_one_comes_back_on_both_and_not_too_often() {
    Pair w; w.run(5 * SEC);
    fill(w, 30);
    CHECK(same_boxes(w) && back(*w.a).box().size() == 30);
    int day = 0, seen = 0, alike = 0, last_day = -99, closest = 999, longest = 0;
    uint64_t before = 0;
    std::map<uint64_t, int> when;
    days(w, 370, true, true, [&] {
        day++;
        const uint64_t a = star(*w.a), b = star(*w.b);
        if (day < 20) CHECK(!a && !b);  // nothing in the first weeks
        if (!a || a == before) return;
        seen++;
        alike += a == b;
        if (last_day > 0) { closest = std::min(closest, day - last_day); longest = std::max(longest, day - last_day); }
        last_day = day;
        if (when.count(a)) CHECK(day - when[a] >= 12 * 7);
        when[a] = day;
        before = a;
        back(*w.a).opened(w.pa); back(*w.b).opened(w.pb);
        CHECK(!star(*w.a) && !star(*w.b));  // once opened, it is only in the box
    });
    CHECK(seen >= 28 && seen <= 45 && alike == seen && closest >= 2 && longest <= 40);
    CHECK((int)when.size() > 14);
}

static void a_small_box_is_mostly_quiet() {
    Pair w; w.run(5 * SEC);
    fill(w, 2);
    int seen = 0;
    uint64_t before = 0;
    days(w, 180, true, true, [&] { const uint64_t a = star(*w.a); if (a && a != before) seen++; before = a; });
    CHECK(seen >= 2 && seen <= 4);
}

static void nothing_shows_at_night_or_while_paused() {
    Pair w; w.run(5 * SEC);
    put_in(w.pa, *w.a, 77, 60); catch_up(w);
    back(*w.a).debug(w.pa, *w.a, "star");
    CHECK(star(*w.a) == 77);
    while (w.a->hour() != 22) { w.pa.ms += 10 * MIN; w.pb.ms += 10 * MIN; w.a->tick(); w.b->tick(); }
    CHECK(!star(*w.a) && w.a->quiet());
    while (w.a->hour() != 8) { w.pa.ms += 10 * MIN; w.pb.ms += 10 * MIN; w.a->tick(); w.b->tick(); }
    CHECK(star(*w.a) == 77);  // still there in the morning
    back(*w.a).pause(w.pa, true);
    CHECK(!star(*w.a));
    w.power(true, false); w.run(10 * SEC);
    CHECK(back(*w.a).paused() && !star(*w.a) && back(*w.a).box().size() == 1);
}

static void one_not_opened_goes_away_by_itself() {
    Pair w; w.run(5 * SEC);
    put_in(w.pa, *w.a, 77, 60); catch_up(w);
    back(*w.a).debug(w.pa, *w.a, "star");
    CHECK(star(*w.a) == 77);
    days(w, 16);
    CHECK(!star(*w.a) && back(*w.a).has(77));
}

static void it_carries_on_alone_and_agrees_again_later() {
    Pair w; w.run(5 * SEC);
    fill(w, 40);
    int alone = 0;
    uint64_t before = 0;
    days(w, 90, true, false, [&] { const uint64_t a = star(*w.a); if (a && a != before) alone++; before = a; });
    CHECK(alone >= 4 && w.a->pal.link.outbox().size() <= 1);
    int both = 0, alike = 0;
    before = 0;
    days(w, 200, true, true, [&] {
        const uint64_t a = star(*w.a), b = star(*w.b);
        if (!a || a == before) return;
        before = a; both++; alike += a == b;
    });
    CHECK(both > 12 && alike >= both - 2);
}

static void different_boxes_still_choose_the_same() {
    Pair w; w.run(5 * SEC);
    fill(w, 20);
    // A has six that B will never have, and the other way round.
    w.relay.up = false;
    for (int i = 0; i < 6; i++) {
        put_in(w.pa, *w.a, 1000 + i, 30);
        put_in(w.pb, *w.b, 2000 + i, 30);
        back(*w.a).hear(w.pa, *w.a, "G " + id_text(1000 + i) + " 0", 0);  // as if each had already said no
        back(*w.b).hear(w.pb, *w.b, "G " + id_text(2000 + i) + " 0", 0);
    }
    for (int i = 0; i < 3; i++) back(*w.a).let_go(w.pa, back(*w.a).box()[(size_t)i], false);
    w.relay.up = true;
    catch_up(w);
    int both = 0, alike = 0;
    uint64_t before = 0;
    days(w, 200, true, true, [&] {
        const uint64_t a = star(*w.a), b = star(*w.b);
        if (!a || a == before) return;
        before = a; both++; alike += a == b;
    });
    CHECK(!same_boxes(w) && both > 12 && alike >= both / 3);
}

static void a_year_ago_is_said_and_preferred() {
    World w; w.starts_at(2027, 3, 9, 12, 0); w.b.begin(); w.run(10 * SEC);
    Item i;
    struct tm t = {};
    t.tm_year = 126; t.tm_mon = 2; t.tm_mday = 10; t.tm_hour = 12; t.tm_isdst = -1;
    i.sent = mktime(&t);
    CHECK(ItCameBack::when(i, w.b.utc()) == "A YEAR AGO THIS WEEK" && ItCameBack::year(i, w.b.utc()) == "");
    CHECK(ItCameBack::when(i, w.b.utc() + 40 * 86400) == "A TUESDAY IN MARCH" && ItCameBack::year(i, w.b.utc() + 40 * 86400) == "2026");
    CHECK(ItCameBack::when(i, i.sent + 40 * 86400) == "A TUESDAY IN MARCH" && ItCameBack::year(i, i.sent + 40 * 86400) == "");
    CHECK(ItCameBack::short_date(i) == "MAR 10");
    CHECK(ItCameBack::when(Item(), w.b.utc()) == "A WHILE AGO" && ItCameBack::short_date(Item()) == "" && ItCameBack::year(Item(), w.b.utc()) == "");
    // Among fifty others, the one from a year ago is chosen.
    for (int n = 0; n < 50; n++) put_in(w.p, w.b, 100 + n, 60 + n);
    put_in(w.p, w.b, 7, 351);
    std::set<uint64_t> seen;
    const int64_t began = w.b.utc();
    for (int d = 0; d < 25; d++) { w.p.ms += DAY; w.run(5 * SEC); seen.insert(star(w.b)); }
    bool chance = false;  // unless that was one of the weeks with nothing
    const uint64_t s = ItCameBack::seed(w.b);
    for (int32_t k = (int32_t)(began / ItCameBack::WEEK_S); k * ItCameBack::WEEK_S < w.b.utc(); k++) {
        const int64_t days = (ItCameBack::due(s, k) - (began - 351 * 86400LL)) / 86400;
        chance |= days >= 362 && days <= 368 && !ItCameBack::nothing_this_week(s, k);
    }
    CHECK(chance == (seen.count(7) > 0));
}

// ---- Letting go ----

static void let_go_here_and_theirs_is_untouched() {
    Pair w; w.run(5 * SEC);
    fill(w, 5);
    const uint64_t id = back(*w.a).box()[2];
    back(*w.a).let_go(w.pa, id, false);
    catch_up(w);
    CHECK(!back(*w.a).find(id) && back(*w.b).has(id) && !back(*w.b).find(id)->asleep);
    CHECK(!w.pa.files.count("f-back-" + id_text(id) + ".0") && w.pb.files.count("f-back-" + id_text(id) + ".0"));
    bool theirs = false;
    days(w, 300, true, true, [&] { CHECK(star(*w.a) != id && !back(*w.a).find(id)); theirs |= star(*w.b) == id; });
    CHECK(theirs);  // they still love it
}

static void let_go_on_both_never_comes_back_but_nothing_of_theirs_is_deleted() {
    Pair w; w.run(5 * SEC);
    fill(w, 5);
    const uint64_t id = back(*w.a).box()[1];
    back(*w.a).debug(w.pa, *w.a, "star 1"); back(*w.b).debug(w.pb, *w.b, "star 1");
    CHECK(star(*w.a) == id && star(*w.b) == id);
    back(*w.a).let_go(w.pa, id, true);
    CHECK(!star(*w.a));
    catch_up(w);
    CHECK(!star(*w.b) && back(*w.b).has(id) && back(*w.b).find(id)->asleep);
    CHECK(!back(*w.b).body(w.pb, *back(*w.b).find(id)).empty());
    days(w, 300, true, true, [&] { CHECK(star(*w.a) != id && star(*w.b) != id && !back(*w.a).find(id)); });
}

static void both_let_go_of_the_same_one_at_once() {
    Pair w; w.run(5 * SEC);
    fill(w, 3);
    const uint64_t id = back(*w.a).box()[0];
    back(*w.a).let_go(w.pa, id, true); back(*w.b).let_go(w.pb, id, false);
    catch_up(w);
    CHECK(!back(*w.a).find(id) && !back(*w.b).find(id) && same_boxes(w) && back(*w.a).box().size() == 2);
}

static void let_go_while_the_other_is_away() {
    Pair w; w.run(5 * SEC);
    // Kept, half sent, and let go before the rest had gone.
    const uint64_t id = keep_one(w, true, voice(), Kind::Voice);
    for (int i = 0; i < 40 && back(*w.b).find(id)->shared < 3; i++) w.run(SEC);
    CHECK(back(*w.b).find(id)->shared >= 3);
    back(*w.b).let_go(w.pb, id, true);
    catch_up(w);
    CHECK(!back(*w.a).find(id) && !back(*w.b).find(id));
    for (auto &f : w.pa.files) CHECK(f.first.rfind("f-back-", 0) != 0 || f.first == "f-back-box");
    // Weeks late.
    const uint64_t two = keep_one(w, true, "two");
    catch_up(w);
    w.run(5 * SEC, false, true);
    back(*w.b).let_go(w.pb, two, true);
    days(w, 30, false, true);
    CHECK(back(*w.a).has(two));
    catch_up(w);
    CHECK(back(*w.a).find(two)->asleep);
}

static void a_late_copy_cannot_undo_letting_go() {
    Pair w; w.run(5 * SEC);
    fill(w, 2);
    const uint64_t id = back(*w.a).box()[0];
    back(*w.a).let_go(w.pa, id, false);
    catch_up(w);
    back(*w.b).hear(w.pb, *w.b, "W " + id_text(id), 0);
    catch_up(w);  // sent again, by some mix-up
    CHECK(!back(*w.a).find(id) && back(*w.b).has(id) && back(*w.b).find(id)->unwanted);
}

// ---- Room ----

static void a_full_box_says_so_and_deletes_nothing() {
    Pair w; w.run(5 * SEC);
    w.relay.up = false;
    for (size_t i = 0; i < ItCameBack::MAX_KEPT; i++) put_in(w.pb, *w.b, 5000 + i, 40);
    for (size_t i = 0; i < 20; i++) put_in(w.pa, *w.a, 9000 + i, 40);
    CHECK(back(*w.b).almost_full() && !back(*w.a).almost_full());
    w.relay.up = true; w.run(MIN);
    w.a->send_note("one more"); CHECK(opens(w, *w.b));
    const size_t had = back(*w.b).box().size();
    CHECK(back(*w.b).keep(w.pb, *w.b) == Result::Full && back(*w.b).box().size() >= had && w.b->pal.reading());
    w.b->pal.put_down();  // to look for one to let go
    CHECK(!w.b->pal.reading() && w.b->pal.unread() == 1);
    w.run(20 * MIN);
    CHECK(back(*w.b).box().size() == 170 && same_boxes(w));  // what they kept meanwhile still fits
}

static void voice_notes_have_their_own_limit() {
    Pair w; w.run(5 * SEC);
    const std::string v = voice(700);
    for (size_t i = 0; i < ItCameBack::MAX_VOICES; i++) CHECK(back(*w.a).keep(w.pa, 1 + i, Kind::Voice, v, 0, w.a->utc()) == Result::Kept);
    CHECK(back(*w.a).keep(w.pa, 99, Kind::Voice, v, 0, w.a->utc()) == Result::Full);
    CHECK(back(*w.a).keep(w.pa, 99, Kind::Note, "but a note fits", 0, w.a->utc()) == Result::Kept);
    back(*w.a).let_go(w.pa, 5, false);
    CHECK(back(*w.a).keep(w.pa, 98, Kind::Voice, v, 0, w.a->utc()) == Result::Kept);
}

static void a_full_disk_loses_nothing() {
    for (int left = 0; left < 11; left++) {
        Pair w; w.run(5 * SEC);
        put_in(w.pb, *w.b, 3, 40);
        w.a->send_voice(voice()); CHECK(opens(w, *w.b));
        w.pb.saves_left = left;
        const Result r = back(*w.b).keep(w.pb, *w.b);
        CHECK(r == (left >= 10 ? Result::Kept : Result::NotSaved) && back(*w.b).box().size() == (left >= 10 ? 2u : 1u));
        w.pb.saves_left = -1;
        CHECK(w.b->pal.reading() && back(*w.b).keep(w.pb, *w.b) == Result::Kept);
        w.b->close_note();
        catch_up(w);
        CHECK(same_boxes(w) && back(*w.a).box().size() == 2);
    }
    // Letting go works on a full disk, and is written down once there is room.
    Pair w; w.run(5 * SEC);
    fill(w, 2);
    const uint64_t id = back(*w.a).box()[0];
    w.pa.storage_works = false;
    back(*w.a).let_go(w.pa, id, false);
    CHECK(!back(*w.a).find(id));
    w.run(10 * SEC); w.pa.storage_works = true; w.run(MIN);
    w.power(true, false); w.run(10 * SEC);
    CHECK(!back(*w.a).find(id) && back(*w.a).box().size() == 1);
}

static void a_copy_that_could_not_be_saved_is_asked_for_again() {
    Pair w; w.run(5 * SEC);
    for (int i = 0; i < 6; i++) put_in(w.pb, *w.b, 300 + i, 40, "kept " + std::to_string(i));
    w.pa.storage_works = false; w.run(20 * SEC);
    w.pa.storage_works = true; catch_up(w);
    CHECK(same_boxes(w));  // the link held on to them
    // But if some were lost between arriving and being saved, B believes A has them.
    w.pa.files.erase("f-back-box");
    w.power(true, false); w.run(10 * SEC);
    CHECK(back(*w.a).box().empty() && back(*w.b).box().size() == 6);
    days(w, 300);
    CHECK(same_boxes(w));
}

static void damaged_files_never_show() {
    Pair w; w.run(5 * SEC);
    put_in(w.pa, *w.a, 77, 60); w.relay.up = false;
    for (auto &f : w.pa.files) if (f.first.find(".0") != std::string::npos) f.second = "";
    days(w, 60, true, true, [&] { CHECK(!star(*w.a)); });
    CHECK(!back(*w.a).find(77));
    w.pa.files["f-back-box"] = "s x\nm zz\nm 0000000000000005 9 0 1 1 1 1 1 1 1 1\nm 0000000000000006 2 0 1 1 1 1 200 1 1 1\ng\nq 1 2\n\n";
    w.power(true, false); w.run(10 * SEC);
    CHECK(back(*w.a).box().empty());
}

// ---- Trouble ----

static void power_cuts_and_a_bad_relay_leave_both_boxes_the_same() {
    Pair w; w.relay.lose = w.relay.repeat = w.relay.shuffle = true;
    int kept = 0;
    std::string d = doodle(), v = voice(4000);
    for (int i = 0; i < 24; i++) {
        const bool a = i % 2;
        Brain &from = a ? *w.a : *w.b;
        CHECK(i % 6 == 5 ? from.send_voice(v) : i % 3 == 1 ? from.send_doodle(doodle(i)) : from.send_note("n" + std::to_string(i)));
        for (int j = 0; j < 60; j++) {
            w.run(500, true, true, false);
            for (Brain *b : {w.a.get(), w.b.get()}) {
                if (!b->pal.reading()) continue;
                CHECK(back(*b).keep(b == w.a.get() ? w.pa : w.pb, *b) == Result::Kept);
                kept++;
                b->close_note();
            }
            if (j == 7 * i % 60) w.power(i % 3 != 0, i % 3 != 1);
        }
    }
    w.relay.lose = false;
    for (int i = 0; i < 40 && w.read_a.size() + w.read_b.size() + (size_t)kept < 24; i++) w.run(MIN);
    w.run(20 * MIN);
    // A power cut in the instant between taking a message and saving it can cost a copy. It is asked for when next chosen.
    CHECK(kept >= 20);
    if (!same_boxes(w)) days(w, 400);
    CHECK(same_boxes(w) && back(*w.a).box().size() == (size_t)kept);
}

static void a_power_cut_while_copying_leaves_no_half_message() {
    for (int cut = 0; cut < 10; cut++) {
        Pair w; w.run(5 * SEC);
        w.a->send_voice(voice()); CHECK(opens(w, *w.b));
        // The files as they were when the power went, part way through.
        FakePlatform copy = w.pb;
        copy.saves_left = cut;
        Brain dying(copy, SCREEN_W, SCREEN_H, 160);
        std::map<std::string, std::string> at;
        struct Stop : FakePlatform {
            std::map<std::string, std::string> *at; int left;
            bool saveFile(const std::string &n, const std::string &d) override {
                if (left-- == 0) *at = files;
                return FakePlatform::saveFile(n, d);
            }
        } stop;
        (FakePlatform &)stop = w.pb; stop.at = &at; stop.left = cut;
        back(*w.b).keep(stop, *w.b);
        if (at.empty()) at = stop.files;
        w.pb.files = at;
        w.power(false, true); w.run(2 * SEC, true, true, false);
        const bool there = !back(*w.b).box().empty();
        int pieces = 0;
        for (auto &f : w.pb.files) pieces += f.first.rfind("f-back-", 0) == 0 && f.first.find('.') != std::string::npos;
        CHECK(pieces == (there ? 8 : 0) && !w.pb.files.count("f-back-copying"));
        CHECK(opens(w, *w.b) && back(*w.b).keep(w.pb, *w.b) == Result::Kept);
        w.b->close_note(); catch_up(w);
        CHECK(same_boxes(w) && back(*w.a).box().size() == 1);
    }
}

static void nonsense_and_newer_messages_do_no_harm() {
    Pair w; w.run(5 * SEC);
    fill(w, 2);
    const char *all[] = {"", "Q", "Z 1 2 3\nabc", "C", "C 5", "C 5 0 1 2 0 1 1 0 5\nabcd", "C 5 0 9 2 0 1 1 0 5\nabcde", "C 0 0 1 2 0 1 1 0 5\nabcde",
                         "C 5 0 1 9 0 1 1 0 5\nabcde", "C 5 -1 1 2 0 1 1 0 5\nabcde", "C 5 1 2 7 0 1 1 0 7805\nabcde", "P", "P x y", "P 99999 5", "P -4 5", "P 0 0", "G", "G zz 1", "W", "W 5",
                         "C 5 0 1 2 0 1 1 0 4000000000\nabcde"};
    for (const char *m : all) back(*w.a).hear(w.pa, *w.a, m, 0);
    CHECK(back(*w.a).box().size() == 2 && same_boxes(w));
    back(*w.a).hear(w.pa, *w.a, "C 5 0 1 2 0 1 1 0 5 and more from later\nabcde", 0);
    CHECK(back(*w.a).box().size() == 3);
}

static void wiped_and_paired_again_with_the_same_person() {
    Pair w; w.run(5 * SEC);
    fill(w, 6);
    const std::vector<uint64_t> all = back(*w.b).box();
    back(*w.b).let_go(w.pb, all[0], true);   // asleep on A
    back(*w.a).let_go(w.pa, all[1], false);  // gone from A only
    catch_up(w);
    const auto keep = w.pa.texts;
    w.pa.eraseAll(); w.pa.texts = keep; w.pa.texts.erase("pair");
    w.power(true, false);
    CHECK(back(*w.a).box().empty());
    CHECK(w.b->pair_with(w.a->pair_new()));
    CHECK(back(*w.b).box().empty() && back(*w.b).from_before() == 5 && back(*w.b).news(*w.b) == "A QUESTION");
    catch_up(w); days(w, 60, true, true, [&] { CHECK(!star(*w.b) && !star(*w.a)); });
    CHECK(back(*w.a).box().empty());  // nothing is sent until someone says so
    w.power(false, true); w.run(10 * SEC);
    CHECK(back(*w.b).from_before() == 5);
    back(*w.b).same_person(w.pb);
    w.run(10 * MIN);
    CHECK(back(*w.b).box().size() == 5 && back(*w.a).box().size() == 4 && !back(*w.a).find(all[1]) && !back(*w.a).find(all[0]));
}

static void paired_again_and_neither_was_wiped() {
    Pair w; w.run(5 * SEC);
    fill(w, 6);
    const std::vector<uint64_t> all = back(*w.b).box();
    back(*w.b).let_go(w.pb, all[0], true); back(*w.a).let_go(w.pa, all[1], true);
    catch_up(w);
    CHECK(w.b->pair_with(w.a->pair_new()));
    back(*w.b).same_person(w.pb);  // one answer does for both
    w.run(10 * MIN);
    CHECK(!back(*w.a).find(all[1]) && !back(*w.b).find(all[0]));
    CHECK(back(*w.a).from_before() <= 1);  // only the one that sleeps
    back(*w.a).same_person(w.pa);
    w.run(10 * MIN);
    CHECK(back(*w.a).box().size() == 5 && back(*w.b).box().size() == 5);
    days(w, 200, true, true, [&] { for (uint64_t id : {all[0], all[1]}) CHECK(star(*w.a) != id && star(*w.b) != id); });
}

static void someone_new_gets_nothing_and_old_ones_are_deleted() {
    Pair w; w.run(5 * SEC);
    fill(w, 6);
    keep_one(w, true, voice(), Kind::Voice);
    catch_up(w);
    CHECK(w.b->pair_with(w.a->pair_new()));
    w.pa.files.clear(); w.power(true, false);
    back(*w.b).someone_new(w.pb);
    CHECK(back(*w.b).from_before() == 0 && back(*w.b).box().empty());
    w.run(3 * SEC); w.power(false, true); w.run(MIN);  // the power goes half way
    for (auto &f : w.pb.files) CHECK(f.first.rfind("f-back-", 0) != 0 || f.first == "f-back-box");
    keep_one(w, true, "a new start");
    catch_up(w);
    CHECK(back(*w.a).box().size() == 1 && back(*w.b).box().size() == 1);
}

// ---- Time ----

static void kept_before_the_time_is_known() {
    Pair w; w.run(5 * SEC);
    w.a->send_note("early"); w.run(20 * SEC, true, false);
    w.pb.time_server_works = false; w.pb.chip = 0;
    w.power(false, true); w.run(20 * SEC, true, true, false);
    CHECK(!w.b->utc() && !w.b->pal.reading());
    w.b->pal.read_next();  // opened by hand
    CHECK(w.b->pal.reading() && back(*w.b).keep(w.pb, *w.b) == Result::Kept);
    w.b->close_note();
    const uint64_t id = back(*w.b).box()[0];
    w.run(MIN);
    CHECK(back(*w.b).find(id)->kept == 0 && back(*w.a).box().empty() && !star(*w.b));
    w.pb.time_server_works = true; w.run(10 * MIN);
    CHECK(back(*w.b).find(id)->kept > 0 && back(*w.a).has(id));
}

static void a_clock_that_was_wrong_puts_itself_right() {
    Pair w; w.run(5 * SEC);
    fill(w, 10);
    // The clock chip says 2031, and there is no internet to correct it.
    w.pa.time_server_works = false; w.pa.chip = w.pa.utc() + 5LL * 365 * 86400;
    w.power(true, false);
    w.run(3 * MIN);
    w.pa.time_server_works = true;
    w.run(10 * MIN);
    CHECK(llabs(w.a->utc() - w.b->utc()) < 5);
    int seen = 0, alike = 0;
    uint64_t before = 0;
    days(w, 120, true, true, [&] {
        const uint64_t a = star(*w.a);
        if (a && a != before) { seen++; alike += a == star(*w.b); }
        before = a;
    });
    CHECK(seen >= 5 && alike >= seen - 2);
}

static void midnight_and_another_time_zone_change_nothing() {
    Pair w(23); w.run(5 * SEC);
    w.pb.texts["timezone"] = "GMT0BST,M3.5.0/1,M10.5.0";
    for (int i = 0; i < 12; i++) { put_in(w.pa, *w.a, 400 + i, 40); }
    w.a->tick();
    for (int i = 0; i < 60; i++) { w.pa.ms += HOUR; w.pb.ms += HOUR; w.run(5 * SEC); }
    CHECK(same_boxes(w));
    uint64_t was = back(*w.a).planned();
    w.a->set_setting("timezone", "JST-9"); w.run(MIN);
    CHECK(back(*w.a).planned() == was && back(*w.a).planned() == back(*w.b).planned());
    w.a->set_setting("timezone", "EST5EDT,M3.2.0,M11.1.0");
}

// ---- The clock comes first ----

static void the_alarm_and_timer_ring_whatever_the_box_is_doing() {
    Pair w; w.run(5 * SEC);
    for (int i = 0; i < 100; i++) put_in(w.pa, *w.a, 600 + i, 40);
    CHECK(back(*w.a).keep(w.pa, 5, Kind::Voice, voice(), 0, w.a->utc()) == Result::Kept);
    back(*w.a).debug(w.pa, *w.a, "star");
    w.a->feature_busy(true);
    struct tm t; w.a->local_time(t);
    w.a->alarm.hour = (t.tm_hour + (t.tm_min + 2) / 60) % 24; w.a->alarm.minute = (t.tm_min + 2) % 60; w.a->alarm.on = true; w.a->alarm_changed();
    w.a->timer.minutes = 4; w.a->timer.seconds = 0; w.a->timer.start(w.pa.ms);
    w.pa.storage_works = false;  // and nothing can be saved
    for (int i = 0; i < 300 && w.a->ringing() == Ringing::No; i++) w.run(500);
    CHECK(w.a->ringing() == Ringing::Alarm);
    w.a->dismiss();
    back(*w.a).someone_new(w.pa); w.a->features.forget(w.pa, *w.a); back(*w.a).someone_new(w.pa);  // deleting everything
    for (int i = 0; i < 600 && w.a->ringing() == Ringing::No; i++) w.run(500);
    CHECK(w.a->ringing() == Ringing::Timer);
}

// ---- The feature layer ----

static void a_feature_waits_while_the_other_is_off_and_leaves_room_for_notes() {
    Pair w; w.run(5 * SEC);
    const ItCameBack &f = back(*w.a);
    int sent = 0;
    while (w.a->features.send(w.pa, *w.a, f, "Q") == Sent::Ok) sent++;
    CHECK(sent == (int)(Link::MAX_WAITING - Features::LEAVE_FREE));
    CHECK(w.a->send_note("still room"));
    w.run(5 * MIN);
    CHECK(w.read_b.size() == 1 && w.a->pal.link.outbox().empty());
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
    put_in(w.p, w.b, 5, 40);
    for (int i = 0; i < 6; i++) { Brain b(w.p, SCREEN_W, SCREEN_H, 160); b.begin(); CHECK(!b.features.off()); }  // only unplugged
    w.p.after_crash = true;
    for (int i = 0; i < 3; i++) { Brain b(w.p, SCREEN_W, SCREEN_H, 160); b.begin(); }  // dies at once, three times
    Brain b(w.p, SCREEN_W, SCREEN_H, 160); b.begin();
    CHECK(b.features.off() && !star(b));
    for (int i = 0; i < 400 && b.ringing() == Ringing::No; i++) { w.p.ms += 500; b.tick(); }
    CHECK(b.ringing() == Ringing::Alarm);
    b.features.try_again(w.p, b); CHECK(!b.features.off() && back(b).box().size() == 1);
    b.features.try_again(w.p, b); CHECK(back(b).box().size() == 1);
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

std::vector<Test> back_tests() {
    return {T(keeping_puts_a_copy_on_both_clocks), T(a_mistaken_keep_can_be_undone_and_is_never_sent), T(keeping_never_holds_up_the_inbox),
            T(its_own_messages_are_not_counted_as_yours), T(what_cannot_be_shown_cannot_be_kept),
            T(the_same_one_comes_back_on_both_and_not_too_often), T(a_small_box_is_mostly_quiet), T(nothing_shows_at_night_or_while_paused),
            T(one_not_opened_goes_away_by_itself), T(it_carries_on_alone_and_agrees_again_later), T(different_boxes_still_choose_the_same),
            T(a_year_ago_is_said_and_preferred), T(let_go_here_and_theirs_is_untouched),
            T(let_go_on_both_never_comes_back_but_nothing_of_theirs_is_deleted), T(both_let_go_of_the_same_one_at_once),
            T(let_go_while_the_other_is_away), T(a_late_copy_cannot_undo_letting_go), T(a_full_box_says_so_and_deletes_nothing),
            T(voice_notes_have_their_own_limit), T(a_full_disk_loses_nothing), T(a_copy_that_could_not_be_saved_is_asked_for_again),
            T(damaged_files_never_show), T(power_cuts_and_a_bad_relay_leave_both_boxes_the_same), T(a_power_cut_while_copying_leaves_no_half_message),
            T(nonsense_and_newer_messages_do_no_harm), T(wiped_and_paired_again_with_the_same_person), T(paired_again_and_neither_was_wiped),
            T(someone_new_gets_nothing_and_old_ones_are_deleted), T(kept_before_the_time_is_known), T(a_clock_that_was_wrong_puts_itself_right),
            T(midnight_and_another_time_zone_change_nothing), T(the_alarm_and_timer_ring_whatever_the_box_is_doing),
            T(a_feature_waits_while_the_other_is_off_and_leaves_room_for_notes), T(unknown_messages_do_not_block_the_rest),
            T(a_crash_loop_switches_features_off_but_not_the_clock), T(the_timer_survives_a_restart)};
}
