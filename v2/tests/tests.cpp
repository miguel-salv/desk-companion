// Unit tests for the clock's logic. Run with ctest, or run the program directly.
#include "check.h"
#include "core/dates.h"
#include "core/touch_filter.h"

int failures = 0;

// ---- One test for each problem listed in plan.md, "What v1 gets wrong" ----

static void v1_weather_keeps_updating() {
    World w; w.b.begin(); w.run(1 * MIN);
    CHECK(w.b.weather.current().temp_f == 72);
    w.p.temp = 40;
    w.run(11 * MIN);
    CHECK(w.b.weather.current().temp_f == 40);
    w.run(12 * HOUR);
    CHECK(w.p.count("/weather?") >= 70);
}

static void v1_failed_forecast_is_retried() {
    World w; w.p.forecast_works = false; w.b.begin(); w.run(20 * MIN);
    CHECK(w.b.weather.has_now());
    CHECK(!w.b.weather.has_forecast());
    CHECK(w.p.count("/forecast?") >= 4);
    w.p.forecast_works = true;
    w.run(6 * MIN);
    CHECK(w.b.weather.has_forecast());
}

static void v1_never_shows_a_made_up_time() {
    World w; w.p.wifi_exists = false; w.b.begin(); w.run(1 * HOUR);
    CHECK(w.hhmm() == "unknown");
    CHECK(w.b.clock_status() == "FINDING WI-FI");
    w.p.wifi_exists = true;  // Wi-Fi turns up late
    w.run(90 * SEC);
    CHECK(w.hhmm() == "09:01" || w.hhmm() == "09:00");
    CHECK(w.b.clock_status().empty());
}

static void v1_failed_time_sync_is_retried() {
    World w; w.p.time_server_works = false; w.b.begin(); w.run(30 * MIN);
    CHECK(w.hhmm() == "unknown");
    CHECK(w.b.clock_status() == "SETTING TIME");
    CHECK(w.p.sync_attempts >= 5);
    w.p.time_server_works = true;
    w.run(6 * MIN + 10 * SEC);
    CHECK(w.hhmm() == "08:36");
}

static void v1_startup_never_waits() {
    World w; w.p.wifi_exists = false;
    w.b.begin();
    CHECK(w.p.ms == 0);
    w.b.tick();  // the first frame can be drawn straight away
    CHECK(w.p.wifi_attempts == 1);
    CHECK(w.b.display() == DisplayMode::Awake);
}

static void v1_idle_screen_is_never_black() {
    World w; w.starts_at(2026, 7, 1, 20, 0); w.b.begin(); w.run(10 * SEC);
    CHECK(w.b.display() == DisplayMode::Awake);
    w.run(2 * MIN);
    CHECK(w.b.display() == DisplayMode::Resting);
    w.run(1 * HOUR);
    CHECK(w.b.display() == DisplayMode::Night);
    w.b.touched(); w.b.tick();
    CHECK(w.b.display() == DisplayMode::Awake);
    w.run(2 * MIN);
    CHECK(w.b.display() == DisplayMode::Night);
    w.run(10 * HOUR);
    CHECK(w.b.display() == DisplayMode::Resting);
    for (auto m : {DisplayMode::Awake, DisplayMode::Resting, DisplayMode::Night})
        CHECK(DisplayPolicy::brightness(m) > 0);
    CHECK(DisplayPolicy::brightness(DisplayMode::Night) < 10);
}

static void v1_wifi_stays_on_when_idle() {
    World w; w.starts_at(2026, 7, 1, 22, 0); w.b.begin(); w.run(1 * HOUR);
    CHECK(w.b.display() == DisplayMode::Night);
    CHECK(w.b.wifi.online());
    int before = w.p.count("/weather?");
    w.run(1 * HOUR);
    CHECK(w.b.display() == DisplayMode::Night);
    CHECK(w.p.count("/weather?") >= before + 5);
}

