// Tests for Kirby's moods and for Star Lines, alone and between two clocks.
#include <cstdlib>
#include "pair.h"

static Feeling feel(World &w) { return w.b.mood.now(); }

// ---- Moods ----

static void moods_follow_the_day() {
    World w; w.p.weather_works = false; w.starts_at(2026, 7, 1, 5, 0); w.b.begin(); w.run(1 * MIN);
    CHECK(feel(w) == Feeling::Sleepy);
    w.run(2 * HOUR); CHECK(feel(w) == Feeling::Drowsy);        // 7 AM
    w.run(1 * HOUR); CHECK(feel(w) == Feeling::Calm);
    for (int i = 0; i < 12; i++) { w.run(1 * HOUR); w.b.touched(); }
    w.run(1 * MIN); CHECK(feel(w) == Feeling::Drowsy);         // 8 PM
    w.run(1 * HOUR); CHECK(feel(w) == Feeling::Sleepy);
}

static void moods_follow_the_weather() {
    struct { Sky sky; Feeling f; } const all[] = {{Sky::Clear, Feeling::Sunny}, {Sky::Rain, Feeling::Wet},
        {Sky::Wind, Feeling::Windy}, {Sky::Snow, Feeling::Cold}, {Sky::Cloud, Feeling::Calm}};
    for (auto &x : all) { Mood m; m.tick(0, 12, &x.sky); CHECK(m.now() == x.f); }
    World w; w.starts_at(2026, 7, 1, 12, 0); w.b.begin(); w.run(1 * MIN);
    CHECK(feel(w) == Feeling::Sunny);
    w.p.weather_works = false; w.run(1 * HOUR);
    CHECK(feel(w) == Feeling::Calm);  // an hour old: nothing to act on
}

static void no_time_and_no_weather_is_calm() {
    World w; w.p.wifi_exists = false; w.b.begin(); w.run(1 * HOUR);
    CHECK(feel(w) == Feeling::Calm);
}

static void ignored_kirby_gets_lonely_then_excited() {
    World w; w.p.weather_works = false; w.starts_at(2026, 7, 1, 9, 0); w.b.begin();
    w.run(3 * HOUR + 50 * MIN); CHECK(feel(w) == Feeling::Calm);
    const int before = w.b.brightness();
    w.run(20 * MIN); CHECK(feel(w) == Feeling::Lonely && w.b.brightness() < before && w.b.brightness() > 10);
    w.b.touched(); w.run(1 * SEC); CHECK(feel(w) == Feeling::Excited);
    w.run(10 * SEC); CHECK(feel(w) == Feeling::Calm);
}

static void a_night_alone_is_not_lonely() {
    World w; w.p.weather_works = false; w.starts_at(2026, 7, 1, 20, 30); w.b.begin(); w.run(12 * HOUR);
    CHECK(feel(w) == Feeling::Calm);  // 8:30 AM
}

static void petting_makes_him_happy_and_poking_does_not() {
    World w; w.p.weather_works = false; w.starts_at(2026, 7, 1, 12, 0); w.b.begin(); w.run(1 * SEC);
    w.b.pet(); w.run(1 * SEC); CHECK(feel(w) == Feeling::Happy);
    w.run(30 * SEC); CHECK(feel(w) == Feeling::Calm);
    for (int i = 0; i < 20; i++) { w.b.pet(); w.run(5 * SEC); CHECK(feel(w) == Feeling::Happy); }  // gently is fine
    for (int i = 0; i < 5; i++) { w.b.pet(); w.run(400, 100); }
    CHECK(feel(w) == Feeling::Puffed);
    for (int i = 0; i < 5; i++) { w.b.pet(); w.run(400, 100); }  // doesn't make it last longer
    w.run(5 * SEC); CHECK(feel(w) != Feeling::Puffed);
}

static void waking_it_at_night_is_gentle() {
    World w; w.starts_at(2026, 7, 1, 23, 0); w.b.begin(); w.run(1 * MIN);
    w.b.touched(); w.run(1 * SEC);
    CHECK(w.b.display() == DisplayMode::Awake && w.b.brightness() < 50);
    w.b.timer.start(w.b.now()); w.run(10 * SEC);
    CHECK(w.b.ringing() == Ringing::Timer && w.b.brightness() == 80);  // but an alarm is not
}

