// Weather on its way: what the forecast can honestly say about the next hours,
// for the clouds on the clock page (ui/weather_way.cpp) and in plain words.
//
// The forecast comes in steps of three hours, so rain is always "by 6 PM" and
// never "at 4:20". An old or missing forecast is never shown as dry.
#pragma once
#include "feature.h"
#include "weather.h"

// One stretch of weather on its way.
struct Front {
    Coming kind = Coming::Dry;   // Dry: there is none
    bool likely = true;
    int64_t from = 0, by = 0;    // it starts somewhere between these
    int64_t until = 0;           // it is over by then...
    bool ends = false;           // ...unless the forecast runs out first
    int pop = -1, tenths_mm = -1, wind_mph = 0;
    explicit operator bool() const { return kind != Coming::Dry; }
};

struct Ahead {
    enum class Trust { None, Old, Good };
    static constexpr int64_t OLD_MS = 3 * 3600 * 1000LL;    // it is asked for every hour
    static constexpr int64_t GONE_MS = 12 * 3600 * 1000LL;  // then it isn't worth repeating

    Trust trust = Trust::None;
    int64_t now = 0, known_until = 0;   // UTC. Nothing is known after known_until
    int64_t age_ms = -1;
    std::vector<ForecastStep> steps;    // not over yet, with no gaps. The first is the one we are in
    Coming falling = Coming::Dry;       // right now, outside
    int64_t stops = 0;                  // when that should be over by
    bool stops_known = false;

    Front next() const;                 // the first thing on its way, in the next 24 hours
    Front after(int64_t utc, bool only_falling = false) const;  // the same, but starting later than this
    bool clear(int64_t seconds) const;  // sure of nothing for that long
};

// now_utc is 0 if the time isn't known. outside is null without fresh weather.
Ahead look_ahead(const std::vector<ForecastStep> &steps, int64_t age_ms, int64_t now_utc, const WeatherNow *outside);

struct AheadWords {
    static constexpr size_t LINE = 28, MORE = 26;  // letters that fit
    std::string head, line, more;                  // "RAIN BY 6 PM", "AFTER 3 PM, GONE BY 9 PM", "80% LIKELY"
};
const char *coming_name(Coming c);
std::string hour_text(int64_t utc, bool tight = false);                   // "6 PM", "NOON", "5:30 PM", or "6PM"
std::string hour_text_there(int64_t utc, int offset_min);
std::string front_text(const Front &f, const std::string &by, const char *where = "");  // "MAYBE SNOW BY 6 PM"

class WeatherWay : public Feature {
public:
    static constexpr int64_t CHANGE_SHOWN_S = 3 * 3600;
    static constexpr int64_t THEIRS_GOOD_S = 3 * 3600;

    const char *tag() const override { return "front"; }
    void tick(Platform &p, Brain &b, int64_t now) override;
    std::string news(Brain &) override;
    std::string debug(Platform &p, Brain &b, const std::string &cmd) override;

    const Ahead &ahead() const { return ahead_; }
    unsigned version() const { return version_; }  // goes up when a new forecast arrives, or one is lost
    AheadWords words(Brain &b) const;
    // "RAIN THERE BY 6 PM" in their time, or "" if there is none or we can't be sure.
    static std::string theirs(Brain &b);

private:
    void share(Brain &b);
    Ahead ahead_;
    unsigned version_ = 0, seen_ = ~0u;
    int64_t next_look_ = 0, fetched_ = -1;
    int64_t was_by_ = 0, change_until_ = 0;  // a forecast that moved, or was called off
    Coming was_kind_ = Coming::Dry;
};