static void v1_settings_come_from_storage() {
    World w(false); w.b.begin(); w.run(1 * MIN);
    CHECK(w.p.wifi_attempts == 0);
    CHECK(w.b.clock_status() == "WI-FI NOT SET");
    CHECK(w.b.set_setting("wifi", "home"));
    CHECK(w.b.set_setting("timezone", "JST-9"));
    CHECK(w.b.set_setting("city", "Kyoto,JP"));
    CHECK(w.b.set_setting("key", "k1"));
    CHECK(!w.b.set_setting("timezone", "nonsense"));
    CHECK(!w.b.set_setting("colour", "pink"));
    w.run(1 * MIN);
    CHECK(w.hhmm() == "21:02" || w.hhmm() == "21:01");
    CHECK(w.p.urls.at(0).find("q=Kyoto,JP&limit=1&appid=k1") != std::string::npos);
    Brain again(w.p, SCREEN_W, SCREEN_H, 160);  // restart: still there
    again.begin();
    CHECK(again.settings().ssid == "home" && again.settings().timezone == "JST-9");
}

static void v1_weather_key_is_encrypted_in_transit() {
    World w; w.b.begin(); w.run(2 * HOUR);
    CHECK(w.p.urls.size() > 5);
    for (auto &u : w.p.urls) CHECK(u.rfind("https://", 0) == 0);
    CHECK(w.p.urls[0].find("Test%20Ville,US") != std::string::npos);
}

// ---- Other failures the clock must recover from ----

static void wifi_drop_recovers_and_time_keeps_going() {
    World w; w.b.begin(); w.run(1 * MIN);
    w.p.wifi_exists = false;
    w.run(3 * HOUR + 10 * SEC);
    CHECK(w.hhmm() == "11:01");
    CHECK(w.b.clock_status() == "NO WI-FI");
    CHECK(w.b.weather.stale(w.p.ms));
    CHECK(w.b.weather_status() == "2 HR OLD" || w.b.weather_status() == "3 HR OLD");
    w.p.wifi_exists = true;
    w.run(6 * MIN);
    CHECK(w.b.clock_status().empty());
    CHECK(w.b.weather_status().empty());
}

static void clock_chip_gives_the_time_without_wifi() {
    World w; w.p.chip = w.p.real_utc; w.p.wifi_exists = false; w.b.begin(); w.run(1 * SEC);
    CHECK(w.hhmm() == "08:00");
    World dead; dead.p.chip = 946684800; dead.p.wifi_exists = false;  // chip says 2000
    dead.b.begin(); dead.run(1 * SEC);
    CHECK(dead.hhmm() == "unknown");
}

static void weather_errors_are_named() {
    World w; w.p.weather_status = 401; w.b.begin(); w.run(1 * MIN);
    CHECK(w.b.weather_status() == "KEY NOT ACCEPTED");
    w.p.weather_status = 404; w.run(6 * MIN);
    CHECK(w.b.weather_status() == "CITY NOT FOUND");
    w.p.weather_status = 503; w.run(6 * MIN);
    CHECK(w.b.weather_status() == "NO WEATHER YET");
    w.p.weather_status = 200; w.run(6 * MIN);
    CHECK(w.b.weather_status().empty());
}

static void weather_errors_say_what_to_do() {
    World w; w.p.weather_status = 401; w.b.begin(); w.run(1 * MIN);
    CHECK(w.b.weather_help().find("SETTINGS") != std::string::npos);
    w.p.weather_status = 503; w.run(6 * MIN);
    CHECK(w.b.weather_help().find("TRYING AGAIN") != std::string::npos);
    w.p.weather_status = 200; w.run(6 * MIN);
    CHECK(w.b.weather_help().empty());
    World off; off.p.wifi_exists = false; off.b.begin(); off.run(1 * MIN);
    CHECK(off.b.weather_status() == "NO WI-FI" && off.b.weather_help().find("ROUTER") != std::string::npos);
}

static void brightness_glides_and_never_goes_out() {
    World w; w.b.begin(); w.run(10 * SEC);
    CHECK(w.b.brightness() == 80);
    w.b.timer.minutes = 0; w.b.timer.seconds = 5; w.b.timer.start(w.b.now());
    int lowest = 100, was = w.b.brightness(), rise = 0;
    for (int i = 0; i < 600; i++) {
        w.run(10, 10);
        lowest = std::min(lowest, w.b.brightness());
        rise = std::max(rise, w.b.brightness() - was);
        was = w.b.brightness();
    }
    CHECK(w.b.ringing() == Ringing::Timer && w.b.brightness() == 80);  // full again well within a second
    CHECK(lowest > 0 && lowest < 80 && rise < 20);
}

