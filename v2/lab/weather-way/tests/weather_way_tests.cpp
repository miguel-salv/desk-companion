// Weather on its way: what it may promise, and when. The feature layer's own
// tests are at the end, using the small example feature.
#include "core/weather_way.h"
#include "example.h"
#include "pair.h"


static constexpr int64_t H = 3600, STEP = 3 * H;

// One step of a reply, written the way OpenWeatherMap writes it.
struct Step { int id; int pop = -1; double mm = 0; int temp = 60; int gust = 0; };
static std::string reply_from(int64_t first_by, const std::vector<Step> &steps) {
    std::string s = R"({"cod":"200","list":[)";
    for (size_t i = 0; i < steps.size(); i++) {
        const Step &e = steps[i];
        const int g = e.id / 100;
        const char *word = g == 2 ? "Thunderstorm" : g == 3 ? "Drizzle" : g == 5 ? "Rain" : g == 6 ? "Snow" : g == 7 ? "Fog" : e.id == 800 ? "Clear" : "Clouds";
        s += std::string(i ? "," : "") + R"({"dt":)" + std::to_string(first_by + (int64_t)i * STEP) + R"(,"main":{"temp":)" + std::to_string(e.temp) +
             R"(,"temp_min":)" + std::to_string(e.temp - 1) + R"(,"temp_max":)" + std::to_string(e.temp + 1) + R"(},"weather":[{"id":)" +
             std::to_string(e.id) + R"(,"main":")" + word + R"("}],"clouds":{"all":40},"wind":{"speed":4,"gust":)" + std::to_string(e.gust) + "}";
        if (e.pop >= 0) s += R"(,"pop":)" + std::to_string(e.pop / 100.0);
        if (e.mm > 0) s += (g == 6 ? R"(,"snow":{"3h":)" : R"(,"rain":{"3h":)") + std::to_string(e.mm) + "}";
        s += R"(,"sys":{"pod":"d"}})";
    }
    return s + "]}";
}
static std::vector<ForecastStep> steps_of(int64_t first_by, const std::vector<Step> &list) {
    std::vector<ForecastDay> days;
    std::vector<ForecastStep> steps;
    CHECK(parse_forecast(reply_from(first_by, list), days, &steps));
    return steps;
}
static std::vector<Step> dry(int n) { return std::vector<Step>((size_t)n, Step{800, 0}); }
static std::vector<Step> with(std::vector<Step> a, const std::vector<Step> &b) { a.insert(a.end(), b.begin(), b.end()); return a; }

// 1 July 2026, 8 AM in New York. Steps end at 11 AM, 2 PM, 5 PM and so on.
static constexpr int64_t EIGHT_AM = 1782907200, ELEVEN = EIGHT_AM + STEP;
static const char *const RAINING = R"({"weather":[{"id":501,"main":"Rain"}],"main":{"temp":60},"wind":{"speed":3},"name":"T"})";

struct Clock : World {
    explicit Clock(const std::vector<Step> &list, const char *tz = "EST5EDT,M3.2.0,M11.1.0") : World(true, tz) {
        p.forecast_body = reply_from(ELEVEN, list);
        p.temp = 60;
        b.begin();
        run(1 * MIN);
    }
    WeatherWay &way() { return *(WeatherWay *)b.features.find("front"); }
    AheadWords say() { return way().words(b); }
    bool head(const char *s) { const std::string h = say().head; if (h != s) printf("  it said: %s\n", h.c_str()); return h == s; }
    bool line(const char *s) { const std::string h = say().line; if (h != s) printf("  it said: %s\n", h.c_str()); return h == s; }
    bool more(const char *s) { const std::string h = say().more; if (h != s) printf("  it said: %s\n", h.c_str()); return h == s; }
};

