#include "brain.h"
#include <algorithm>
#include <cstdlib>

void Brain::begin() {
    settings_.load(p_);
    timezone_apply(settings_.timezone);
    alarm.hour          = std::clamp((int)p_.loadInt("alarm_hour", 7), 0, 23);
    alarm.minute        = std::clamp((int)p_.loadInt("alarm_min", 0), 0, 59);
    alarm.on            = p_.loadInt("alarm_on", 0) != 0;
    alarm.last_rung_day = p_.loadInt("alarm_rung", 0);
    timer.minutes       = std::clamp((int)p_.loadInt("timer_min", 0), 0, 99);
    timer.seconds       = std::clamp((int)p_.loadInt("timer_sec", 5), 0, 59);
    timer_end_          = p_.loadInt("timer_end", 0);
    game.high           = std::max(0, (int)p_.loadInt("game_high", 0));
    game.last           = std::max(0, (int)p_.loadInt("game_last", 0));
    clock.begin(p_);
    if (TWO_CLOCKS) {
        pal.link.begin(p_);
        pal.match.begin(p_);
    }
    solo.begin(p_);
    touched();
    if (settings_.ssid.empty()) open_setup();  // first start
}

void Brain::save() {
    p_.saveInt("alarm_hour", alarm.hour);
    p_.saveInt("alarm_min", alarm.minute);
    p_.saveInt("alarm_on", alarm.on);
    p_.saveInt("alarm_rung", alarm.last_rung_day);
    p_.saveInt("timer_min", timer.minutes);
    p_.saveInt("timer_sec", timer.seconds);
    p_.saveInt("game_high", game.high);
    p_.saveInt("game_last", game.last);
    save_at_ = -1;
}

void Brain::tick() {
    const int64_t now = p_.nowMs();
    setup.tick(p_, *this, now);
    if (setup.in_use(now)) last_touch_ = now;
    wifi.tick(p_, settings_, now);
    clock.tick(p_, wifi.online(), now);
    weather.tick(p_, settings_, wifi.online(), now);

    if (clock.known() && alarm.check(clock.utc(now))) {
        alarm_ringing_ = true;
        save();  // at once, so a power cut can't make it ring twice
    }
    if (timer.check(now)) timer_ringing_ = true;
    keep_timer();
    if (ringing() == Ringing::No) {
        ring_started_ = -1;
    } else {
        last_touch_ = now;
        if (ring_started_ < 0) ring_started_ = now;
        if (now - ring_started_ >= RING_LIMIT_MS) alarm_ringing_ = timer_ringing_ = false;
    }

    struct tm t;
    const int hour = clock.local(now, t) ? t.tm_hour : -1;
    night_ = DisplayPolicy::night(hour);
    quiet_ = hour < 0 || night_;
    if (solo.tick(p_, now) && solo.board.over() && solo.my_score() > solo.kirby_score()) mood.cheer(now);

    const bool playing = game.state == StarCatch::State::Playing;
    if (TWO_CLOCKS) pal.tick(p_, settings_.relay, weather, {now, utc(), wifi.online(), quiet_, ringing() != Ringing::No || playing || setup.is_open(), now - last_touch_});
    if (seen_chimes_ != pal.chimes()) {
        seen_chimes_ = pal.chimes();
        last_news_ = now;  // light up for it
        mood.cheer(now);
    }
    const Sky sky = weather.current().sky;
    mood.tick(now, hour, weather.has_now() && !weather.stale(now) ? &sky : nullptr);
    display_ = DisplayPolicy::choose(now - std::max(last_touch_, last_news_), ringing() != Ringing::No, hour);

    glide(now);

    if (save_at_ >= 0 && now >= save_at_) save();
}

// Changes only the backlight, so it costs no drawing.
void Brain::glide(int64_t now) {
    const float want = (float)DisplayPolicy::brightness(display_, night_ && ringing() == Ringing::No, mood.now() == Feeling::Lonely);
    if (level_ < 0) level_ = want;  // just switched on
    if (was_ringing_ != ringing()) {
        was_ringing_ = ringing();
        level_ = std::min(level_, (float)DisplayPolicy::DIP);
    }
    const float most = 100.0f * (float)(now - glided_at_) / DisplayPolicy::GLIDE_MS;
    glided_at_ = now;
    level_ = std::clamp(want, level_ - most, level_ + most);
}

void Brain::dismiss() {
    if (alarm_ringing_) alarm_ringing_ = false;
    else timer_ringing_ = false;
    touched();
}

void Brain::alarm_changed() {
    alarm.changed(clock.known() ? clock.utc(p_.nowMs()) : 0);
    save_at_ = p_.nowMs() + 300;  // sooner than the rest: a power cut mustn't lose an alarm
}

void Brain::alarm_switched() {
    alarm_changed();
    save();
}

