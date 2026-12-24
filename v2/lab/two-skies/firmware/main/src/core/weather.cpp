#include "weather.h"
#include <ArduinoJson.h>
#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstring>
#include "dates.h"

static Sky sky_from(const char *word, float wind_mph) {
    if (!strcmp(word, "Clear")) return Sky::Clear;
    if (!strcmp(word, "Rain") || !strcmp(word, "Drizzle") || !strcmp(word, "Thunderstorm"))
        return Sky::Rain;
    if (!strcmp(word, "Snow")) return Sky::Snow;
    return wind_mph > 20.0f ? Sky::Wind : Sky::Cloud;
}

static std::string url_encode(const std::string &s) {
    static const char hex[] = "0123456789ABCDEF";
    std::string out;
    for (unsigned char c : s) {
        if (isalnum(c) || strchr("-_.~,", c)) out += (char)c;
        else { out += '%'; out += hex[c >> 4]; out += hex[c & 15]; }
    }
    return out;
}

std::string weather_url(Fetch kind, const Settings &s) {
    return std::string("https://api.openweathermap.org/data/2.5/") +
           (kind == Fetch::Weather ? "weather" : "forecast") +
           "?q=" + url_encode(s.city) + "&appid=" + url_encode(s.weather_key) +
           "&units=imperial";
}

bool parse_weather(const std::string &json, WeatherNow &out) {
    JsonDocument doc;
    if (deserializeJson(doc, json)) return false;
    if (!doc["main"]["temp"].is<float>()) return false;
    WeatherNow w;
    w.temp_f = (int)lroundf(doc["main"]["temp"].as<float>());
    w.sky    = sky_from(doc["weather"][0]["main"] | "", doc["wind"]["speed"] | 0.0f);
    w.city   = doc["name"] | "";
    if (doc["coord"]["lat"].is<float>() && doc["coord"]["lon"].is<float>()) {
        w.lat = doc["coord"]["lat"];
        w.lon = doc["coord"]["lon"];
        w.has_place = std::fabs(w.lat) <= 90 && std::fabs(w.lon) <= 180;
    }
    out = w;
    return true;
}

bool parse_forecast(const std::string &json, std::vector<ForecastDay> &out) {
    JsonDocument filter;
    filter["list"][0]["dt"] = true;
    filter["list"][0]["main"]["temp_max"] = true;
    filter["list"][0]["main"]["temp_min"] = true;
    filter["list"][0]["weather"][0]["main"] = true;
    filter["list"][0]["wind"]["speed"] = true;
    JsonDocument doc;
    if (deserializeJson(doc, json, DeserializationOption::Filter(filter))) return false;

    struct Tally { float hi = -999, lo = 999; int votes[5] = {}; };
    std::vector<ForecastDay> days;
    std::vector<Tally> tallies;
    for (JsonObject e : doc["list"].as<JsonArray>()) {
        time_t dt = (time_t)(e["dt"] | (int64_t)0);
        if (dt <= 0 || !e["main"]["temp_max"].is<float>() || !e["main"]["temp_min"].is<float>())
            continue;
        struct tm t;
        localtime_r(&dt, &t);
        int day = day_number(t);
        if (days.empty() || days.back().day != day) {
            days.push_back({});
            days.back().day = day;
            tallies.push_back({});
        }
        Tally &n = tallies.back();
        n.hi = std::max(n.hi, e["main"]["temp_max"].as<float>());
        n.lo = std::min(n.lo, e["main"]["temp_min"].as<float>());
        n.votes[(int)sky_from(e["weather"][0]["main"] | "", e["wind"]["speed"] | 0.0f)]++;
    }
    if (days.empty()) return false;
    for (size_t i = 0; i < days.size(); i++) {
        days[i].hi_f = (int)lroundf(tallies[i].hi);
        days[i].lo_f = (int)lroundf(tallies[i].lo);
        days[i].sky = (Sky)(std::max_element(tallies[i].votes, tallies[i].votes + 5) - tallies[i].votes);
    }
    out = days;
    return true;
}

void Weather::restart() {
    for (Feed *f : {&current_, &forecast_}) {
        f->retry.now();
        f->discard = f->busy;
        f->ok_at = -1;
        f->error = WeatherError::None;
    }
    days_.clear();
    version_++;
}

WeatherError Weather::accept(Fetch kind, const HttpReply &reply) {
    if (reply.status == 401) return WeatherError::BadKey;
    if (reply.status == 404) return WeatherError::NoSuchCity;
    if (reply.status != 200) return WeatherError::NoReply;
    bool ok = kind == Fetch::Weather ? parse_weather(reply.body, now_)
                                     : parse_forecast(reply.body, days_);
    return ok ? WeatherError::None : WeatherError::BadReply;
}

void Weather::run(Fetch kind, Feed &f, int64_t refresh, bool may_start,
                  Platform &p, const Settings &s, int64_t now) {
    if (f.busy) {
        HttpReply reply;
        Poll result = p.fetchPoll(kind, reply);
        if (result == Poll::Pending && now - f.started < TIMEOUT_MS) return;
        f.busy = false;
        if (f.discard) {
            f.discard = false;
            return;
        }
        f.error = result == Poll::Ok ? accept(kind, reply) : WeatherError::NoReply;
        if (f.error == WeatherError::None) {
            f.ok_at = now;
            f.retry.succeeded(now, refresh);
        } else {
            f.retry.failed(now);
        }
        version_++;
        return;
    }
    if (!may_start || !f.retry.due(now)) return;
    if (p.fetchStart(kind, weather_url(kind, s))) {
        f.busy = true;
        f.started = now;
    } else {
        f.retry.failed(now);
    }
}

void Weather::tick(Platform &p, const Settings &s, bool online, int64_t now) {
    bool ready = online && !s.city.empty() && !s.weather_key.empty();
    // One secure connection at a time, because each needs a lot of memory.
    run(Fetch::Weather, current_, REFRESH_MS, ready && !forecast_.busy, p, s, now);
    run(Fetch::Forecast, forecast_, FORECAST_REFRESH_MS, ready && !current_.busy, p, s, now);
}

std::vector<ForecastDay> Weather::days_after(int today, size_t most) const {
    std::vector<ForecastDay> out;
    for (const ForecastDay &d : days_)
        if (d.day > today && out.size() < most) out.push_back(d);
    return out;
}
