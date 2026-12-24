// v2 as it ships: one clock, with everything about a second one switched off.
// The other test files run with TWO_CLOCKS on, so they cover both.
#include "check.h"

int failures = 0;

static std::string ask(World &w, const char *method, const char *path, const std::string &body = "") {
    w.p.reply = {};
    w.p.requests.push_back({method, path, "192.168.4.1", body, true});
    w.run(500);
    return w.p.reply.body;
}

static void setup_never_mentions_a_second_clock() {
    World w(false); w.b.begin(); w.run(1 * SEC);
    CHECK(ask(w, "GET", "/api/state").find("\"two_clocks\":false") != std::string::npos);
    CHECK(ask(w, "POST", "/api/new-code").empty() && w.p.reply.status == 404);
    // A page left open from the old firmware may still send these. The rest is saved.
    CHECK(ask(w, "POST", "/api/save", R"({"city":"Oslo,NO","relay":"nonsense","pair":"ABCD"})") == "{\"ok\":true}");
    CHECK(w.b.settings().city == "Oslo,NO" && w.b.settings().relay.empty());
}

static void an_old_link_stays_asleep() {
    FakeRelay relay;
    World w; w.p.relay = &relay;
    w.p.texts["pair"] = "A " + Pairing::make_code(w.p);
    w.p.texts["relay"] = "10.0.0.2:7707";
    w.b.begin(); w.run(1 * HOUR);
    CHECK(relay.seen.empty() && !w.b.pal.link.pairing().ready());
    CHECK(w.b.pair_new().empty() && !w.b.pair_with(Pairing::make_code(w.p)));
    CHECK(!w.b.say_hi() && !w.b.send_kirby() && w.b.pal.unread() == 0);
}

static void the_clock_itself_all_works() {
    World w; w.b.begin(); w.run(10 * SEC);
    CHECK(w.b.clock.known() && w.b.weather.has_now() && w.b.clock_status().empty() && w.b.weather_status().empty());
    w.b.timer.minutes = 0; w.b.timer.seconds = 5;
    w.b.timer.start(w.b.now());
    w.run(6 * SEC); CHECK(w.b.ringing() == Ringing::Timer);
    w.b.dismiss(); CHECK(w.b.ringing() == Ringing::No);
    struct tm t; CHECK(w.b.local_time(t));
    w.b.alarm.hour = (t.tm_hour + 1) % 24; w.b.alarm.minute = t.tm_min; w.b.alarm.on = true;
    w.b.alarm_changed();
    w.run(61 * MIN); CHECK(w.b.ringing() == Ringing::Alarm);
    w.b.dismiss();
    CHECK(w.b.play_solo(0) && !w.b.play_match(1));  // you go first in the first game
    w.run(10 * SEC); CHECK(w.b.solo.board.moves().size() > 1);  // and Kirby answers
    w.b.pet(); w.run(1 * SEC); CHECK(w.b.mood.now() == Feeling::Happy);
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

int main() {
    const std::vector<Test> all = {T(setup_never_mentions_a_second_clock), T(an_old_link_stays_asleep), T(the_clock_itself_all_works),
                                   T(the_timer_survives_a_restart)};
    int passed = 0;
    for (const Test &t : all) {
        const int before = failures;
        t.second();
        passed += failures == before;
        printf("%s %s\n", failures == before ? "ok    " : "FAILED", t.first);
    }
    printf("%d of %d tests passed\n", passed, (int)all.size());
    return failures ? 1 : 0;
}
