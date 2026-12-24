// HALFWAY: the word game for two. The feature-layer tests that used the example
// are here too, in terms of this game.
#include <algorithm>
#include "core/dates.h"
#include "core/meet_middle.h"
#include "pair.h"

using Lock = MeetMiddle::Lock;
static MeetMiddle &mm(Brain &b) { return *(MeetMiddle *)b.features.find("middle"); }
static const WordGame &game(Brain &b) { return mm(b).game(false); }

// Looks at whatever has opened, then hides a word, as a person would.
static Lock write(FakePlatform &p, Brain &b, const char *word, bool kirby = false) {
    mm(b).opened_it(p, kirby);
    return mm(b).lock(p, b, kirby, mm(b).turn(kirby), word);
}
static bool level(Pair &w) { return game(*w.a) == game(*w.b).swapped(); }
static std::vector<std::string> words_of(const std::vector<Meeting> &all) {
    std::vector<std::string> v;
    for (const Meeting &m : all) v.push_back(m.word());
    return v;
}
static void round_of(Pair &w, const char *x, const char *y) {
    CHECK(write(w.pa, *w.a, x) == Lock::Ok);
    CHECK(write(w.pb, *w.b, y) == Lock::Ok);
    w.run(15 * SEC);
}

// ---- Which words count as the same ----

static void the_same_word_in_other_clothes_counts() {
    CHECK(tidy_word("  ice   cream! ", 12) == "ICE CREAM" && tidy_word("12?", 12).empty() && tidy_word("refrigerators", 12) == "REFRIGERATOR");
    struct { const char *a, *b; Same how; } all[] = {
        {"SAND", "SAND", Same::Exact}, {"ICE CREAM", "ICECREAM", Same::Spaces}, {"STAR", "STARS", Same::Plural}, {"BERRY", "BERRIES", Same::Plural},
        {"BUS", "BUSES", Same::Plural}, {"PEACHES", "PEACH", Same::Plural}, {"SHOES", "SHOE", Same::Plural}, {"FOOT", "FEET", Same::Plural}, {"POTATO", "POTATOES", Same::Plural},
        {"GRAY", "GREY", Same::Spelling}, {"COLOURS", "COLOR", Same::Spelling}, {"PYJAMAS", "PAJAMAS", Same::Spelling}, {"MUM", "MOM", Same::Spelling},
        {"BEACH", "PEACH", Same::No}, {"NIGHT", "LIGHT", Same::No}, {"GLASS", "GLAS", Same::No}, {"NEW", "NEWS", Same::No}, {"BUS", "BU", Same::No}, {"SUN", "SON", Same::No}, {"", "", Same::No}};
    for (auto &t : all) {
        if (same_word(t.a, t.b) != t.how || same_word(t.b, t.a) != t.how) printf("  %s / %s\n", t.a, t.b);
        CHECK(same_word(t.a, t.b) == t.how && same_word(t.b, t.a) == t.how);
    }
}

static void near_spellings_are_asked_about_not_decided() {
    CHECK(nearly_same("SANDWICH", "SANDWHICH") && nearly_same("BEACH", "PEACH") && nearly_same("FREIND", "FRIEND"));
    CHECK(!nearly_same("SUN", "SON") && !nearly_same("STAR", "STARS") && !nearly_same("BEACH", "TOAST"));
    Pair w; w.run(5 * SEC);
    round_of(w, "TOAST", "LUNCH");
    CHECK(!mm(*w.a).count_it(w.pa, *w.a, false));  // not near at all
    round_of(w, "SANDWICH", "SANDWHICH");
    CHECK(!mm(*w.a).can_count(false));  // not before it has been opened
    mm(*w.a).opened_it(w.pa, false); mm(*w.b).opened_it(w.pb, false);
    CHECK(!game(*w.a).met && mm(*w.a).can_count(false) && mm(*w.b).can_count(false));
    CHECK(mm(*w.b).count_it(w.pb, *w.b, false));
    CHECK(write(w.pa, *w.a, "PICNIC") == Lock::Ok);  // at the same moment, she carries on
    w.run(30 * SEC);
    CHECK(level(w) && game(*w.a).met == 2 && words_of(mm(*w.a).meetings()) == words_of(mm(*w.b).meetings()) && mm(*w.a).meetings().size() == 1);
}

// ---- Playing ----