bool Brain::set_setting(const std::string &name, const std::string &value) {
    Settings next = settings_;
    if (!next.set(name, value)) return false;
    apply(next);
    if (setup.is_open() && (name == "wifi" || name == "password")) wifi.try_once();  // typed over USB instead
    return true;
}

void Brain::apply(const Settings &next) {
    const Settings old = settings_;
    settings_ = next;
    settings_.save(p_);
    if (next.ssid != old.ssid || next.password != old.password) wifi.restart();
    if (next.timezone != old.timezone) {
        timezone_apply(settings_.timezone);
        alarm_changed();
        weather.restart();  // the forecast is grouped by local day
    }
    if (next.city != old.city || next.weather_key != old.weather_key) weather.restart();
    if (TWO_CLOCKS && next.relay != old.relay) pal.link.restart(p_);
}

std::string Brain::pair_new() {
    if (!TWO_CLOCKS) return "";
    const std::string code = Pairing::make_code(p_);
    return pal.pair(p_, code, true) ? code : "";
}

// The timer survives a restart, as long as the time was known when it started
// and is known again now. Without this, a crash would silently lose it.
void Brain::keep_timer() {
    const int64_t now = p_.nowMs();
    if (!clock.known()) return;
    const int64_t utc = clock.utc(now);
    if (!timer_restored_) {
        timer_restored_ = true;
        const int64_t left = timer_end_ - utc;
        if (timer_end_ && !timer.running()) {
            if (left > 0 && left <= 100 * 60) timer.resume(now, left * 1000);
            else if (left <= 0 && left > -Alarm::LATE_SECONDS) timer_ringing_ = true;  // it ran out while off
        }
    }
    const int32_t end = timer.running() ? (int32_t)(utc + (timer.left(now) + 500) / 1000) : 0;
    if (!end == !timer_end_ && std::abs(end - timer_end_) <= 2) return;
    p_.saveInt("timer_end", timer_end_ = end);
}

std::string Brain::clock_status() {
    switch (wifi.state()) {
        case WifiLink::State::NotSet: return "WI-FI NOT SET";
        case WifiLink::State::Online: return clock.known() ? "" : "SETTING TIME";
        default: return clock.known() ? "NO WI-FI" : "FINDING WI-FI";
    }
}

static std::string how_old(int64_t ms) {
    const int64_t minutes = ms / 60000;
    return minutes < 120 ? std::to_string(minutes) + " MIN OLD" : std::to_string(minutes / 60) + " HR OLD";
}

std::string Brain::forecast_status() {
    const int64_t now = p_.nowMs();
    return weather.forecast_stale(now) ? how_old(weather.forecast_age_ms(now)) : "";
}

std::string Brain::weather_status() {
    const int64_t now = p_.nowMs();
    if (weather.has_now()) {
        if (!weather.stale(now)) return "";
        return how_old(weather.age_ms(now));
    }
    if (wifi.state() == WifiLink::State::NotSet) return "WI-FI NOT SET";
    if (settings_.city.empty()) return "CITY NOT SET";
    if (settings_.weather_key.empty()) return "NO WEATHER KEY";
    switch (weather.error()) {
        case WeatherError::BadKey:     return "KEY NOT ACCEPTED";
        case WeatherError::NoSuchCity: return "CITY NOT FOUND";
        case WeatherError::NoReply:
        case WeatherError::BadReply:
            if (wifi.online()) return "NO WEATHER YET";
            break;
        case WeatherError::None: break;
    }
    return wifi.online() ? "GETTING WEATHER" : "NO WI-FI";
}

std::string Brain::weather_help() {
    if (weather.has_now()) return "";
    if (wifi.state() == WifiLink::State::NotSet || settings_.city.empty() || settings_.weather_key.empty()) return "ADD IT IN SETTINGS";
    switch (weather.error()) {
        case WeatherError::BadKey: case WeatherError::NoSuchCity: return "CHANGE IT IN SETTINGS";
        case WeatherError::NoReply: case WeatherError::BadReply:
            if (wifi.online()) return "THE SERVICE ISN'T ANSWERING.\nTRYING AGAIN SOON.";
            break;
        case WeatherError::None: break;
    }
    return wifi.online() ? "" : "TRYING AGAIN BY ITSELF.\nIS THE ROUTER ON?";
}

bool Brain::play_match(int spot) {
    if (!pal.link.pairing().ready() || !pal.match.play(p_, spot)) return false;
    if (pal.match.board.over() && pal.match.my_score() > pal.match.their_score()) mood.cheer(now());
    return true;
}

bool Brain::play_solo(int spot) {
    if (!solo.play(p_, spot)) return false;
    if (solo.board.over() && solo.my_score() > solo.kirby_score()) mood.cheer(now());
    return true;
}