static void bad_replies_are_refused() {
    WeatherNow n; n.temp_f = 55;
    std::vector<ForecastDay> f;
    for (const char *s : {"", "{", "<html>", "{}", "[]", R"({"main":{}})", R"({"main":{"temp":"hot"}})"}) {
        CHECK(!parse_weather(s, n));
        CHECK(!parse_forecast(s, f));
    }
    CHECK(n.temp_f == 55);
    CHECK(parse_weather(R"({"main":{"temp":-4.6},"weather":[{"main":"Snow"}]})", n));
    CHECK(n.temp_f == -5 && n.sky == Sky::Snow);
}

static void a_city_is_looked_up_once_then_asked_for_by_position() {
    World w; w.b.begin(); w.run(2 * HOUR);
    CHECK(w.p.count("/geo/1.0/direct?q=Test%20Ville,US&limit=1&appid=abc") == 1 && w.p.count("q=") == 1);
    CHECK(w.p.count("/weather?lat=12.3457&lon=-98.7000&appid=abc") == w.p.count("/weather?") && w.p.count("/weather?") > 5);
    CHECK(w.p.count("/forecast?lat=12.3457&lon=-98.7000&appid=abc") == w.p.count("/forecast?") && w.p.count("/forecast?") >= 2);
    CHECK(w.b.weather.current().city == "Test Ville");  // not what the weather there calls it

    w.p.urls.clear();
    Brain again(w.p, SCREEN_W, SCREEN_H, 160);  // a restart remembers
    again.begin();
    for (int i = 0; i < 120; i++) { w.p.ms += 500; again.tick(); }
    CHECK(w.p.count("/geo/") == 0 && again.weather.has_now() && again.weather.current().city == "Test Ville");

    w.p.place_reply = R"([{"name":"Oslo","lat":59.9133,"lon":10.739}])";
    again.set_setting("city", "Oslo,NO");
    for (int i = 0; i < 120; i++) { w.p.ms += 500; again.tick(); }
    CHECK(w.p.count("/geo/") == 1 && w.p.count("/weather?lat=59.9133&lon=10.7390") == 1);
    CHECK(again.weather.current().city == "Oslo");
    again.set_setting("key", "new");  // the same city, so no need to look again
    for (int i = 0; i < 120; i++) { w.p.ms += 500; again.tick(); }
    CHECK(w.p.count("/geo/") == 1 && w.p.count("&appid=new") == 2);
}

static void a_failed_lookup_is_named_and_retried() {
    World w; w.p.place_reply = "[]"; w.b.begin(); w.run(1 * MIN);
    CHECK(w.b.weather_status() == "CITY NOT FOUND" && w.p.count("/data/") == 0);
    w.p.place_status = 401; w.run(6 * MIN);
    CHECK(w.b.weather_status() == "KEY NOT ACCEPTED");
    w.p.places_work = false; w.run(6 * MIN);
    CHECK(w.b.weather_status() == "NO WEATHER YET" && !w.p.texts.count("place"));
    w.p.places_work = true; w.p.place_status = 200;
    w.p.place_reply = R"([{"name":"Test Ville","lat":1,"lon":2}])";
    w.run(6 * MIN);
    CHECK(w.b.weather_status().empty() && w.b.weather.has_forecast());
}

static void a_city_changed_mid_lookup_is_not_mixed_up() {
    World w; w.b.begin();
    while (!w.p.count("/geo/")) w.run(10, 10);
    w.b.set_setting("city", "Oslo,NO");  // the reply on its way is for the old one
    w.p.place_reply = R"([{"name":"Oslo","lat":59.9133,"lon":10.739}])";
    w.run(1 * MIN);
    CHECK(w.p.count("/geo/") == 2 && w.p.count("lat=12.") == 0 && w.b.weather.current().city == "Oslo");
    CHECK(w.p.texts["place"] == "59.9133,10.7390|Oslo|Oslo,NO");
}