static void it_says_by_when_and_never_exactly_when() {
    Clock w(with(dry(2), {{500, 80, 1.2}, {501, 90, 6}, {800, 0}, {800, 0}, {800, 0}, {800, 0}, {800, 0}}));
    CHECK(w.head("RAIN BY 5 PM") && w.line("AFTER 2 PM, GONE BY 8 PM") && w.more("80% LIKELY, LIGHT"));
    CHECK(w.way().news(w.b) == "RAIN BY 5 PM" && !w.way().ahead().clear(9 * H) && w.way().ahead().clear(5 * H));
}

static void the_reply_is_read_in_full() {
    auto s = steps_of(ELEVEN, {{211, 100, 20}, {511, 70, 2}, {616, 70, 2}, {601, 60, 3}, {741}, {711}, {761}, {771}, {800, 0, 0, 60, 40}, {301, 55, .2}, {800}});
    const Coming want[] = {Coming::Storm, Coming::Ice, Coming::Sleet, Coming::Snow, Coming::Fog, Coming::Smoke, Coming::Dust, Coming::Wind, Coming::Wind, Coming::Rain};
    CHECK(s.size() == 10);
    for (size_t i = 0; i < s.size() && i < 10; i++) CHECK(s[i].kind == want[i]);
    CHECK(s[0].pop == 100 && s[0].tenths_mm == 200 && s[9].tenths_mm == 2 && s[8].wind_mph == 40);
    s = steps_of(ELEVEN, {{500, 10, .1}, {500, 30, .4}, {500, 50, 1}, {804, 70}, {804, 0, 2}, {804, 60, 0, 20}, {500}});
    CHECK(s[0].kind == Coming::Dry && s[0].cloudy);          // too unlikely to mention
    CHECK(s[1].kind == Coming::Rain && !s[1].likely);
    CHECK(s[2].kind == Coming::Rain && s[2].likely);
    CHECK(s[3].kind == Coming::Rain && !s[3].likely);        // likely, but it names no rain
    CHECK(s[4].kind == Coming::Dry);                         // an amount with no chance at all
    CHECK(s[5].kind == Coming::Snow);                        // the same below freezing
    CHECK(s[6].kind == Coming::Rain && s[6].likely && s[6].pop == -1);  // it didn't give a chance
    std::vector<ForecastDay> days;
    for (const char *bad : {"", "{}", R"({"list":[{"dt":"x"}]})", R"({"list":[{"dt":5}]})", "<html>"}) {
        CHECK(!parse_forecast(bad, days, &s));
        CHECK(s.size() == 7);  // the old one is kept
    }
}

static void missing_is_never_dry() {
    World w; w.p.forecast_works = false; w.p.weather_works = false; w.b.begin(); w.run(1 * MIN);
    WeatherWay &way = *(WeatherWay *)w.b.features.find("front");
    CHECK(way.ahead().trust == Ahead::Trust::None && !way.ahead().clear(1) && way.words(w.b).head == "NO FORECAST" && way.news(w.b).empty());
    w.p.weather_status = 401; w.p.weather_works = true; w.run(6 * MIN);
    CHECK(way.words(w.b).more == "KEY REFUSED");
    World off; off.p.wifi_exists = false; off.b.begin(); off.run(1 * MIN);
    WeatherWay &way2 = *(WeatherWay *)off.b.features.find("front");
    CHECK(way2.words(off.b).more == "WAITING FOR THE TIME" && way2.words(off.b).head == "NO FORECAST");
}

static void an_unknown_time_promises_nothing() {
    World w; w.p.time_server_works = false; w.p.forecast_body = reply_from(ELEVEN, dry(10)); w.b.begin(); w.run(5 * MIN);
    WeatherWay &way = *(WeatherWay *)w.b.features.find("front");
    CHECK(w.b.weather.has_forecast() && way.ahead().trust == Ahead::Trust::None && !way.ahead().clear(1));
    w.p.time_server_works = true; w.run(6 * MIN);
    CHECK(way.ahead().trust == Ahead::Trust::Good && way.ahead().clear(6 * H));
}

