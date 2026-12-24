#include "weather_way.h"
#include <algorithm>
#include <cstdio>
#include <ctime>
#include "brain.h"
#include "dates.h"

static constexpr int64_t DAY_S = 24 * 3600, SOON_S = 45 * 60;

// ---- What is known ----

Ahead look_ahead(const std::vector<ForecastStep> &steps, int64_t age_ms, int64_t now, const WeatherNow *outside) {
    Ahead a;
    a.now = a.known_until = now;
    a.age_ms = age_ms;
    if (outside && falls(outside->kind)) a.falling = outside->kind;
    if (!now) return a;
    for (const ForecastStep &s : steps) {
        if (s.by <= now) continue;
        if (s.from() > a.known_until) break;  // a hole: nothing after it can be trusted to be next
        a.steps.push_back(s);
        a.known_until = s.by;
    }
    if (a.steps.empty() || age_ms < 0 || age_ms > Ahead::GONE_MS) {
        a.steps.clear();
        a.known_until = now;
        return a;
    }
    a.trust = age_ms > Ahead::OLD_MS ? Ahead::Trust::Old : Ahead::Trust::Good;
    if (a.falling != Coming::Dry) {
        // It is falling, whatever the forecast said about these three hours.
        a.stops = a.steps[0].by;
        size_t i = 1;
        if (falls(a.steps[0].kind)) while (i < a.steps.size() && falls(a.steps[i].kind) && a.steps[i].likely) a.stops = a.steps[i++].by;
        a.stops_known = i < a.steps.size();
    }
    return a;
}

static Front front_at(const std::vector<ForecastStep> &steps, size_t i) {
    const ForecastStep &s = steps[i];
    Front f;
    f.kind = s.kind;
    f.likely = s.likely;
    f.from = s.from();
    f.by = s.by;
    f.pop = s.pop;
    f.tenths_mm = s.tenths_mm;
    f.wind_mph = s.wind_mph;
    while (i < steps.size() && (falls(f.kind) ? falls(steps[i].kind) : steps[i].kind == f.kind)) f.until = steps[i++].by;
    f.ends = i < steps.size();
    return f;
}

Front Ahead::after(int64_t utc, bool only_falling) const {
    for (size_t i = 0; i < steps.size(); i++) {
        if (steps[i].from() >= now + DAY_S) break;
        if (steps[i].from() >= utc && (only_falling ? falls(steps[i].kind) : steps[i].kind != Coming::Dry)) return front_at(steps, i);
    }
    return {};
}

Front Ahead::next() const {
    if (falling != Coming::Dry) return after(stops);
    if (steps.empty()) return {};
    Front f = after(steps[0].from());
    // Nearly at the end of these three hours, still dry, and more to come: it is the next three that count.
    if (f && f.by - now < SOON_S && f.until > f.by) {
        const int64_t until = f.until;
        const bool ends = f.ends;
        f = after(f.by);
        f.until = until;
        f.ends = ends;
        f.from = now;
    }
    return f;
}

bool Ahead::clear(int64_t seconds) const {
    if (trust != Trust::Good || falling != Coming::Dry || known_until < now + seconds) return false;
    const Front f = next();
    return !f || f.from >= now + seconds;
}

// ---- Words ----

const char *coming_name(Coming c) {
    static const char *const names[] = {"DRY", "WIND", "DUST", "SMOKE", "FOG", "RAIN", "SNOW", "SLEET", "ICE", "STORM"};
    return names[(int)c];
}

static std::string hour_of(const struct tm &t, bool tight) {
    if (t.tm_hour == 12 && !t.tm_min) return "NOON";
    char s[16];
    const int h = t.tm_hour % 12 ? t.tm_hour % 12 : 12;
    const char *half = t.tm_hour >= 12 ? "PM" : "AM", *gap = tight ? "" : " ";
    if (t.tm_min && !tight) snprintf(s, sizeof s, "%d:%02d%s%s", h, t.tm_min, gap, half);  // some places are half an hour off
    else snprintf(s, sizeof s, "%d%s%s", h, gap, half);
    return s;
}
std::string hour_text(int64_t utc, bool tight) {
    const time_t at = (time_t)utc;
    struct tm t;
    localtime_r(&at, &t);
    return hour_of(t, tight);
}
std::string hour_text_there(int64_t utc, int offset_min) {
    const time_t at = (time_t)(utc + offset_min * 60);
    struct tm t;
    gmtime_r(&at, &t);
    return hour_of(t, false);
}