static void places_are_read_carefully() {
    Place p; p.city = "kept";
    bool missing;
    for (const char *s : {"", "{", "<html>", "{}", R"([{"name":"X"}])", R"([{"lat":"1","lon":"2"}])", R"([{"lat":91,"lon":0}])"}) {
        CHECK(!parse_place(s, "X", p, missing) && !missing);
    }
    CHECK(!parse_place("[]", "X", p, missing) && missing && p.city == "kept");
    auto name = [&](const char *typed, const char *found) {
        parse_place(std::string(R"([{"lat":0,"lon":-0.5,"name":")") + found + "\"}]", typed, p, missing);
        return p.name;
    };
    CHECK(name("chicago,IL,US", "Chicago") == "Chicago");
    CHECK(name("New York,NY,US", "New York County") == "New York");
    CHECK(name("Z\xC3\xBCrich,CH", "Zurich") == "Zurich");
    CHECK(name("Oslo", "") == "Oslo");

    const Place back = Place::load(p.save());
    CHECK(back.city == "Oslo" && back.name == "Oslo" && back.lat == 0 && back.lon == -0.5);
    for (const char *s : {"", "|", "||", "1,2", "1,2|a", "1|a|b", "x,y|a|b", "1,2,3|a|b", "95,0|a|b"}) CHECK(Place::load(s).city.empty());
}

static void a_failed_touch_reading_does_not_let_go() {
    using R = TouchRead;
    TouchFilter f;
    CHECK(!f.down(R::Failed, 0) && !f.down(R::Failed, 500));  // never starts a touch
    CHECK(f.down(R::Down, 1000));
    CHECK(f.down(R::Failed, 1015) && f.down(R::Failed, 1015 + TouchFilter::GAP_MS - 1));
    CHECK(f.down(R::Down, 1140));
    CHECK(f.down(R::Failed, 1155) && f.down(R::Failed, 1200) && f.down(R::Down, 1215));  // each gap is counted alone
    CHECK(f.down(R::Failed, 5000));  // the main loop was busy, but this is the first failure
    CHECK(!f.down(R::Failed, 5000 + TouchFilter::GAP_MS));  // given up on
    CHECK(!f.down(R::Failed, 5200) && f.down(R::Down, 5215));
    CHECK(!f.down(R::Up, 5230));  // really letting go is never delayed
    CHECK(!f.down(R::Failed, 5245));
}

static void forecast_starts_tomorrow_and_rolls_over() {
    World w; w.b.begin(); w.run(1 * MIN);
    int today = day_number(2026, 7, 1);
    auto d = w.b.weather.days_after(today, 4);
    CHECK(d.size() == 4 && d[0].day == today + 1 && d[3].day == today + 4);
    CHECK(d[0].hi_f == 67 && d[0].lo_f == 43 && d[0].sky == Sky::Rain);
    auto next = w.b.weather.days_after(today + 1, 4);
    CHECK(next[0].day == today + 2);
    CHECK(weekday_of(today) == 3);  // 1 July 2026 is a Wednesday
}

static void changing_city_drops_old_weather() {
    World w; w.b.begin(); w.run(1 * MIN);
    CHECK(w.b.weather.has_now());
    w.b.set_setting("city", "Oslo,NO");
    CHECK(!w.b.weather.has_now() && !w.b.weather.has_forecast());
    w.run(1 * MIN);
    CHECK(w.b.weather.has_now() && w.b.weather.has_forecast());
}

// ---- Alarm ----

static int rings(World &w, int64_t ms, int64_t step = 500) {
    int n = 0;
    for (int64_t end = w.p.ms + ms; w.p.ms < end;) {
        w.run(step, step);
        if (w.b.ringing() == Ringing::Alarm) { n++; w.b.dismiss(); }
    }
    return n;
}
static void set_alarm(World &w, int h, int m) {
    w.b.alarm.hour = h; w.b.alarm.minute = m; w.b.alarm.on = true; w.b.alarm_changed();
}