static void a_wrong_time_or_a_hole_promises_nothing() {
    const auto s = steps_of(ELEVEN, dry(10));
    CHECK(look_ahead(s, 0, EIGHT_AM - 40 * 24 * H, nullptr).trust == Ahead::Trust::None);
    CHECK(look_ahead(s, 0, EIGHT_AM + 40 * 24 * H, nullptr).trust == Ahead::Trust::None);
    CHECK(look_ahead(s, 0, EIGHT_AM, nullptr).clear(24 * H));
    auto hole = s;
    hole.erase(hole.begin() + 1);
    const Ahead a = look_ahead(hole, 0, EIGHT_AM, nullptr);
    CHECK(a.steps.size() == 1 && a.known_until == ELEVEN && a.clear(2 * H) && !a.clear(6 * H));
    CHECK(look_ahead({}, 0, EIGHT_AM, nullptr).trust == Ahead::Trust::None);
    Clock w({{800, 0}, {800, 0}, {800, 0}});
    CHECK(w.head("NO RAIN EXPECTED") && w.line("BEFORE 5 PM") && w.more("NOTHING KNOWN AFTER THAT"));
}

static void an_old_forecast_says_so_and_then_goes() {
    Clock w(with(dry(4), {{501, 90, 6}, {800, 0}, {800, 0}, {800, 0}, {800, 0}, {800, 0}}));
    w.p.forecast_works = w.p.weather_works = false;
    w.run(2 * HOUR + 50 * MIN); CHECK(w.way().ahead().trust == Ahead::Trust::Good);
    w.run(20 * MIN);
    CHECK(w.head("OLD FORECAST") && w.line("FROM 3 HR AGO") && w.more("IT SAID RAIN BY 11 PM") && w.way().news(w.b).empty());
    CHECK(!w.way().ahead().clear(1));
    w.run(9 * HOUR); CHECK(w.head("NO FORECAST"));
    w.p.forecast_works = w.p.weather_works = true;
    w.p.forecast_body = reply_from(ELEVEN + 9 * H, dry(10));
    w.run(6 * MIN); CHECK(w.head("NO RAIN EXPECTED"));
    CHECK(w.more(""));
}

static void rain_now_says_when_it_should_stop() {
    Clock w({{501, 90, 6}, {501, 90, 6}, {800, 0}, {500, 40, 1}, {800, 0}, {800, 0}, {800, 0}, {800, 0}, {800, 0}});
    CHECK(w.head("RAIN BY 11 AM") && w.line("ANY TIME NOW, GONE BY 2 PM"));
    w.p.weather_body = RAINING; w.run(11 * MIN);
    CHECK(w.head("RAIN NOW") && w.line("SHOULD STOP BY 2 PM") && w.more("MAYBE MORE BY 8 PM"));
    CHECK(w.way().ahead().stops_known && w.way().ahead().stops == ELEVEN + STEP);
    // Raining although the forecast said it wouldn't: over by the end of these three hours.
    Clock surprise(dry(10)); surprise.p.weather_body = RAINING; surprise.run(11 * MIN);
    CHECK(surprise.head("RAIN NOW") && surprise.line("SHOULD STOP BY 11 AM") && !surprise.way().ahead().clear(1));
    Clock all_day(std::vector<Step>(10, Step{501, 90, 6})); all_day.p.weather_body = RAINING; all_day.run(11 * MIN);
    CHECK(all_day.line("NOT STOPPING BEFORE 2 PM") && !all_day.way().ahead().stops_known);
    // No forecast, but it is raining: still say that much.
    World none; none.p.forecast_works = false; none.p.weather_body = RAINING; none.b.begin(); none.run(1 * MIN);
    CHECK(((WeatherWay *)none.b.features.find("front"))->words(none.b).head == "RAIN NOW");
}