static void a_hi_cheers_him_up() {
    Pair w; w.run(5 * HOUR); CHECK(w.b->mood.now() == Feeling::Lonely);
    w.a->say_hi(); w.run(5 * SEC); CHECK(w.b->mood.now() == Feeling::Happy);
    w.run(1 * HOUR); CHECK(w.b->mood.now() == Feeling::Sunny);
}

// ---- Star Lines: the rules ----

static void three_in_a_row_scores() {
    StarLines g; g.start(23);
    for (int s : {0, 12, 1, 13}) CHECK(g.play(s));
    CHECK(g.gain(2, 0) == 1 && g.gain(14, 1) == 1 && g.gain(2, 1) == 0 && g.score(0) == 0);
    CHECK(g.play(2) && g.score(0) == 1 && g.score(1) == 0);
    CHECK(!g.play(2) && !g.play(-1) && !g.play(24) && g.turn() == 1);
    CHECK(g.play(20) && g.play(3) && g.score(0) == 2);  // four in a row is two lines
    StarLines::Line l[4];
    CHECK(g.lines(l, 4) == 2 && l[0].from == 0 && l[0].to == 2 && l[0].player == 0);
}

static void the_golden_spot_doubles() {
    StarLines g; g.start(7);  // diagonals too: 0, 7, 14 and 2, 7, 12
    for (int s : {0, 23, 14, 22}) g.play(s);
    CHECK(g.gain(7, 0) == 2 && g.play(7) && g.score(0) == 2);
}

static void lines_do_not_wrap_round_the_edge() {
    StarLines g; g.start(23);
    for (int s : {4, 12, 5, 13, 6}) g.play(s);
    CHECK(g.score(0) == 0);
}

static void broken_games_are_refused() {
    StarLines g; g.start(3); g.play(1);
    CHECK(!g.load(0, "AA") && !g.load(0, "AZ") && !g.load(24, "A") && !g.load(-1, "A") && !g.load(0, "a"));
    CHECK(g.moves() == "B" && g.golden() == 3);
    CHECK(g.load(5, "ABC") && g.turn() == 1 && g.golden() == 5);
}

// Someone who always takes the most points on offer, or blocks, else anywhere.
static int plain_player(const StarLines &g, uint32_t &r) {
    int best = -1, top = -1;
    r = r * 1664525u + 1013904223u;
    const int from = (int)((r >> 10) % StarLines::SPOTS);
    for (int k = 0; k < StarLines::SPOTS; k++) {
        const int s = (from + k) % StarLines::SPOTS;
        if (g.owner(s) >= 0) continue;
        const int v = 2 * g.gain(s, g.turn()) + g.gain(s, 1 - g.turn());
        if (v > top) { top = v; best = s; }
    }
    return best;
}
static int any_spot(const StarLines &g, uint32_t &r) {
    int s;
    do { r = r * 1664525u + 1013904223u; s = (int)((r >> 10) % StarLines::SPOTS); } while (g.owner(s) >= 0);
    return s;
}

static void kirby_is_a_fair_match() {
    const int games = 1000;
    int careful = 0, careful_ties = 0, careless = 0, first = 0, first_ties = 0;
    uint32_t r = 5;
    for (int i = 0; i < games; i++) {
        StarLines g, h, k;
        for (StarLines *x : {&g, &h, &k}) x->start(i % StarLines::SPOTS);
        const int kirby = i % 2;
        while (!g.over()) { r += 77; CHECK(g.play(g.turn() == kirby ? g.kirby(r) : plain_player(g, r))); }
        careful += g.score(1 - kirby) > g.score(kirby);
        careful_ties += g.score(0) == g.score(1);
        while (!h.over()) { r += 77; h.play(h.turn() == kirby ? h.kirby(r) : any_spot(h, r)); }
        careless += h.score(1 - kirby) > h.score(kirby);
        while (!k.over()) k.play(plain_player(k, r));
        first += k.score(0) > k.score(1);
        first_ties += k.score(0) == k.score(1);
    }
    if (getenv("SHOW")) printf("  of %d: a careful player beats Kirby %d (ties %d), a random one %d, going first wins %d (ties %d)\n",
                               games, careful, careful_ties, careless, first, first_ties);
    CHECK(careful > games * 25 / 100 && careful < games * 60 / 100);
    CHECK(careless < games * 15 / 100);
}