static void alarm_rings_once_a_day() {
    World w; w.starts_at(2026, 7, 1, 6, 0); w.b.begin(); w.run(1 * MIN);
    set_alarm(w, 7, 0);
    CHECK(rings(w, 58 * MIN) == 0);
    CHECK(rings(w, 2 * MIN) == 1);
    CHECK(rings(w, 22 * HOUR) == 0);
    CHECK(rings(w, 3 * DAY) == 3);
    w.b.alarm.on = false; w.b.alarm_changed();
    CHECK(rings(w, 2 * DAY) == 0);
}

static void alarm_wakes_the_screen_and_works_offline() {
    World w; w.starts_at(2026, 7, 1, 23, 0); w.b.begin(); w.run(1 * MIN);
    set_alarm(w, 6, 30);
    w.p.wifi_exists = false;
    w.run(7 * HOUR);
    CHECK(w.b.display() == DisplayMode::Night);
    w.run(30 * MIN);
    CHECK(w.b.ringing() == Ringing::Alarm);
    CHECK(w.b.display() == DisplayMode::Awake);
}

static void alarm_set_for_a_passed_time_waits() {
    World w; w.starts_at(2026, 7, 1, 7, 0); w.b.begin(); w.run(3 * MIN);
    set_alarm(w, 7, 1);
    CHECK(rings(w, 1 * HOUR) == 0);
    set_alarm(w, 9, 0);  // moved later the same day
    CHECK(rings(w, 1 * HOUR) == 1);
    set_alarm(w, 10, 0);
    CHECK(rings(w, 2 * HOUR) == 1);
}

static void alarm_survives_restarts() {
    World w; w.starts_at(2026, 7, 1, 6, 58); w.b.begin(); w.run(30 * SEC);
    set_alarm(w, 7, 0); w.run(5 * SEC);
    w.p.ms += 4 * MIN;  // power was out at 7:00
    Brain two(w.p, SCREEN_W, SCREEN_H, 160); two.begin();
    for (int i = 0; i < 20; i++) { w.p.ms += 500; two.tick(); }
    CHECK(two.ringing() == Ringing::Alarm);  // late is better than never
    two.dismiss();
    Brain three(w.p, SCREEN_W, SCREEN_H, 160); three.begin();
    for (int i = 0; i < 20; i++) { w.p.ms += 500; three.tick(); }
    CHECK(three.ringing() == Ringing::No);   // but not twice
}

static void alarm_handles_midnight_and_clock_changes() {
    World w; w.starts_at(2026, 7, 1, 23, 50); w.b.begin(); w.run(1 * MIN);
    set_alarm(w, 23, 59);
    CHECK(rings(w, 20 * MIN) == 1);
    set_alarm(w, 0, 0);
    CHECK(rings(w, 24 * HOUR) == 1);
    // Clocks go back at 2 AM on 1 Nov 2026, so 1:30 happens twice.
    World back; back.starts_at(2026, 11, 1, 0, 30); back.b.begin(); back.run(1 * MIN);
    set_alarm(back, 1, 30);
    CHECK(rings(back, 5 * HOUR) == 1);
    // Clocks skip 2:30 AM on 8 Mar 2026. It should still ring.
    World skip; skip.starts_at(2026, 3, 8, 1, 0); skip.b.begin(); skip.run(1 * MIN);
    set_alarm(skip, 2, 30);
    CHECK(rings(skip, 5 * HOUR) == 1);
}

static void alarm_works_fast_forwarded() {
    World w; w.starts_at(2026, 7, 1, 6, 0); w.b.begin(); w.run(1 * MIN);
    set_alarm(w, 7, 0);
    CHECK(rings(w, 7 * DAY, 20 * SEC) == 7);
}

static void alarm_recovers_from_a_clock_that_was_ahead() {
    Alarm a; a.on = true; a.hour = 12; a.minute = 0; a.last_rung_day = 999999;
    timezone_apply("UTC0");
    CHECK(a.check(1782907200));
}