static void two_people_meet() {
    Pair w; w.run(5 * SEC);
    round_of(w, "beach", "toast");
    CHECK(level(w) && game(*w.a).opened() == 1 && !game(*w.a).over());
    round_of(w, "PICNIC", "JAM");
    round_of(w, "sandwich", "SANDWICHES");
    CHECK(level(w) && game(*w.a).met == 3);
    for (Brain *b : {w.a.get(), w.b.get()}) {
        const Meeting *m = mm(*b).new_meeting();
        CHECK(m && m->word() == "SANDWICH" && m->me.size() == 3 && !m->kirby);
        CHECK(m && m->day == day_number(2026, 7, 1));
        CHECK(mm(*b).news(*b) == "OPEN IT" && mm(*b).seen_meetings().empty());  // nothing gives it away
    }
    mm(*w.a).opened_it(w.pa, false); mm(*w.a).celebrated(w.pa, 1, false);
    CHECK(!mm(*w.a).new_meeting() && mm(*w.b).new_meeting() && mm(*w.a).seen_meetings().size() == 1);
    w.power(true, true); w.run(20 * SEC);
    CHECK(!mm(*w.a).new_meeting() && mm(*w.b).new_meeting() && level(w) && mm(*w.a).meetings().size() == 1);
    CHECK(mm(*w.a).turn(false) == (MeetMiddle::Turn{2, 1}));
}

// Everything a person can see or ask for, before their own word is in.
static void nobody_can_see_a_word_that_is_still_hidden() {
    Pair w; w.run(5 * SEC);
    round_of(w, "BEACH", "TOAST");
    mm(*w.b).opened_it(w.pb, false);
    CHECK(write(w.pa, *w.a, "ZEBRA") == Lock::Ok);
    w.run(15 * SEC);
    MeetMiddle &m = mm(*w.b);
    CHECK(m.their_word_is_in(false) && !m.unopened(false) && game(*w.b).opened() == 1);
    std::string seen = m.news(*w.b) + m.debug(w.pb, *w.b, "") + w.b->pal.toast();
    for (auto &i : m.ideas(false)) seen += i;
    CHECK(seen.find("ZEBRA") == std::string::npos && m.news(*w.b) == "A WORD IS IN");
    CHECK(!m.can_count(false));
    // Not even by guessing: a word already hidden there isn't refused as used.
    CHECK(write(w.pb, *w.b, "ZEBRAS") == Lock::Ok);
    CHECK(game(*w.b).met == 2);
    for (auto &line : w.relay.seen) CHECK(line.find("ZEBRA") == std::string::npos);  // nor can the relay
}

static void a_hidden_word_stays_put() {
    Pair w; w.run(5 * SEC);
    CHECK(write(w.pa, *w.a, "BEACH") == Lock::Ok && write(w.pa, *w.a, "RIVER") != Lock::Ok);
    CHECK(write(w.pa, *w.a, "") == Lock::Empty && write(w.pa, *w.a, "?!") == Lock::Empty);
    CHECK(game(*w.a).me == std::vector<std::string>{"BEACH"});
    w.run(10 * SEC);
    // A message that tries to change it later is ignored.
    mm(*w.b).hear(w.pb, *w.b, "1 1 0 0 RIVER - 0 0 0 - -", 0);
    CHECK(game(*w.b).them == std::vector<std::string>{"BEACH"});
}

static void words_already_on_the_trail_are_refused() {
    Pair w; w.run(5 * SEC);
    round_of(w, "BEACH", "TOAST");
    CHECK(write(w.pa, *w.a, "TOAST") == Lock::Used && write(w.pb, *w.b, "BEACHES") == Lock::Used);
    CHECK(write(w.pa, *w.a, "SUMMER") == Lock::Ok);
}

static void both_start_at_once() {
    Pair w; w.run(5 * SEC);
    CHECK(write(w.pa, *w.a, "OWL") == Lock::Ok && write(w.pb, *w.b, "LADDER") == Lock::Ok);
    w.run(15 * SEC);
    CHECK(level(w) && game(*w.a).n == 1 && game(*w.a).opened() == 1);
    round_of(w, "ROOF", "ROOF");
    CHECK(write(w.pa, *w.a, "RAIN") == Lock::Ok && write(w.pb, *w.b, "RAIN") == Lock::Ok);  // again, and they match at once
    w.run(15 * SEC);
    CHECK(level(w) && game(*w.b).n == 2 && game(*w.b).met == 1 && mm(*w.a).meetings().size() == 2);
}

