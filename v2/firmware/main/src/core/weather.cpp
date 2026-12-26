#include "weather.h"
#include <ArduinoJson.h>
#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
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

static std::string position(const Place &p, const char *format) {
    char out[40];
    snprintf(out, sizeof out, format, p.lat, p.lon);
    return out;
}

static bool on_earth(double lat, double lon) { return std::fabs(lat) <= 90 && std::fabs(lon) <= 180; }

std::string Place::save() const { return position(*this, "%.4f,%.4f") + "|" + name + "|" + city; }

Place Place::load(const std::string &saved) {
    const size_t a = saved.find('|'), b = a == std::string::npos ? a : saved.find('|', a + 1);
    Place p;
    int used = 0;
    if (b == std::string::npos || sscanf(saved.c_str(), "%lf,%lf%n", &p.lat, &p.lon, &used) != 2 ||
        used != (int)a || !on_earth(p.lat, p.lon)) return {};
    p.name = saved.substr(a + 1, b - a - 1);
    p.city = saved.substr(b + 1);
    return p;
}

std::string weather_url(Fetch kind, const Settings &s, const Place &place) {
    const std::string site = "https://api.openweathermap.org/", key = "&appid=" + url_encode(s.weather_key);
    if (kind == Fetch::Place) return site + "geo/1.0/direct?q=" + url_encode(s.city) + "&limit=1" + key;
    return site + "data/2.5/" + (kind == Fetch::Weather ? "weather" : "forecast") +
           position(place, "?lat=%.4f&lon=%.4f") + key + "&units=imperial";
}

// The service's spelling, unless it is another name altogether, such as "New
// York County" for New York. The screen's letters are plain, so an accented
// name also takes the service's.
static std::string name_to_show(const std::string &typed, const std::string &found) {
    const bool plain = std::all_of(typed.begin(), typed.end(), [](unsigned char c) { return c < 128; });
    const bool same = typed.size() == found.size() && std::equal(typed.begin(), typed.end(), found.begin(),
        [](unsigned char a, unsigned char b) { return tolower(a) == tolower(b); });
    return !found.empty() && (same || !plain) ? found : typed;
}

bool parse_place(const std::string &json, const std::string &city, Place &out, bool &missing) {
    missing = false;
    JsonDocument filter;  // each reply has the name in dozens of languages
    for (const char *want : {"name", "lat", "lon"}) filter[0][want] = true;
    JsonDocument doc;
    if (deserializeJson(doc, json, DeserializationOption::Filter(filter)) || !doc.is<JsonArray>()) return false;
    missing = doc.size() == 0;
    const JsonObject o = doc[0];
    if (!o["lat"].is<double>() || !o["lon"].is<double>()) return false;
    Place p;
    p.lat = o["lat"];
    p.lon = o["lon"];
    if (!on_earth(p.lat, p.lon)) return false;
    p.name = name_to_show(city.substr(0, city.find(',')), o["name"] | "");
    p.city = city;
    out = p;
    return true;
}

bool parse_weather(const std::string &json, WeatherNow &out) {
    JsonDocument doc;
    if (deserializeJson(doc, json)) return false;
    if (!doc["main"]["temp"].is<float>()) return false;
    WeatherNow w;
    w.temp_f = (int)lroundf(doc["main"]["temp"].as<float>());
    w.sky    = sky_from(doc["weather"][0]["main"] | "", doc["wind"]["speed"] | 0.0f);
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
    for (Feed *f : {&current_, &forecast_, &where_}) {
        f->retry.now();
        f->discard = f->busy;
        f->ok_at = -1;
        f->error = WeatherError::None;
    }
    days_.clear();
    version_++;
}

WeatherError Weather::accept(Fetch kind, Platform &p, const Settings &s, const HttpReply &reply) {
    if (reply.status == 401) return WeatherError::BadKey;
    if (reply.status == 404) return WeatherError::NoSuchCity;
    if (reply.status != 200) return WeatherError::NoReply;
    if (kind == Fetch::Place) {
        bool missing;
        if (!parse_place(reply.body, s.city, place_, missing)) return missing ? WeatherError::NoSuchCity : WeatherError::BadReply;
        p.saveText("place", place_.save());
        return WeatherError::None;
    }
    bool ok = kind == Fetch::Weather ? parse_weather(reply.body, now_)
                                     : parse_forecast(reply.body, days_);
    if (ok && kind == Fetch::Weather) now_.city = place_.name;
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
        f.error = result == Poll::Ok ? accept(kind, p, s, reply) : WeatherError::NoReply;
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
    if (p.fetchStart(kind, weather_url(kind, s, place_))) {
        f.busy = true;
        f.started = now;
    } else {
        f.retry.failed(now);
    }
}

void Weather::tick(Platform &p, const Settings &s, bool online, int64_t now) {
    bool ready = online && !s.city.empty() && !s.weather_key.empty();
    if (!loaded_) {
        loaded_ = true;
        place_ = Place::load(p.loadText("place", ""));
    }
    // One secure connection at a time, because each needs a lot of memory.
    run(Fetch::Place, where_, 0, ready && place_.city != s.city && !current_.busy && !forecast_.busy, p, s, now);
    const bool found = ready && place_.city == s.city && !where_.busy;
    run(Fetch::Weather, current_, REFRESH_MS, found && !forecast_.busy, p, s, now);
    run(Fetch::Forecast, forecast_, FORECAST_REFRESH_MS, found && !current_.busy, p, s, now);
}

std::vector<ForecastDay> Weather::days_after(int today, size_t most) const {
    std::vector<ForecastDay> out;
    for (const ForecastDay &d : days_)
        if (d.day > today && out.size() < most) out.push_back(d);
    return out;
}