static void alarm_follows_a_corrected_time_zone() {
    // The zone was set an hour ahead by mistake, so 7:00 rang early. Once that is
    // put right, 7:00 is still to come and must ring. A missed alarm is worse than an extra one.
    World w; w.starts_at(2026, 7, 1, 6, 58); w.b.begin(); w.run(30 * SEC);
    set_alarm(w, 7, 0);
    CHECK(rings(w, 10 * MIN) == 1);
    w.b.set_setting("timezone", "CST6CDT,M3.2.0,M11.1.0");
    CHECK(rings(w, 3 * HOUR) == 1);
}

static void alarm_choices_survive_a_power_cut() {
    World w; w.starts_at(2026, 7, 1, 6, 0); w.b.begin(); w.run(1 * SEC);
    w.b.alarm.hour = 6; w.b.alarm.minute = 30; w.b.alarm_changed(); w.run(500);  // half a second after the wheel stops
    w.b.alarm.on = true; w.b.alarm_switched();                                  // and no wait at all for on and off
    CHECK(w.p.ints["alarm_hour"] == 6 && w.p.ints["alarm_min"] == 30 && w.p.ints["alarm_on"] == 1);
}

static void an_old_forecast_says_so() {
    World w; w.b.begin(); w.run(1 * MIN);
    CHECK(w.b.weather.has_forecast() && w.b.forecast_status().empty());
    w.p.wifi_exists = false;
    w.run(2 * HOUR); CHECK(w.b.forecast_status().empty());
    w.run(2 * HOUR); CHECK(w.b.forecast_status() == "4 HR OLD");
    w.p.wifi_exists = true;
    w.run(10 * MIN); CHECK(w.b.forecast_status().empty());
}

// ---- Timer, stopwatch, game, saving ----

static void timer_and_alarm_can_ring_together() {
    World w; w.starts_at(2026, 7, 1, 6, 59); w.b.begin(); w.run(10 * SEC);
    set_alarm(w, 7, 0);
    w.b.timer.minutes = 0; w.b.timer.seconds = 50; w.b.timer.start(w.p.ms);
    w.run(1 * MIN);
    CHECK(w.b.ringing() == Ringing::Alarm);
    w.b.dismiss();
    CHECK(w.b.ringing() == Ringing::Timer);
    w.b.dismiss();
    CHECK(w.b.ringing() == Ringing::No);
}

static void timer_and_stopwatch_count() {
    Countdown t; t.minutes = 1; t.seconds = 0;
    CHECK(t.start(1000) && t.left(1000) == MIN && t.left(31000) == 30 * SEC);
    CHECK(!t.check(60999)); CHECK(t.check(61000)); CHECK(!t.check(61001));
    t.minutes = 0; CHECK(!t.start(0));
    Stopwatch s; s.toggle(100); CHECK(s.elapsed(600) == 500);
    s.toggle(600); CHECK(s.elapsed(9999) == 500);
    s.toggle(10000); CHECK(s.elapsed(10100) == 600);
    s.reset(); CHECK(s.elapsed(20000) == 0 && !s.running());
}

static void runs_past_the_49_day_rollover() {
    World w; w.p.ms = 4294967296LL - 30 * SEC; w.b.begin(); w.run(1 * MIN);
    w.b.timer.seconds = 20; w.b.timer.start(w.p.ms);
    w.run(25 * SEC);
    CHECK(w.b.ringing() == Ringing::Timer);
    CHECK(w.b.weather.has_now());
}

static void game_scores_and_ends() {
    StarCatch g(SCREEN_W, SCREEN_H, 160); g.high = 3; g.start();
    int guard = 0;
    while (g.score < 25 && g.state == StarCatch::State::Playing && guard++ < 20000) {
        int low = g.stars[0].y > g.stars[1].y ? 0 : 1;
        g.move_to(g.stars[low].x + StarCatch::STAR / 2);
        g.step();
    }
    CHECK(g.score >= 25 && g.speed == 6);
    while (g.state == StarCatch::State::Playing && guard++ < 40000) {
        g.move_to(g.stars[0].y > g.stars[1].y ? (g.stars[0].x > SCREEN_W / 2 ? 0 : SCREEN_W)
                                              : (g.stars[1].x > SCREEN_W / 2 ? 0 : SCREEN_W));
        g.step();
    }
    CHECK(g.state == StarCatch::State::Over && g.new_high && g.high == g.last);
    g.start(); g.move_to(-500); CHECK(g.player_x == 0);
    g.move_to(9999); CHECK(g.player_x == SCREEN_W - StarCatch::PLAYER);
}