static void answers_for_different_rounds_do_not_mix() {
    Pair w; w.run(5 * SEC);
    round_of(w, "BEACH", "TOAST");
    mm(*w.a).opened_it(w.pa, false);
    const auto looking_at = mm(*w.a).turn(false);
    // While she types, he puts that game down and starts another.
    mm(*w.b).opened_it(w.pb, false);
    CHECK(mm(*w.b).rest(w.pb, *w.b, false) && write(w.pb, *w.b, "MOTH") == Lock::Ok);
    mm(*w.a).draft = "SUMM";
    w.run(15 * SEC);
    CHECK(mm(*w.a).lock(w.pa, *w.a, false, looking_at, "SUMMER") == Lock::Changed && mm(*w.a).draft == "SUMM");
    CHECK(game(*w.a).n == 2 && game(*w.a).me.empty() && mm(*w.a).their_word_is_in(false));
    CHECK(write(w.pa, *w.a, "LAMP") == Lock::Ok);
    w.run(15 * SEC);
    CHECK(level(w) && game(*w.b).opened() == 1);
}

static void a_round_can_take_a_week() {
    Pair w; w.run(5 * SEC);
    round_of(w, "BEACH", "TOAST");
    CHECK(write(w.pa, *w.a, "PICNIC") == Lock::Ok);
    w.run(10 * SEC, true, false);
    for (int day = 0; day < 7; day++) { w.pa.ms += DAY; w.pb.ms += DAY; w.run(10 * SEC, true, false); }
    CHECK(game(*w.a).waiting() && w.a->pal.link.outbox().size() <= 9);  // a reminder a day, and no more
    CHECK(w.a->send_note("still room"));
    w.power(false, true); w.run(2 * MIN);
    CHECK(mm(*w.b).their_word_is_in(false) && level(w) && w.read_b.size() == 1);
    CHECK(write(w.pb, *w.b, "PICNICS") == Lock::Ok);
    w.run(MIN);
    CHECK(game(*w.a).met == 2 && level(w));
}

// ---- Putting it down ----

static void giving_up_is_for_both_and_kind() {
    Pair w; w.run(5 * SEC);
    CHECK(write(w.pa, *w.a, "BEACH") == Lock::Ok && !mm(*w.a).rest(w.pa, *w.a, false));  // nothing has opened yet
    CHECK(write(w.pb, *w.b, "TOAST") == Lock::Ok);
    w.run(15 * SEC);
    mm(*w.a).opened_it(w.pa, false); mm(*w.b).opened_it(w.pb, false);
    CHECK(mm(*w.a).rest(w.pa, *w.a, false) && mm(*w.b).rest(w.pb, *w.b, false));  // both at once
    w.run(15 * SEC);
    CHECK(level(w) && game(*w.b).resting && mm(*w.b).meetings().empty() && mm(*w.b).news(*w.b).empty());
    round_of(w, "MOTH", "MOTH");
    CHECK(level(w) && game(*w.a).n == 2 && game(*w.a).met == 1);
}

static void a_late_word_can_still_make_it_a_meeting() {
    Pair w; w.run(5 * SEC);
    round_of(w, "BEACH", "TOAST");
    CHECK(write(w.pa, *w.a, "PICNIC") == Lock::Ok);
    w.run(10 * SEC);
    CHECK(write(w.pb, *w.b, "PICNIC") == Lock::Ok);  // he sees that they met...
    CHECK(mm(*w.b).new_meeting());
    CHECK(mm(*w.a).rest(w.pa, *w.a, false) && write(w.pa, *w.a, "MOTH") == Lock::Ok);  // ...as she gives up and starts again
    w.run(30 * SEC);
    CHECK(level(w) && game(*w.a).n == 2 && mm(*w.a).their_word_is_in(false) == false);
    CHECK(words_of(mm(*w.a).meetings()) == std::vector<std::string>{"PICNIC"} && words_of(mm(*w.b).meetings()) == std::vector<std::string>{"PICNIC"});
    CHECK(mm(*w.a).new_meeting() && mm(*w.a).news(*w.a) == "OPEN IT");
}

// ---- Things going wrong ----

static const char *const PATH_A[] = {"BEACH", "PICNIC", "GRASS", "GREEN", "FROG", "POND", "DUCK", "BREAD"};
static const char *const PATH_B[] = {"TOAST", "BUTTER", "COW", "FIELD", "FARM", "MUD", "RAIN", "BREAD"};