static void nearly_over_and_still_dry_looks_to_the_next_three_hours() {
    const auto s = steps_of(ELEVEN, {{501, 90, 6}, {501, 90, 6}, {800, 0}, {800, 0}});
    CHECK(look_ahead(s, 0, EIGHT_AM + H, nullptr).next().by == ELEVEN);
    const Front f = look_ahead(s, 0, ELEVEN - 600, nullptr).next();
    CHECK(f.by == ELEVEN + STEP && f.from == ELEVEN - 600 && f.until == ELEVEN + STEP && f.ends);
    const auto one = steps_of(ELEVEN, {{501, 90, 6}, {800, 0}, {800, 0}});
    CHECK(look_ahead(one, 0, ELEVEN - 600, nullptr).next().by == ELEVEN);
    CHECK(!look_ahead(one, 0, ELEVEN, nullptr).next());
}

static void something_worse_behind_is_mentioned() {
    Clock w({{741}, {800, 0}, {202, 90, 20}, {800, 0}, {800, 0}, {800, 0}, {800, 0}, {800, 0}, {800, 0}});
    CHECK(w.head("FOG BY 11 AM") && w.more("THEN STORM BY 5 PM"));
    Clock m({{800, 0}, {500, 30, 1}, {500, 80, 2}, {800, 0}, {800, 0}, {800, 0}, {800, 0}, {800, 0}, {800, 0}});
    CHECK(m.head("MAYBE RAIN BY 2 PM") && m.more("THEN RAIN BY 5 PM"));
    Clock g({{800, 0}, {800, 0, 0, 60, 41}, {800, 0}, {800, 0}, {800, 0}, {800, 0}, {800, 0}, {800, 0}, {800, 0}});
    CHECK(g.head("WIND BY 2 PM") && g.more("UP TO 41 MPH"));
}

static void tomorrow_and_overnight_are_named() {
    Clock w(with(dry(5), {{500, 70, 1}, {800, 0}, {800, 0}, {800, 0}, {800, 0}}));  // 11 PM to 2 AM
    CHECK(w.head("RAIN BY 2 AM") && w.line("OVERNIGHT"));
    Clock t(with(dry(7), {{601, 70, 4}, {601, 70, 4}, {800, 0}}));  // 5 to 8 AM
    CHECK(t.head("SNOW BY 8 AM") && t.line("TOMORROW, GONE BY 11 AM"));
    Clock far(with(dry(9), {{500, 90, 5}}));  // starts 27 hours away
    CHECK(far.head("NO RAIN EXPECTED") && far.line("FOR THE NEXT 24 HOURS"));
}

static void a_changed_forecast_is_admitted() {
    Clock w(with(dry(2), {{501, 90, 6}, {800, 0}, {800, 0}, {800, 0}, {800, 0}, {800, 0}, {800, 0}, {800, 0}}));
    CHECK(w.head("RAIN BY 5 PM"));
    const unsigned v = w.way().version();
    w.p.forecast_body = reply_from(ELEVEN, with(dry(3), {{501, 90, 6}, {800, 0}, {800, 0}, {800, 0}, {800, 0}, {800, 0}, {800, 0}}));
    w.run(61 * MIN);
    CHECK(w.head("RAIN BY 8 PM") && w.more("IT WAS BY 5 PM") && w.way().version() == v + 1);
    w.p.forecast_body = reply_from(ELEVEN, dry(10)); w.run(60 * MIN);
    CHECK(w.head("NO RAIN EXPECTED") && w.more("RAIN BY 8 PM IS OFF"));
    w.run(3 * HOUR + 5 * MIN); CHECK(w.say().more != "RAIN BY 8 PM IS OFF");
    // Time passing isn't a change, and neither is the same forecast again.
    Clock same({{501, 90, 6}, {800, 0}, {501, 90, 6}, {800, 0}, {800, 0}, {800, 0}, {800, 0}, {800, 0}, {800, 0}, {800, 0}});
    same.run(4 * HOUR); CHECK(same.head("RAIN BY 5 PM") && same.more("90% LIKELY"));
}