std::string front_text(const Front &f, const std::string &by, const char *where) {
    return std::string(f.likely ? "" : "MAYBE ") + coming_name(f.kind) + where + " BY " + by;
}

static const char *strength(const Front &f) {  // a guess at how it feels, from three hours' total
    if (f.tenths_mm < 0 || !falls(f.kind)) return "";
    const bool snow = f.kind == Coming::Snow;
    return f.tenths_mm < (snow ? 20 : 30) ? "LIGHT" : f.tenths_mm >= (snow ? 80 : 150) ? "HEAVY" : "";
}

static std::string chance(const Front &f) {
    if (f.kind == Coming::Wind) return "UP TO " + std::to_string(f.wind_mph) + " MPH";
    if (!falls(f.kind)) return "";
    std::string s;
    if (f.pop >= 95) s = "ALMOST CERTAIN";
    else if (f.pop >= 0) s = std::to_string(f.pop) + (f.likely ? "% LIKELY" : "% CHANCE");
    const std::string how = strength(f);
    return s + (s.empty() || how.empty() ? "" : ", ") + how;
}

// "AFTER 3 PM, GONE BY 9 PM"
static std::string when(Front f, int64_t now) {
    struct tm today, then;
    const time_t a = (time_t)now, b = (time_t)(f.by - 1);
    localtime_r(&a, &today);
    localtime_r(&b, &then);
    const std::string gone = f.ends && f.until > f.by ? ", GONE BY " + hour_text(f.until) : "";
    if (gone.size() > 16) { f.ends = false; return when(f, now); }  // "8:30 PM", in half-hour zones, doesn't fit
    if (f.from <= now) return "ANY TIME NOW" + gone;
    if (day_number(then) != day_number(today)) return (then.tm_hour < 6 ? "OVERNIGHT" : "TOMORROW") + gone;
    return (gone.empty() ? "SOME TIME AFTER " : "AFTER ") + hour_text(f.from) + gone;
}

static std::string colder(const Ahead &a, Brain &b) {
    const int from = b.weather.has_now() && !b.weather.stale(b.now()) ? b.weather.current().temp_f : a.steps[0].temp_f;
    const ForecastStep *cold = nullptr;
    for (const ForecastStep &s : a.steps)
        if (s.from() > a.now && s.by <= a.now + 12 * 3600 && (!cold || s.temp_f < cold->temp_f)) cold = &s;
    if (!cold || from - cold->temp_f < 10) return "";
    return std::to_string(from - cold->temp_f) + "F COLDER BY " + hour_text(cold->by);
}

AheadWords WeatherWay::words(Brain &b) const {
    const Ahead &a = ahead_;
    AheadWords w;
    const Front f = a.next();
    if (a.trust == Ahead::Trust::None) {
        w.head = a.falling != Coming::Dry ? std::string(coming_name(a.falling)) + " NOW" : "NO FORECAST";
        w.line = a.falling != Coming::Dry ? "NO FORECAST, SO NO END TIME" : "SO I CAN'T SAY IF IT'S DRY";
        w.more = !a.now ? "WAITING FOR THE TIME" : b.weather_status();
        if (w.more.empty()) w.more = b.wifi.online() ? "ASKING AGAIN SOON" : "NO WIFI";
        return w;
    }
    if (a.trust == Ahead::Trust::Old) {
        w.head = "OLD FORECAST";
        w.line = "FROM " + ago(a.age_ms / 1000);
        w.more = "IT SAID " + (f ? front_text(f, hour_text(f.by)) : std::string("NO RAIN"));
        return w;
    }
    if (a.falling != Coming::Dry) {
        w.head = std::string(coming_name(a.falling)) + " NOW";
        w.line = (a.stops_known ? "SHOULD STOP BY " : "NOT STOPPING BEFORE ") + hour_text(a.stops);
        const Front again = a.after(a.stops, true);
        if (again && a.stops_known) w.more = (again.likely ? "MORE BY " : "MAYBE MORE BY ") + hour_text(again.by);
        return w;
    }
    const bool changed = a.now < change_until_;
    if (!f) {
        w.head = "NO RAIN EXPECTED";
        const bool whole = a.known_until >= a.now + DAY_S;
        w.line = whole ? "FOR THE NEXT 24 HOURS" : "BEFORE " + hour_text(a.known_until);
        if (changed) w.more = std::string(coming_name(was_kind_)) + " BY " + hour_text(was_by_) + " IS OFF";
        else w.more = whole ? colder(a, b) : "NOTHING KNOWN AFTER THAT";
        return w;
    }
    w.head = front_text(f, hour_text(f.by));
    w.line = when(f, a.now);
    w.more = chance(f);
    // Something worse behind it matters more than how sure the first part is.
    for (const ForecastStep &s : a.steps) {
        if (s.from() < f.by || s.from() >= a.now + DAY_S || !falls(s.kind)) continue;
        if (falls(f.kind) && s.kind <= f.kind && (f.likely || !s.likely)) continue;
        Front then;
        then.kind = s.kind;
        then.likely = s.likely;
        w.more = "THEN " + front_text(then, hour_text(s.by));
        if (w.more.size() > AheadWords::MORE) w.more.erase(0, 5);  // half-hour zones: "11:30 PM"
        break;
    }
    if (changed && was_by_ != f.by) w.more = "IT WAS BY " + hour_text(was_by_);
    return w;
}

