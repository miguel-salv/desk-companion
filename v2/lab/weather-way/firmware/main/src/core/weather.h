// Current weather and forecast. Each refreshes and retries on its own.
#pragma once
#include <string>
#include <vector>
#include "platform.h"
#include "retry.h"
#include "settings.h"

enum class Sky { Clear, Rain, Wind, Snow, Cloud };

// What a stretch of the forecast brings, worst last. Dry covers clear and cloudy.
enum class Coming : uint8_t { Dry, Wind, Dust, Smoke, Fog, Rain, Snow, Sleet, Ice, Storm };
inline bool falls(Coming c) { return c >= Coming::Rain; }

struct WeatherNow {
    Sky sky = Sky::Cloud;
    Coming kind = Coming::Dry;  // tells a storm or sleet from rain
    int temp_f = 0;
    std::string city;
};

struct ForecastDay {
    int day = 0;  // see day_number()
    int hi_f = 0, lo_f = 0;
    Sky sky = Sky::Cloud;
};

// Three hours of the forecast, ending at `by`. OpenWeatherMap gives rain and snow
// for the three hours before each time, so "by" is as exact as it can honestly be.
struct ForecastStep {
    static constexpr int64_t LONG = 3 * 3600;
    static constexpr int MAYBE = 20, LIKELY = 50;  // percent. Under MAYBE counts as dry
    int64_t by = 0;       // UTC
    Coming kind = Coming::Dry;
    bool likely = true;   // false: only a chance of it
    int pop = -1;         // chance of rain or snow in percent, or -1 if it didn't say
    int tenths_mm = -1;   // rain or melted snow in these three hours, or -1
    int temp_f = 0, wind_mph = 0;  // the strongest gust, if it said
    bool cloudy = false, day = true;
    int64_t from() const { return by - LONG; }
};

enum class WeatherError { None, NoReply, BadKey, NoSuchCity, BadReply };

// Split out so tests can feed them canned replies.
bool parse_weather(const std::string &json, WeatherNow &out);
bool parse_forecast(const std::string &json, std::vector<ForecastDay> &out, std::vector<ForecastStep> *steps = nullptr);
std::string weather_url(Fetch kind, const Settings &s);

class Weather {
public:
    void tick(Platform &p, const Settings &s, bool online, int64_t now);
    void restart();  // after the city or key changes

    bool has_now() const { return current_.ok_at >= 0; }
    bool has_forecast() const { return forecast_.ok_at >= 0; }
    const WeatherNow &current() const { return now_; }
    int64_t age_ms(int64_t now) const { return has_now() ? now - current_.ok_at : -1; }
    bool stale(int64_t now) const { return has_now() && age_ms(now) > STALE_MS; }
    WeatherError error() const { return current_.error; }

    // Days after today, oldest first. Old days drop off even without new data.
    std::vector<ForecastDay> days_after(int today, size_t most) const;

    // The next 30 hours in steps of three, oldest first. Some may be over by now.
    const std::vector<ForecastStep> &steps() const { return steps_; }
    int64_t forecast_age_ms(int64_t now) const { return has_forecast() ? now - forecast_.ok_at : -1; }

    // Goes up each time new data arrives, so the screen knows to redraw.
    unsigned version() const { return version_; }

    static constexpr int64_t REFRESH_MS          = 10 * 60 * 1000;
    static constexpr int64_t FORECAST_REFRESH_MS = 60 * 60 * 1000;
    static constexpr int64_t STALE_MS            = 45 * 60 * 1000;

private:
    struct Feed {
        Retry retry{15000, 5 * 60 * 1000};
        bool busy = false;
        bool discard = false;  // the reply is for a city we no longer want
        int64_t started = 0, ok_at = -1;
        WeatherError error = WeatherError::None;
    };
    static constexpr int64_t TIMEOUT_MS = 40000;

    void run(Fetch kind, Feed &f, int64_t refresh, bool may_start,
             Platform &p, const Settings &s, int64_t now);
    WeatherError accept(Fetch kind, const HttpReply &reply);

    Feed current_, forecast_;
    WeatherNow now_;
    std::vector<ForecastDay> days_;
    std::vector<ForecastStep> steps_;
    unsigned version_ = 0;
};