static void playing_kirby_needs_nothing_else() {
    World w; w.p.wifi_exists = false; w.b.begin(); w.run(1 * SEC);
    uint32_t r = 3;
    CHECK(w.b.solo.my_turn());
    for (int i = 0; i < 12; i++) {
        CHECK(w.b.play_solo(any_spot(w.b.solo.board, r)) && !w.b.play_solo(any_spot(w.b.solo.board, r)));
        if (i == 5) {  // a power cut while he is thinking
            Brain again(w.p, SCREEN_W, SCREEN_H, 160); again.begin();
            CHECK(again.solo.board.moves() == w.b.solo.board.moves() && !again.solo.my_turn());
        }
        w.run(2 * SEC);
    }
    CHECK(w.b.solo.board.over() && w.b.solo.won + w.b.solo.lost <= 1);
    w.b.new_solo(); w.run(2 * SEC);
    CHECK(w.b.solo.my_turn() && w.b.solo.board.moves().size() == 1);  // Kirby went first this time
}

// ---- Star Lines between two clocks ----

static bool same(Pair &w) {
    Match &a = w.a->pal.match, &b = w.b->pal.match;
    return a.board.moves() == b.board.moves() && a.board.golden() == b.board.golden() && a.me() != b.me() &&
           a.my_score() == b.their_score() && a.their_score() == b.my_score();
}
static bool turn(Brain &c, uint32_t &r) {
    Match &m = c.pal.match;
    if (!m.my_turn() || (m.board.over() && !m.fresh())) return false;
    StarLines sky; sky.start(0);
    return c.play_match(any_spot(m.fresh() ? sky : m.board, r));
}

static void a_match_is_played_to_the_end() {
    Pair w; w.run(15 * SEC); uint32_t r = 9;
    CHECK(turn(*w.a, r) && !w.a->pal.match.my_turn()); w.run(3 * SEC);
    CHECK(same(w) && w.b->pal.match.my_turn() && w.b->pal.toast() == "STAR LINES: YOUR TURN");
    for (int i = 0; i < 40; i++) { turn(*w.a, r); w.run(3 * SEC); turn(*w.b, r); w.run(3 * SEC); }
    Match &a = w.a->pal.match, &b = w.b->pal.match;
    CHECK(same(w) && a.board.over() && a.won == b.lost && a.lost == b.won && a.won + a.lost <= 1);
    b.clear(); CHECK(b.fresh() && turn(*w.b, r)); w.run(5 * SEC);
    CHECK(same(w) && a.board.moves().size() == 1 && a.my_turn() && a.me() == 1);  // a new one, started by the other
}

static void a_match_survives_anything() {
    const char *seeds = getenv("SEEDS");
    for (int seed = 1; seed <= (seeds ? atoi(seeds) : 15); seed++) {
        Pair w; uint32_t r = (uint32_t)seed * 7919;
        w.relay.seed = r; w.relay.lose = w.relay.repeat = w.relay.shuffle = true;
        int finished = 0;
        for (int i = 0; i < 60; i++) {
            for (Brain *c : {w.a.get(), w.b.get()}) {
                if (c->pal.match.board.over()) { finished++; c->pal.match.clear(); }
                if (w.relay.dice(3)) turn(*c, r);  // both may start one at once
                if (w.relay.dice(2)) c->nudge();
            }
            if (!w.relay.dice(9)) w.power(true, w.relay.dice(2));
            if (!w.relay.dice(9)) w.power(false, true);
            if (!w.relay.dice(15)) w.relay.restart(w.relay.dice(2));
            w.run((1 + w.relay.dice(90)) * SEC);
        }
        w.relay.lose = w.relay.repeat = w.relay.shuffle = false;
        w.run(15 * MIN);
        CHECK(same(w) && w.a->pal.link.outbox().empty() && w.b->pal.link.outbox().empty());
        CHECK(finished > 0 || w.a->pal.match.board.moves().size() > 3);
        if (!same(w)) { printf("  seed %d\n", seed); break; }
    }
}

