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

// The numbers are from openweathermap.org/weather-conditions.
static Coming coming_from(JsonObject e) {
    const int id = e["weather"][0]["id"] | 0;
    const float wind = e["wind"]["speed"] | 0.0f, gust = e["wind"]["gust"] | 0.0f;
    if (id / 100 == 2 || id == 781) return Coming::Storm;
    if (id == 511) return Coming::Ice;  // freezing rain
    if (id >= 611 && id <= 616) return Coming::Sleet;
    if (id / 100 == 6) return Coming::Snow;
    if (id / 100 == 3 || id / 100 == 5) return Coming::Rain;
    if (!id) {
        const char *word = e["weather"][0]["main"] | "";
        if (!strcmp(word, "Thunderstorm")) return Coming::Storm;
        if (!strcmp(word, "Snow")) return Coming::Snow;
        if (!strcmp(word, "Rain") || !strcmp(word, "Drizzle")) return Coming::Rain;
    }
    if (id == 741 || (id == 701 && (e["visibility"] | 10000) < 2000)) return Coming::Fog;
    if (id == 711 || id == 762) return Coming::Smoke;
    if (id == 731 || id == 751 || id == 761) return Coming::Dust;
    return id == 771 || wind > 20.0f || gust >= 35.0f ? Coming::Wind : Coming::Dry;
}

static ForecastStep step_from(JsonObject e) {
    ForecastStep s;
    s.by = e["dt"] | (int64_t)0;
    s.kind = coming_from(e);
    const float rain = e["rain"]["3h"] | 0.0f, snow = e["snow"]["3h"] | 0.0f;
    s.temp_f = (int)lroundf(e["main"]["temp"] | (e["main"]["temp_max"] | 0.0f));
    s.wind_mph = (int)lroundf(std::max(e["wind"]["speed"] | 0.0f, e["wind"]["gust"] | 0.0f));
    s.cloudy = (e["clouds"]["all"] | 0) > 50;
    s.day = strcmp(e["sys"]["pod"] | "d", "n") != 0;
    if (e["pop"].is<float>()) s.pop = std::clamp((int)lroundf(e["pop"].as<float>() * 100), 0, 100);
    if (rain + snow > 0) s.tenths_mm = (int)std::min(lroundf((rain + snow) * 10), 9999L);
    // It can give an amount, or a high chance, without calling the sky rainy.
    if (!falls(s.kind) && (rain + snow > 0 || s.pop >= ForecastStep::LIKELY)) {
        s.kind = snow > rain || (rain + snow <= 0 && s.temp_f <= 32) ? Coming::Snow : Coming::Rain;
        if (rain + snow <= 0) s.likely = false;
    }
    if (falls(s.kind) && s.pop >= 0) {
        if (s.pop < ForecastStep::LIKELY) s.likely = false;
        if (s.pop < ForecastStep::MAYBE) { s.kind = Coming::Dry; s.likely = true; s.cloudy = true; s.tenths_mm = -1; }
    }
    return s;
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
    w.kind   = coming_from(doc.as<JsonObject>());
    w.city   = doc["name"] | "";
    out = w;
    return true;
}

bool parse_forecast(const std::string &json, std::vector<ForecastDay> &out, std::vector<ForecastStep> *steps) {
    static constexpr size_t STEPS = 10;
    JsonDocument filter;
    filter["list"][0]["dt"] = true;
    filter["list"][0]["main"]["temp_max"] = true;
    filter["list"][0]["main"]["temp_min"] = true;
    filter["list"][0]["weather"][0]["main"] = true;
    filter["list"][0]["wind"]["speed"] = true;
    if (steps) {
        JsonObject f = filter["list"][0].as<JsonObject>();
        f["main"]["temp"] = f["weather"][0]["id"] = f["wind"]["gust"] = f["clouds"]["all"] = true;
        f["pop"] = f["visibility"] = f["rain"]["3h"] = f["snow"]["3h"] = f["sys"]["pod"] = true;
    }
    JsonDocument doc;
    if (deserializeJson(doc, json, DeserializationOption::Filter(filter))) return false;

    struct Tally { float hi = -999, lo = 999; int votes[5] = {}; };
    std::vector<ForecastDay> days;
    std::vector<Tally> tallies;
    std::vector<ForecastStep> found;
    for (JsonObject e : doc["list"].as<JsonArray>()) {
        time_t dt = (time_t)(e["dt"] | (int64_t)0);
        if (dt <= 0 || !e["main"]["temp_max"].is<float>() || !e["main"]["temp_min"].is<float>())
            continue;
        if (steps && found.size() < STEPS && (found.empty() || dt > found.back().by)) found.push_back(step_from(e));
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
    if (steps) *steps = found;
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
    steps_.clear();
    version_++;
}

WeatherError Weather::accept(Fetch kind, const HttpReply &reply) {
    if (reply.status == 401) return WeatherError::BadKey;
    if (reply.status == 404) return WeatherError::NoSuchCity;
    if (reply.status != 200) return WeatherError::NoReply;
    bool ok = kind == Fetch::Weather ? parse_weather(reply.body, now_)
                                     : parse_forecast(reply.body, days_, &steps_);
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