static void a_cold_evening_is_mentioned_on_a_dry_day() {
    Clock w({{800, 0}, {800, 0, 0, 62}, {800, 0, 0, 55}, {800, 0, 0, 41}, {800, 0, 0, 30}, {800, 0}, {800, 0}, {800, 0}, {800, 0}});
    CHECK(w.head("NO RAIN EXPECTED") && w.more("19F COLDER BY 8 PM"));  // the 30 is too far off to matter
}

static void another_city_forgets_everything() {
    Clock w(with(dry(2), {{501, 90, 6}, {800, 0}, {800, 0}, {800, 0}, {800, 0}, {800, 0}, {800, 0}}));
    w.p.forecast_body = reply_from(ELEVEN, dry(10)); w.p.forecast_works = false;
    w.b.set_setting("city", "Oslo,NO"); w.run(1 * MIN);
    CHECK(w.head("NO FORECAST"));
    w.p.forecast_works = true; w.run(6 * MIN);
    CHECK(w.head("NO RAIN EXPECTED") && w.more(""));
}

static void midnight_the_clocks_changing_and_half_hours() {
    Clock w(with(dry(4), {{501, 90, 6}, {800, 0}, {800, 0}, {800, 0}, {800, 0}, {800, 0}}));
    w.b.set_setting("timezone", "IST-5:30"); w.run(1 * MIN);  // 11 PM in New York is 8:30 AM there
    CHECK(w.head("RAIN BY 8:30 AM") && w.line("TOMORROW") && hour_text(ELEVEN, true) == "8PM");
    timezone_apply("EST5EDT,M3.2.0,M11.1.0");
    // The clocks go back at 2 AM on 1 November 2026, 6 AM UTC.
    CHECK(hour_text(1793512800 - H) == "1 AM" && hour_text(1793512800) == "1 AM" && hour_text(1793512800 + 11 * H) == "NOON");
    CHECK(hour_text(EIGHT_AM + 16 * H) == "12 AM");
    timezone_apply("EST5EDT,M3.2.0,M11.1.0");
}

static void words_always_fit() {
    const int ids[] = {800, 804, 500, 502, 511, 601, 202, 741, 711, 771};
    uint32_t seed = 5;
    auto dice = [&](uint32_t n) { seed = seed * 1103515245u + 12345u; return (seed >> 16) % n; };
    World w; w.b.begin(); w.run(1 * MIN);
    for (int i = 0; i < 1500; i++) {
        if (i == 750) w.b.set_setting("timezone", "IST-5:30");  // the longest times
        std::vector<Step> list;
        for (int k = 0; k < 10; k++) list.push_back({ids[dice(10)], (int)dice(101), dice(200) / 10.0, (int)dice(120) - 20, (int)dice(90)});
        w.p.forecast_body = reply_from((w.p.utc() / STEP + 1) * STEP, list);
        w.p.weather_body = dice(4) ? "" : RAINING;
        w.b.weather.restart(); w.p.ms += (int64_t)dice(7200) * 1000; w.run(3 * SEC);
        const AheadWords s = ((WeatherWay *)w.b.features.find("front"))->words(w.b);
        const bool fit = !s.head.empty() && s.head.size() <= AheadWords::LINE && s.line.size() <= AheadWords::LINE && s.more.size() <= AheadWords::MORE;
        CHECK(fit);
        if (!fit) printf("  %s | %s | %s\n", s.head.c_str(), s.line.c_str(), s.more.c_str());
    }
    timezone_apply("EST5EDT,M3.2.0,M11.1.0");
}