static void starting_at_the_same_moment_leaves_one_game() {
    Pair w; w.run(15 * SEC); uint32_t r = 4;
    CHECK(turn(*w.a, r) && turn(*w.b, r)); w.run(10 * SEC);
    CHECK(same(w) && w.a->pal.match.board.moves().size() == 1 && w.a->pal.match.my_turn() != w.b->pal.match.my_turn());
}

static void a_nudge_reminds_and_repairs() {
    Pair w; w.run(15 * SEC); uint32_t r = 4;
    turn(*w.a, r); w.run(20 * SEC);
    CHECK(!w.a->nudge()); w.run(1 * MIN);
    CHECK(!w.b->nudge() && w.a->nudge()); w.run(3 * SEC);
    CHECK(w.b->pal.toast() == "THEY ARE WAITING FOR YOUR MOVE");
    w.run(1 * MIN); CHECK(!w.b->pal.link.outbox().size());
    // The other clock lost its copy, but the nudge brings it back.
    w.pb.files.erase("match"); w.power(false, true); w.run(10 * SEC);
    CHECK(!w.b->pal.match.started() && w.a->nudge()); w.run(5 * SEC); CHECK(same(w));
    // And the other way round: a clock that is behind is caught up.
    const std::string old = w.pa.files["match"];
    turn(*w.b, r); w.run(5 * SEC); w.pa.files["match"] = old; w.power(true, false); w.run(1 * MIN);
    CHECK(!same(w) && w.a->nudge()); w.run(5 * SEC); CHECK(same(w));
}

static void turns_stay_quiet_at_night_and_over_a_draft() {
    Pair w(22); w.run(15 * SEC); uint32_t r = 4;
    turn(*w.a, r); w.run(1 * MIN);
    CHECK(same(w) && w.b->pal.chimes() == 0 && w.b->pal.toast().empty());  // there if you look, but silent
    Pair v; v.run(15 * SEC); v.b->pal.composing = true; turn(*v.a, r); v.run(1 * MIN);
    CHECK(v.b->pal.toast().empty());
    v.b->pal.composing = false; v.run(1 * SEC); CHECK(v.b->pal.toast() == "STAR LINES: YOUR TURN");
}

static void an_unpaired_clock_cannot_start_a_match() {
    World w; w.b.begin(); w.run(5 * SEC);
    CHECK(!w.b.play_match(3) && !w.b.pal.match.started());
}

static void pairing_again_clears_the_match() {
    Pair w; w.run(15 * SEC); uint32_t r = 4; turn(*w.a, r); w.run(5 * SEC);
    CHECK(w.b->pal.match.started());
    const std::string code = w.a->pair_new(); w.b->pair_with(code); w.run(5 * SEC);
    CHECK(!w.a->pal.match.started() && !w.b->pal.match.started());
}

std::vector<Test> play_tests() {
    return {
        T(moods_follow_the_day), T(moods_follow_the_weather), T(no_time_and_no_weather_is_calm),
        T(ignored_kirby_gets_lonely_then_excited), T(a_night_alone_is_not_lonely),
        T(petting_makes_him_happy_and_poking_does_not), T(waking_it_at_night_is_gentle), T(a_hi_cheers_him_up),
        T(three_in_a_row_scores), T(the_golden_spot_doubles), T(lines_do_not_wrap_round_the_edge),
        T(broken_games_are_refused), T(kirby_is_a_fair_match), T(playing_kirby_needs_nothing_else),
        T(a_match_is_played_to_the_end), T(a_match_survives_anything), T(starting_at_the_same_moment_leaves_one_game),
        T(a_nudge_reminds_and_repairs), T(turns_stay_quiet_at_night_and_over_a_draft),
        T(an_unpaired_clock_cannot_start_a_match), T(pairing_again_clears_the_match),
    };
}