static void power_cuts_and_a_bad_relay_still_agree() {
    Pair w; w.relay.lose = w.relay.repeat = w.relay.shuffle = true;
    size_t i = 0;
    for (int go = 0; go < 400 && i < 24; go++) {
        const size_t r = i % 8;
        if (mm(*w.a).turn(false) == (MeetMiddle::Turn{(uint32_t)(i / 8 + 1), r + 1})) write(w.pa, *w.a, PATH_A[r]);
        if (mm(*w.b).turn(false) == (MeetMiddle::Turn{(uint32_t)(i / 8 + 1), r + 1})) write(w.pb, *w.b, PATH_B[r]);
        if (go % 3 == 0) w.power(go % 2 == 0, go % 2 != 0);
        w.run(20 * SEC);
        if (game(*w.a).n == i / 8 + 1 && game(*w.a).opened() == r + 1 && level(w)) i++;
    }
    CHECK(i == 24);
    w.relay.lose = false; w.run(15 * MIN);
    CHECK(level(w) && words_of(mm(*w.a).meetings()) == std::vector<std::string>({"BREAD", "BREAD", "BREAD"}) && mm(*w.b).meetings().size() == 3);
}

// The power goes after every possible number of saves, on either side.
static void a_power_cut_at_any_point() {
    for (int saves = 0; saves < 14; saves++) for (int side = 0; side < 2; side++) {
        Pair w; w.run(5 * SEC);
        round_of(w, "BEACH", "TOAST");
        CHECK(write(w.pa, *w.a, "PICNIC") == Lock::Ok);
        w.run(10 * SEC);
        FakePlatform &p = side ? w.pb : w.pa;
        p.saves_left = saves;
        const bool hidden = write(w.pb, *w.b, "PICNIC") == Lock::Ok;
        w.run(2 * SEC);
        w.power(!side, side);  // whatever was only in memory is gone
        p.saves_left = -1;
        w.run(5 * MIN);
        if (game(*w.b).opened() < 2) CHECK(write(w.pb, *w.b, "PICNIC") == Lock::Ok);
        else CHECK(hidden);
        w.run(5 * MIN);
        if (!level(w) || game(*w.a).met != 2) printf("  after %d saves on side %d\n", saves, side);
        CHECK(level(w) && game(*w.a).met == 2 && mm(*w.a).meetings().size() == 1 && mm(*w.b).meetings().size() == 1);
    }
}

static void full_storage_refuses_instead_of_forgetting() {
    Pair w; w.run(5 * SEC);
    w.pa.storage_works = false;
    CHECK(write(w.pa, *w.a, "BEACH") == Lock::NotSaved);
    CHECK(!game(*w.a).n && mm(*w.a).turn(false).n == 1);
    w.run(10 * SEC);
    CHECK(!mm(*w.b).their_word_is_in(false));  // and nothing was sent
    CHECK(write(w.pb, *w.b, "TOAST") == Lock::Ok);
    w.run(20 * SEC);
    w.pa.storage_works = true;
    w.run(3 * MIN);
    CHECK(write(w.pa, *w.a, "BEACH") == Lock::Ok);
    w.run(MIN);
    CHECK(level(w) && game(*w.b).opened() == 1);
    mm(*w.a).opened_it(w.pa, false);
    w.pa.storage_works = false;
    CHECK(!mm(*w.a).rest(w.pa, *w.a, false) && !game(*w.a).over());
}

static void a_clock_that_lost_its_storage_gets_the_game_back() {
    Pair w; w.run(5 * SEC);
    round_of(w, "OWL", "OWL");
    round_of(w, "BEACH", "TOAST");
    CHECK(write(w.pb, *w.b, "JAM") == Lock::Ok);
    w.run(10 * SEC);
    for (const char *f : {"f-middle-game", "f-middle-sky"}) w.pb.files.erase(f);
    w.power(false, true);
    CHECK(game(*w.b).n == 0 && write(w.pb, *w.b, "RIVER") == Lock::Ok);  // asked again, for a round long gone
    w.run(3 * MIN);
    CHECK(level(w) && game(*w.b).n == 2 && game(*w.b).me == std::vector<std::string>({"TOAST", "JAM"}));
    CHECK(words_of(mm(*w.b).meetings()) == std::vector<std::string>{"OWL"});
}