static void their_weather_rides_with_the_status() {
    Pair w;
    w.pa.forecast_body = reply_from(ELEVEN + 3 * H, {{800, 0}, {601, 80, 4}, {800, 0}, {800, 0}, {800, 0}, {800, 0}, {800, 0}, {800, 0}, {800, 0}});
    w.pb.forecast_body = reply_from(ELEVEN + 3 * H, dry(10));
    w.b->set_setting("timezone", "GMT0BST,M3.5.0/1,M10.5.0"); w.a->weather.restart();
    w.run(2 * MIN);
    // It is noon for A. Snow between 2 and 5 PM there, whatever the time is for B.
    timezone_apply("EST5EDT,M3.2.0,M11.1.0"); w.a->tick();
    CHECK(WeatherWay::theirs(*w.b).find("SNOW THERE BY ") == 0 && WeatherWay::theirs(*w.a).empty());
    CHECK(w.a->pal.link.outbox().empty());  // never waits in the queue
    w.run(4 * HOUR, false, true); CHECK(WeatherWay::theirs(*w.b).empty());  // they went quiet: don't repeat it
    w.a->pair_new(); CHECK(w.a->pal.theirs().ahead.empty());
}

static void strange_messages_from_the_other_clock_are_ignored() {
    Pair w; w.run(1 * MIN);
    TheirStatus &s = const_cast<TheirStatus &>(w.b->pal.theirs());
    s.at_utc = w.b->utc();
    const std::string soon = std::to_string(w.b->utc() + 2 * H);
    for (const std::string &bad : {std::string(""), std::string("rain"), "99 1 " + soon, "-3 1 " + soon, std::string("5 1 12"), std::string("5 1 99999999999999"), std::string("5 1"), "0 1 " + soon}) {
        s.ahead = bad;
        CHECK(WeatherWay::theirs(*w.b).empty());
    }
    s.ahead = "5 0 " + soon + " something newer";
    CHECK(WeatherWay::theirs(*w.b).find("MAYBE RAIN THERE BY") == 0);
    s.at_utc -= 4 * H; CHECK(WeatherWay::theirs(*w.b).empty());
}

static void alarm_and_timer_ring_through_bad_weather() {
    World w; w.starts_at(2026, 7, 1, 6, 58);
    w.p.forecast_body = reply_from((w.p.real_utc / STEP + 1) * STEP, {{202, 100, 30}, {202, 100, 30}});
    w.p.weather_body = RAINING; w.p.storage_works = false;
    w.b.begin(); w.b.alarm.hour = 7; w.b.alarm.minute = 0; w.b.alarm.on = true; w.b.alarm_changed();
    w.b.timer.minutes = 3; w.b.timer.seconds = 0; w.b.timer.start(w.p.ms);
    int alarms = 0, timers = 0;
    for (int i = 0; i < 1200; i++) {
        if (i % 40 == 0) w.b.weather.restart();
        if (i % 90 == 0) w.p.forecast_body = i % 180 ? "{\"list\":[{\"dt\":" : "";
        w.run(500);
        if (w.b.ringing() == Ringing::Alarm) { alarms++; w.b.dismiss(); }
        else if (w.b.ringing() == Ringing::Timer) { timers++; w.b.dismiss(); }
    }
    CHECK(alarms == 1 && timers == 1);
}

static void two_weeks_with_a_bad_connection_never_show_a_past_or_false_promise() {
    World w; w.b.begin();
    WeatherWay &way = *(WeatherWay *)w.b.features.find("front");
    uint32_t seed = 11;
    auto dice = [&](uint32_t n) { seed = seed * 1103515245u + 12345u; return (seed >> 16) % n; };
    for (int i = 0; i < 14 * 48; i++) {  // half an hour at a time
        w.p.wifi_exists = dice(6) > 0; w.p.forecast_works = dice(4) > 0;
        std::vector<Step> list;
        const int64_t first = w.p.utc() / STEP + 1;
        for (int k = 0; k < 10; k++) list.push_back((first + k) % 7 == 0 ? Step{501, 90, 6} : Step{800, 0});  // always the same truth
        w.p.forecast_body = reply_from(first * STEP, list);
        w.run(30 * MIN, 5000);
        const Ahead &a = way.ahead();
        const Front f = a.next();
        if (a.trust == Ahead::Trust::None) { CHECK(!a.clear(1)); continue; }
        CHECK(a.steps[0].by > w.p.utc() - 6 && a.steps.size() <= 10 && w.b.weather.steps().size() <= 10);
        CHECK(!f || f.by / STEP % 7 == 0);
        CHECK(f || a.known_until < a.now + 21 * H);
        if (a.trust == Ahead::Trust::Good) CHECK(way.words(w.b).more.rfind("IT WAS", 0) != 0);
    }
    for (auto &f : w.p.files) CHECK(f.first.rfind("f-front", 0) != 0);  // it saves nothing
}