static void choices_are_saved_once_things_settle() {
    World w; w.b.begin(); w.run(1 * SEC);
    set_alarm(w, 5, 45);
    CHECK(!w.p.ints.count("alarm_hour"));  // not on every tap, to spare the flash
    w.run(2 * SEC);
    CHECK(w.p.ints["alarm_hour"] == 5 && w.p.ints["alarm_min"] == 45 && w.p.ints["alarm_on"] == 1);
}

static void ringing_gives_up_in_the_end() {
    World w; w.b.begin();
    w.b.timer.minutes = 0; w.b.timer.seconds = 5; w.b.timer.start(w.b.now());
    w.run(29 * MIN); CHECK(w.b.ringing() == Ringing::Timer);
    w.run(2 * MIN); CHECK(w.b.ringing() == Ringing::No);
}

static void new_time_zone_regroups_the_forecast() {
    World w; w.b.begin(); w.run(1 * MIN);
    const int before = w.p.count("/forecast?");
    w.b.set_setting("timezone", "JST-9"); w.run(10 * SEC);
    CHECK(w.p.count("/forecast?") == before + 1 && w.b.weather.has_forecast());
}

// Give part of a name to run only those: clock_tests match
int main(int argc, char **argv) {
    std::vector<Test> all = {
        T(v1_weather_keeps_updating), T(v1_failed_forecast_is_retried),
        T(v1_never_shows_a_made_up_time), T(v1_failed_time_sync_is_retried),
        T(v1_startup_never_waits), T(v1_idle_screen_is_never_black),
        T(v1_wifi_stays_on_when_idle), T(v1_settings_come_from_storage),
        T(v1_weather_key_is_encrypted_in_transit),
        T(wifi_drop_recovers_and_time_keeps_going), T(clock_chip_gives_the_time_without_wifi),
        T(weather_errors_are_named), T(weather_errors_say_what_to_do), T(brightness_glides_and_never_goes_out), T(bad_replies_are_refused),
        T(forecast_starts_tomorrow_and_rolls_over), T(changing_city_drops_old_weather),
        T(a_city_is_looked_up_once_then_asked_for_by_position), T(a_failed_lookup_is_named_and_retried),
        T(a_city_changed_mid_lookup_is_not_mixed_up), T(places_are_read_carefully), T(a_failed_touch_reading_does_not_let_go),
        T(alarm_rings_once_a_day), T(alarm_wakes_the_screen_and_works_offline),
        T(alarm_set_for_a_passed_time_waits), T(alarm_survives_restarts),
        T(alarm_handles_midnight_and_clock_changes), T(alarm_works_fast_forwarded),
        T(alarm_follows_a_corrected_time_zone), T(alarm_choices_survive_a_power_cut), T(an_old_forecast_says_so),
        T(alarm_recovers_from_a_clock_that_was_ahead), T(timer_and_alarm_can_ring_together),
        T(timer_and_stopwatch_count), T(runs_past_the_49_day_rollover),
        T(game_scores_and_ends), T(choices_are_saved_once_things_settle),
        T(ringing_gives_up_in_the_end), T(new_time_zone_regroups_the_forecast),
    };
    for (const Test &t : link_tests()) all.push_back(t);
    for (const Test &t : setup_tests()) all.push_back(t);
    for (const Test &t : play_tests()) all.push_back(t);
    for (const Test &t : voice_tests()) all.push_back(t);
    int passed = 0, total = 0;
    for (auto &t : all) {
        if (argc > 1 && !strstr(t.first, argv[1])) continue;
        int before = failures;
        t.second();
        total++;
        passed += failures == before;
        printf("%s %s\n", failures == before ? "ok    " : "FAILED", t.first);
    }
    printf("%d of %d tests passed\n", passed, total);
    return failures ? 1 : 0;
}
