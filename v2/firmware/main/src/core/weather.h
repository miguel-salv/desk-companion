// Current weather and forecast. Each refreshes and retries on its own.
// They are asked for by position, because OpenWeatherMap calls asking by city
// name deprecated. The position is looked up once for each city, then saved.
#pragma once
#include <string>
#include <vector>
#include "platform.h"
#include "retry.h"
#include "settings.h"

enum class Sky { Clear, Rain, Wind, Snow, Cloud };

struct WeatherNow {
    Sky sky = Sky::Cloud;
    int temp_f = 0;
    std::string city;
};

struct ForecastDay {
    int day = 0;  // see day_number()
    int hi_f = 0, lo_f = 0;
    Sky sky = Sky::Cloud;
};

// Where a city is. Saved as "41.8756,-87.6244|Chicago|Chicago,IL,US".
struct Place {
    double lat = 0, lon = 0;
    std::string name;  // to show
    std::string city;  // the setting it was looked up for. Empty if not known

    std::string save() const;
    static Place load(const std::string &saved);  // an empty one if it makes no sense
};

enum class WeatherError { None, NoReply, BadKey, NoSuchCity, BadReply };

// Split out so tests can feed them canned replies.
bool parse_weather(const std::string &json, WeatherNow &out);
bool parse_forecast(const std::string &json, std::vector<ForecastDay> &out);
// Changes out only if a place was found. missing: the service knows no such city.
bool parse_place(const std::string &json, const std::string &city, Place &out, bool &missing);
std::string weather_url(Fetch kind, const Settings &s, const Place &place);

class Weather {
public:
    void tick(Platform &p, const Settings &s, bool online, int64_t now);
    void restart();  // after the city or key changes

    bool has_now() const { return current_.ok_at >= 0; }
    bool has_forecast() const { return forecast_.ok_at >= 0; }
    const WeatherNow &current() const { return now_; }
    int64_t age_ms(int64_t now) const { return has_now() ? now - current_.ok_at : -1; }
    bool stale(int64_t now) const { return has_now() && age_ms(now) > STALE_MS; }
    int64_t forecast_age_ms(int64_t now) const { return has_forecast() ? now - forecast_.ok_at : -1; }
    bool forecast_stale(int64_t now) const { return forecast_age_ms(now) > FORECAST_STALE_MS; }
    WeatherError error() const { return where_.error != WeatherError::None ? where_.error : current_.error; }

    // Days after today, oldest first. Old days drop off even without new data.
    std::vector<ForecastDay> days_after(int today, size_t most) const;

    // Goes up each time new data arrives, so the screen knows to redraw.
    unsigned version() const { return version_; }

    static constexpr int64_t REFRESH_MS          = 10 * 60 * 1000;
    static constexpr int64_t FORECAST_REFRESH_MS = 60 * 60 * 1000;
    static constexpr int64_t STALE_MS            = 45 * 60 * 1000;
    static constexpr int64_t FORECAST_STALE_MS   = 3 * 60 * 60 * 1000;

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
    WeatherError accept(Fetch kind, Platform &p, const Settings &s, const HttpReply &reply);

    Feed current_, forecast_, where_;
    Place place_;
    bool loaded_ = false;
    WeatherNow now_;
    std::vector<ForecastDay> days_;
    unsigned version_ = 0;
};