// ---- The feature layer ----

struct ExPair : Pair {
    ExPair() { add(true, true); }
    void add(bool first, bool second) {
        if (first) { a->features.add(std::make_unique<Example>()); a->features.find("ex")->begin(pa, *a); }
        if (second) { b->features.add(std::make_unique<Example>()); b->features.find("ex")->begin(pb, *b); }
    }
    void power(bool first, bool second) { Pair::power(first, second); add(first, second); }
};

static Example &ex(Brain &b) { return *(Example *)b.features.find("ex"); }

static void a_feature_reaches_the_other_clock() {
    ExPair w; w.run(5 * SEC);
    for (int i = 0; i < 10; i++) ex(*w.a).add_one(w.pa);
    w.run(20 * SEC);
    CHECK(ex(*w.b).theirs() == 10 && ex(*w.b).mine() == 0 && w.a->pal.link.outbox().empty());
}

static void a_feature_survives_power_cuts_and_a_bad_relay() {
    ExPair w; w.relay.lose = w.relay.repeat = w.relay.shuffle = true;
    for (int i = 0; i < 20; i++) {
        ex(*w.a).add_one(w.pa); ex(*w.b).add_one(w.pb);
        w.run(7 * SEC);
        if (i % 4 == 0) w.power(i % 8 == 0, i % 8 != 0);
    }
    w.relay.lose = false; w.run(15 * MIN);  // some wait for the next JOIN
    CHECK(ex(*w.a).theirs() == 20 && ex(*w.b).theirs() == 20);
}

static void a_feature_waits_while_the_other_is_off_and_leaves_room_for_notes() {
    ExPair w; w.run(5 * SEC);
    for (int i = 0; i < 100; i++) { ex(*w.a).add_one(w.pa); w.run(6 * SEC, true, false); }
    CHECK(w.a->pal.link.outbox().size() == Link::MAX_WAITING - Features::LEAVE_FREE);
    CHECK(w.a->send_note("still room"));
    w.run(5 * MIN);
    CHECK(ex(*w.b).theirs() == 100 && w.read_b.size() == 1);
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

std::vector<Test> weather_way_tests() {
    return {T(it_says_by_when_and_never_exactly_when),
            T(the_reply_is_read_in_full),
            T(missing_is_never_dry),
            T(an_unknown_time_promises_nothing),
            T(a_wrong_time_or_a_hole_promises_nothing),
            T(an_old_forecast_says_so_and_then_goes),
            T(rain_now_says_when_it_should_stop),
            T(nearly_over_and_still_dry_looks_to_the_next_three_hours),
            T(something_worse_behind_is_mentioned),
            T(tomorrow_and_overnight_are_named),
            T(a_changed_forecast_is_admitted),
            T(a_cold_evening_is_mentioned_on_a_dry_day), T(another_city_forgets_everything),
            T(midnight_the_clocks_changing_and_half_hours),
            T(words_always_fit),
            T(their_weather_rides_with_the_status),
            T(strange_messages_from_the_other_clock_are_ignored),
            T(alarm_and_timer_ring_through_bad_weather),
            T(two_weeks_with_a_bad_connection_never_show_a_past_or_false_promise),
            T(a_feature_reaches_the_other_clock), T(a_feature_survives_power_cuts_and_a_bad_relay),
            T(a_feature_waits_while_the_other_is_off_and_leaves_room_for_notes), T(unknown_messages_do_not_block_the_rest),
            T(a_crash_loop_switches_features_off_but_not_the_clock), T(the_timer_survives_a_restart)};
}