static void nonsense_and_other_versions_are_harmless() {
    Pair w; w.run(5 * SEC);
    round_of(w, "BEACH", "TOAST");
    const WordGame before = game(*w.a);
    const std::string many(5000, 'A');
    for (const std::string &s : std::vector<std::string>{"", "hello", "1", "0 1 0 0 A B", "1 1 0 0 beach -", "1 1 0 0 BEACH,,X -", "1 1 9 0 BEACH TOAST", "1 -1 0 0 - -",
             "1 4000000000 0 0 A -", "1 2 0 0 A,B,C -", "1 1 -1 0 A B", "1 0 0 0 A B", "1 1 0 7 A B", "1 1 0 0 " + many + " -", std::string("1 1 0 0 \0 -", 11)}) {
        mm(*w.a).hear(w.pa, *w.a, s, 0);
        CHECK(game(*w.a) == before);
    }
    // One from a version that says less, and one from a later one that says more.
    mm(*w.a).hear(w.pa, *w.a, "1 1 0 0 TOAST,JAM BEACH", 0);
    CHECK(mm(*w.a).their_word_is_in(false));
    mm(*w.a).hear(w.pa, *w.a, "2 1 0 0 TOAST,JAM BEACH 0 0 0 - - and more", 0);
    CHECK(game(*w.a).them.size() == 2);
    // Saved files that make no sense start afresh rather than crash.
    for (const char *f : {"f-middle-game", "f-middle-sky", "f-middle-solo"}) w.pa.files[f] = "1 1 7 x\n\n9 9 9 9 9 , ,\n";
    w.power(true, false); w.run(2 * MIN);
    CHECK(level(w));
}

static void old_and_repeated_messages_change_nothing() {
    Pair w; w.run(5 * SEC);
    round_of(w, "BEACH", "TOAST");
    round_of(w, "JAM", "JAM");
    round_of(w, "OWL", "LADDER");
    const unsigned v = mm(*w.b).version(), n = mm(*w.b).arrivals();
    const WordGame before = game(*w.b);
    mm(*w.b).hear(w.pb, *w.b, "1 1 0 0 BEACH - 0 0 0 - -", 0);
    mm(*w.b).hear(w.pb, *w.b, "1 2 0 0 OWL LADDER 1 2 0 BEACH,JAM TOAST,JAM", 0);
    CHECK(game(*w.b) == before && mm(*w.b).version() == v && mm(*w.b).arrivals() == n && mm(*w.b).meetings().size() == 1);
    const size_t said = w.relay.seen.size();
    w.run(30 * MIN);  // and they don't answer each other in circles
    size_t sends = 0;
    for (size_t i = said; i < w.relay.seen.size(); i++) sends += w.relay.seen[i].find(" m") != std::string::npos && !w.relay.seen[i].rfind("SEND", 0);
    CHECK(sends <= 4 && w.a->pal.link.outbox().empty() && w.b->pal.link.outbox().empty());
}