std::string WeatherWay::news(Brain &) {
    const Front f = ahead_.next();
    if (ahead_.trust != Ahead::Trust::Good) return "";
    if (ahead_.falling != Coming::Dry) return std::string(coming_name(ahead_.falling)) + " NOW";
    return f ? front_text(f, hour_text(f.by)) : "";
}

// ---- The two clocks ----

// Rides along with the time and weather they already share: kind, likely, by.
void WeatherWay::share(Brain &b) {
    const Front f = ahead_.trust == Ahead::Trust::Good ? ahead_.next() : Front{};
    b.pal.ahead = f ? std::to_string((int)f.kind) + " " + std::to_string((int)f.likely) + " " + std::to_string(f.by) : "";
}

std::string WeatherWay::theirs(Brain &b) {
    const TheirStatus &s = b.pal.theirs();
    const int64_t now = b.utc();
    int kind, likely;
    long long by;
    if (!now || now - s.at_utc > THEIRS_GOOD_S) return "";
    if (sscanf(s.ahead.c_str(), "%d %d %lld", &kind, &likely, &by) != 3) return "";
    if (kind <= 0 || kind > (int)Coming::Storm || by <= now || by > now + 2 * DAY_S) return "";
    Front f;
    f.kind = (Coming)kind;
    f.likely = likely != 0;
    return front_text(f, hour_text_there(by, s.utc_offset_min), " THERE");
}

// ---- Keeping it up to date ----

void WeatherWay::tick(Platform &, Brain &b, int64_t now) {
    const Weather &w = b.weather;
    if (seen_ == w.version() && now < next_look_) return;
    seen_ = w.version();
    next_look_ = now + 5000;

    const bool fresh = w.has_now() && !w.stale(now);
    const int64_t age = w.forecast_age_ms(now), fetched = age < 0 ? -1 : now - age, utc = b.utc();
    const Ahead before = ahead_;
    ahead_ = look_ahead(w.steps(), age, utc, fresh ? &w.current() : nullptr);
    if (fetched != fetched_) {
        version_++;
        // Compare the old forecast with the new one as both look right now, or
        // time passing would count as a change.
        if (fetched >= 0 && fetched_ >= 0 && utc) {
            const Ahead old = look_ahead(before.steps, before.age_ms, utc, fresh ? &w.current() : nullptr);
            const Front was = old.next(), is = ahead_.next();
            if (was && falls(was.kind) && was.likely && (!is || was.by != is.by) && (!is || falls(is.kind))) {
                was_by_ = was.by;
                was_kind_ = was.kind;
                change_until_ = utc + CHANGE_SHOWN_S;
            }
        } else {
            change_until_ = 0;  // another city, or the first one
        }
        fetched_ = fetched;
    }
    share(b);
}

std::string WeatherWay::debug(Platform &, Brain &b, const std::string &) {
    const AheadWords w = words(b);
    static const char *const trust[] = {"none", "old", "good"};
    return std::string(trust[(int)ahead_.trust]) + " | " + w.head + " | " + w.line + " | " + w.more + " | theirs: " + theirs(b);
}
