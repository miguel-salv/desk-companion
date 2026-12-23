#ifndef WEATHER_SERVICE_H
#define WEATHER_SERVICE_H

#include <string.h>
#include "services/time_service.h"

typedef enum {
    WEATHER_CLEAR   = 0,
    WEATHER_RAIN    = 1,
    WEATHER_WIND    = 2,
    WEATHER_SNOW    = 3,
    WEATHER_UNKNOWN = 4,
} WeatherCondition;

typedef struct {
    WeatherCondition condition;
    float            temp_f;
    char             description[32];
    char             city[32];
    bool             valid;
} WeatherData;

#define WTH_FORECAST_DAYS 4

typedef struct {
    char             day[4];
    int              hi_f;
    int              lo_f;
    WeatherCondition condition;
    bool             valid;
} ForecastDay;

static WeatherData    s_weather           = { WEATHER_UNKNOWN, 72.0f, "Unknown", "", false };
static volatile bool  s_weather_fetching  = false;
static ForecastDay    s_forecast[WTH_FORECAST_DAYS];
static volatile bool  s_forecast_fetching = false;
static bool           s_forecast_valid    = false;

static void weather_fetch(void) {
    s_weather.condition = WEATHER_CLEAR;
    s_weather.temp_f    = 72.0f;
    strncpy(s_weather.description, "Clear", sizeof(s_weather.description) - 1);
    s_weather.description[sizeof(s_weather.description) - 1] = '\0';
    strncpy(s_weather.city, "Royal Oak", sizeof(s_weather.city) - 1);
    s_weather.city[sizeof(s_weather.city) - 1] = '\0';
    s_weather.valid = true;
    s_weather_fetching = false;
}

static void forecast_fetch(void) {
    static const char *days[] = { "Sat", "Sun", "Mon", "Tue" };
    static const WeatherCondition conds[] = {
        WEATHER_CLEAR, WEATHER_WIND, WEATHER_RAIN, WEATHER_SNOW
    };
    static const int his[] = { 74, 68, 61, 52 };
    static const int los[] = { 55, 50, 48, 36 };

    for (int i = 0; i < WTH_FORECAST_DAYS; i++) {
        strncpy(s_forecast[i].day, days[i], sizeof(s_forecast[i].day) - 1);
        s_forecast[i].day[sizeof(s_forecast[i].day) - 1] = '\0';
        s_forecast[i].hi_f      = his[i];
        s_forecast[i].lo_f      = los[i];
        s_forecast[i].condition = conds[i];
        s_forecast[i].valid     = true;
    }
    s_forecast_valid    = true;
    s_forecast_fetching = false;
}

static const WeatherData *weather_get(void)    { return &s_weather; }
static const ForecastDay *forecast_get(void)   { return s_forecast; }
static bool               forecast_valid(void) { return s_forecast_valid; }

#endif