static void pairing_afresh_drops_what_was_shared() {
    Pair w; w.run(5 * SEC);
    round_of(w, "JAM", "JAM");
    round_of(w, "BEACH", "TOAST");
    mm(*w.a).debug(w.pa, *w.a, "klock MOTH");
    const std::string code = w.a->pair_new();
    CHECK(w.b->pair_with(code));
    CHECK(!game(*w.a).n && mm(*w.a).meetings().empty() && mm(*w.a).game(true).n == 1);  // the game with Kirby stays
    w.power(true, true); w.run(10 * SEC);
    CHECK(!game(*w.a).n && !game(*w.b).n);
    round_of(w, "OWL", "MOON");
    CHECK(level(w) && game(*w.a).n == 1);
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

// ---- The clock comes first ----

static void the_alarm_and_timer_ring_whatever_happens_here() {
    World w; w.starts_at(2026, 7, 1, 6, 55);
    w.b.begin(); w.b.alarm.hour = 7; w.b.alarm.minute = 0; w.b.alarm.on = true; w.b.alarm_changed();
    w.run(5 * SEC);
    w.b.feature_busy(true);          // half way through a word
    mm(w.b).draft = "SUMM";
    w.p.storage_works = false;       // and nothing can be saved
    w.b.timer.minutes = 2; w.b.timer.seconds = 0; w.b.timer.start(w.p.ms);
    for (int i = 0; i < 230 && w.b.ringing() == Ringing::No; i++) { write(w.p, w.b, "MOTH", true); w.run(SEC); mm(w.b).hear(w.p, w.b, "1 1 0 0 A -", 0); }
    CHECK(w.b.ringing() == Ringing::Timer);
    w.b.dismiss();
    for (int i = 0; i < 230 && w.b.ringing() == Ringing::No; i++) w.run(SEC);
    CHECK(w.b.ringing() == Ringing::Alarm && w.hhmm() == "07:00" && mm(w.b).draft == "SUMM");
}

static void nights_midnight_and_unknown_time() {
    Pair w(23); w.run(30 * SEC);
    w.pa.ms += 3 * MIN; w.pb.ms += 3 * MIN; w.run(5 * SEC);
    CHECK(write(w.pa, *w.a, "BEACH") == Lock::Ok);
    w.run(15 * SEC);
    CHECK(mm(*w.b).arrivals() == 1 && w.b->display() == DisplayMode::Night);  // it came, and nothing lit up
    w.run(HOUR);  // past midnight
    CHECK(write(w.pb, *w.b, "BEACH") == Lock::Ok);
    w.run(15 * SEC);
    CHECK(mm(*w.b).meetings().size() == 1 && mm(*w.b).meetings()[0].day == day_number(2026, 7, 2));
    w.b->set_setting("timezone", "JST-9"); w.run(5 * SEC);
    CHECK(level(w) && mm(*w.b).meetings()[0].day == day_number(2026, 7, 2));  // the day it was for them
    // No idea what time it is: it still works, without a date.
    World n; n.p.time_server_works = false; n.p.wifi_exists = false; n.b.begin(); n.run(5 * SEC);
    CHECK(write(n.p, n.b, "BEACH", true) == Lock::Ok);
    for (int i = 0; i < 100 && mm(n.b).meetings().empty(); i++) write(n.p, n.b, mm(n.b).ideas(true)[0].c_str(), true);
    CHECK(!mm(n.b).meetings().empty() && mm(n.b).meetings()[0].day == 0);
}

// ---- With Kirby ----

static void kirby_writes_first_and_never_peeks() {
    // Two worlds alike in everything but the word that is typed: he picks the same.
    std::string his[2];
    for (int i = 0; i < 2; i++) {
        World w; w.b.begin(); w.run(SEC);
        w.p.files["f-middle-solo"] = "1 1 1 0 0 BEACH TOAST";
        w.b.features.find("middle")->begin(w.p, w.b);
        CHECK(mm(w.b).game(true).them.size() == 2 && w.p.files["f-middle-solo"].find("BEACH TOAST,") != std::string::npos);  // saved already
        his[i] = mm(w.b).game(true).them[1];
        CHECK(mm(w.b).debug(w.p, w.b, "").find(his[i]) == std::string::npos);
        CHECK(write(w.p, w.b, i ? "ZEBRA" : "XYLOPHONE", true) == Lock::Ok);
        CHECK(mm(w.b).game(true).them[1] == his[i]);
    }
}

static void kirby_can_be_met() {
    World w; w.b.begin(); w.run(SEC);
    int games = 0, rounds = 0, longest = 0;
    for (; games < 60; games++) {
        int n = 1;
        CHECK(write(w.p, w.b, games % 2 ? "BEACH" : "PILATES", true) == Lock::Ok);
        for (; !mm(w.b).game(true).over() && n < 40; n++) {
            mm(w.b).opened_it(w.p, true);
            const auto i = mm(w.b).ideas(true);
            CHECK(i.size() == 3 && write(w.p, w.b, i[(size_t)(games + n) % 3].c_str(), true) == Lock::Ok);
        }
        CHECK(mm(w.b).game(true).met);
        rounds += n;
        longest = std::max(longest, n);
        mm(w.b).opened_it(w.p, true);
    }
    printf("  with the ideas alone: %.1f rounds a game, at most %d\n", (double)rounds / games, longest);
    CHECK(rounds < games * 9);
    CHECK(mm(w.b).meetings().size() == MeetMiddle::KIRBYS);
}

static void ideas_are_the_same_on_both_clocks() {
    Pair w; w.run(5 * SEC);
    CHECK(mm(*w.a).ideas(false) == mm(*w.b).ideas(false) && mm(*w.a).ideas(false).size() == 3);
    round_of(w, "BEACH", "TOAST");
    const auto i = mm(*w.a).ideas(false);
    CHECK(i == mm(*w.b).ideas(false) && i.size() == 3);
    CHECK(write(w.pa, *w.a, i[0].c_str()) == Lock::Ok);
    w.run(10 * SEC);
    CHECK(mm(*w.b).ideas(false) == i);  // and they don't give away what was hidden
    CHECK(write(w.pb, *w.b, "PILATES") == Lock::Ok);  // not a word he knows
    w.run(10 * SEC);
    CHECK(mm(*w.a).ideas(false) == mm(*w.b).ideas(false) && mm(*w.a).ideas(false).size() == 3);
}

// ---- The album, and long runs ----

static void the_sky_keeps_the_latest_of_each_kind() {
    Pair w; w.run(5 * SEC);
    mm(*w.a).debug(w.pa, *w.a, "klock MOTH");
    for (int i = 0; i < 200 && mm(*w.a).meetings().empty(); i++) write(w.pa, *w.a, mm(*w.a).ideas(true)[0].c_str(), true);
    CHECK(mm(*w.a).meetings().size() == 1);
    for (int i = 0; i < 30; i++) { round_of(w, "JAM", "JAM"); mm(*w.a).opened_it(w.pa, false); mm(*w.b).opened_it(w.pb, false); }
    const auto m = mm(*w.a).meetings();  // a copy, since the power is cut below
    CHECK(m.size() == MeetMiddle::ALBUM + 1 && m.back().n == 30 && m[0].kirby && m[1].n == 7);
    w.power(true, true); w.run(MIN);
    CHECK(mm(*w.a).meetings().size() == MeetMiddle::ALBUM + 1 && mm(*w.a).meetings()[1].n == 7);
    printf("  sky file with %zu one-round meetings: %zu bytes\n", m.size(), w.pa.files["f-middle-sky"].size());
}

static void a_very_long_game_still_fits() {
    Pair w; w.run(5 * SEC);
    auto word = [](char side, size_t i) { return std::string(8, side) + (char)('A' + i / 26) + (char)('A' + i % 26) + "QZ"; };
    for (size_t i = 0; i < WordGame::MAX_ROUNDS; i++) round_of(w, word('L', i).c_str(), word('R', i).c_str());
    CHECK(level(w) && game(*w.a).opened() == WordGame::MAX_ROUNDS);
    mm(*w.a).opened_it(w.pa, false);
    CHECK(!mm(*w.a).can_write(false) && mm(*w.a).can_rest(false));
    printf("  longest game file: %zu bytes\n", w.pa.files["f-middle-game"].size());
    CHECK(mm(*w.a).rest(w.pa, *w.a, false));
    w.run(20 * SEC);
    CHECK(level(w) && game(*w.b).resting);
    // A long one that ends well keeps its beginning and its end.
    for (size_t i = 0; i < 20; i++) round_of(w, word('L', i).c_str(), word('R', i).c_str());
    round_of(w, "JAM", "JAM");
    CHECK(mm(*w.a).meetings().size() == 1);
    const Meeting &m = mm(*w.a).meetings()[0];
    CHECK(m.skipped && m.me.size() == Meeting::KEEP && m.me[0] == word('L', 0) && m.me[2] == word('L', 11) && m.word() == "JAM");
}

std::vector<Test> meet_middle_tests() {
    return {T(the_same_word_in_other_clothes_counts), T(near_spellings_are_asked_about_not_decided), T(two_people_meet),
            T(nobody_can_see_a_word_that_is_still_hidden), T(a_hidden_word_stays_put), T(words_already_on_the_trail_are_refused),
            T(both_start_at_once), T(answers_for_different_rounds_do_not_mix), T(a_round_can_take_a_week), T(giving_up_is_for_both_and_kind),
            T(a_late_word_can_still_make_it_a_meeting), T(power_cuts_and_a_bad_relay_still_agree), T(a_power_cut_at_any_point),
            T(full_storage_refuses_instead_of_forgetting), T(a_clock_that_lost_its_storage_gets_the_game_back),
            T(nonsense_and_other_versions_are_harmless), T(old_and_repeated_messages_change_nothing), T(pairing_afresh_drops_what_was_shared),
            T(unknown_messages_do_not_block_the_rest), T(the_alarm_and_timer_ring_whatever_happens_here), T(nights_midnight_and_unknown_time),
            T(kirby_writes_first_and_never_peeks), T(kirby_can_be_met), T(ideas_are_the_same_on_both_clocks),
            T(the_sky_keeps_the_latest_of_each_kind), T(a_very_long_game_still_fits)};
}
