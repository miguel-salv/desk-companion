#ifndef WEATHER_SERVICE_H
#define WEATHER_SERVICE_H

#include <WiFi.h>
#include <ArduinoJson.h>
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

static WeatherCondition _cond_from_owm(const char *main_str, float wind_mps) {
    String cond(main_str);
    if (cond == "Clear" || cond == "Sunny")                             return WEATHER_CLEAR;
    if (cond == "Rain" || cond == "Drizzle" || cond == "Thunderstorm") return WEATHER_RAIN;
    if (cond == "Snow")                                                  return WEATHER_SNOW;
    if (wind_mps > 8.9f)                                                 return WEATHER_WIND;
    return WEATHER_UNKNOWN;
}

static void _weather_fetch_task(void *arg) {
    char path[220];
    snprintf(path, sizeof(path),
        "/data/2.5/weather"
        "?q=%s&appid=%s&units=imperial",
        OWM_CITY_QUERY, OWM_API_KEY);

    IPAddress owm_ip;
    if (!WiFi.hostByName("api.openweathermap.org", owm_ip)) {
        Serial.println("[weather] DNS lookup failed");
        s_weather_fetching = false;
        vTaskDelete(NULL);
        return;
    }

    WiFiClient client;
    client.setTimeout(12000);
    if (!client.connect("api.openweathermap.org", 80)) {
        Serial.println("[weather] TCP connect failed");
        s_weather_fetching = false;
        vTaskDelete(NULL);
        return;
    }
    client.printf(
        "GET %s HTTP/1.1\r\n"
        "Host: api.openweathermap.org\r\n"
        "User-Agent: KirbyESP32/1.0\r\n"
        "Connection: close\r\n\r\n",
        path
    );

    String raw = client.readString();
    client.stop();

    int status_code = -1;
    int status_line_end = raw.indexOf("\r\n");
    if (status_line_end < 0) status_line_end = raw.indexOf('\n');
    if (status_line_end > 0) {
        String status_line = raw.substring(0, status_line_end);
        if (status_line.startsWith("HTTP/1.")) {
            int sp1 = status_line.indexOf(' ');
            int sp2 = status_line.indexOf(' ', sp1 + 1);
            if (sp1 > 0 && sp2 > sp1)
                status_code = status_line.substring(sp1 + 1, sp2).toInt();
        }
    }

    int body_pos = raw.indexOf("\r\n\r\n");
    int body_skip = 4;
    if (body_pos < 0) { body_pos = raw.indexOf("\n\n"); body_skip = 2; }
    String payload = (body_pos >= 0) ? raw.substring(body_pos + body_skip) : raw;

    if (status_code == 200) {
        if (payload.length() == 0 || payload[0] != '{') {
            Serial.printf("[weather] Unexpected payload (len=%d)\n", (int)payload.length());
            s_weather_fetching = false;
            vTaskDelete(NULL);
            return;
        }

        StaticJsonDocument<2048> doc;
        DeserializationError err = deserializeJson(doc, payload);
        if (!err) {
            const char *main_str = doc["weather"][0]["main"] | "Unknown";
            const char *city_str = doc["name"]               | "";
            float       wind_mps = doc["wind"]["speed"]      | 0.0f;

            if (doc["main"]["temp"].isNull()) {
                Serial.println("[weather] Missing main.temp");
                s_weather_fetching = false;
                vTaskDelete(NULL);
                return;
            }

            float temp = doc["main"]["temp"].as<float>();
            if (temp > 150.0f)
                temp = (temp - 273.15f) * 9.0f / 5.0f + 32.0f;

            strncpy(s_weather.description, main_str, sizeof(s_weather.description) - 1);
            s_weather.description[sizeof(s_weather.description) - 1] = '\0';
            strncpy(s_weather.city, city_str, sizeof(s_weather.city) - 1);
            s_weather.city[sizeof(s_weather.city) - 1] = '\0';
            s_weather.temp_f    = temp;
            s_weather.condition = _cond_from_owm(main_str, wind_mps);
            s_weather.valid     = true;
            Serial.printf("[weather] %s  %.1f F  (%s)\n", main_str, temp, city_str);
        } else {
            Serial.printf("[weather] JSON parse error: %s\n", err.c_str());
        }
    } else {
        if (status_code > 0) Serial.printf("[weather] HTTP %d\n", status_code);
        else                  Serial.println("[weather] HTTP status parse failed");
    }

    client.stop();
    s_weather_fetching = false;
    vTaskDelete(NULL);
}

static void _forecast_fetch_task(void *arg) {
    char path[220];
    snprintf(path, sizeof(path),
        "/data/2.5/forecast"
        "?q=%s&appid=%s&units=imperial&cnt=40",
        OWM_CITY_QUERY, OWM_API_KEY);
    Serial.printf("[forecast] Begin fetch path=%s\n", path);
    Serial.printf("[forecast] heap before connect: free=%u largest=%u\n",
                  (unsigned)ESP.getFreeHeap(),
                  (unsigned)heap_caps_get_largest_free_block(MALLOC_CAP_8BIT));

    WiFiClient client;
    client.setTimeout(15000);
    if (!client.connect("api.openweathermap.org", 80)) {
        Serial.println("[forecast] TCP connect failed");
        s_forecast_fetching = false;
        vTaskDelete(NULL);
        return;
    }
    client.printf(
        "GET %s HTTP/1.0\r\n"
        "Host: api.openweathermap.org\r\n"
        "User-Agent: KirbyESP32/1.0\r\n"
        "Connection: close\r\n\r\n",
        path
    );

    String status_line = client.readStringUntil('\n');
    status_line.trim();
    int status_code = -1;
    if (status_line.startsWith("HTTP/")) {
        int sp1 = status_line.indexOf(' ');
        int sp2 = status_line.indexOf(' ', sp1 + 1);
        if (sp1 > 0 && sp2 > sp1)
            status_code = status_line.substring(sp1 + 1, sp2).toInt();
    }

    bool chunked = false;
    int content_len = -1;
    while (client.connected()) {
        String h = client.readStringUntil('\n');
        h.trim();
        if (h.length() == 0) break;
        if (h.startsWith("Transfer-Encoding:") || h.startsWith("transfer-encoding:")) {
            if (h.indexOf("chunked") >= 0) chunked = true;
        }
        if (h.startsWith("Content-Length:") || h.startsWith("content-length:")) {
            int colon = h.indexOf(':');
            if (colon >= 0) {
                String n = h.substring(colon + 1);
                n.trim();
                content_len = n.toInt();
            }
        }
    }
    Serial.printf("[forecast] HTTP %d, chunked=%s, content-length=%d\n",
                  status_code, chunked ? "yes" : "no", content_len);

    if (status_code != 200) {
        Serial.printf("[forecast] HTTP %d\n", status_code);
        client.stop();
        s_forecast_fetching = false;
        vTaskDelete(NULL);
        return;
    }

    StaticJsonDocument<256> filter;
    filter["list"][0]["dt"]                  = true;
    filter["list"][0]["main"]["temp_max"]    = true;
    filter["list"][0]["main"]["temp_min"]    = true;
    filter["list"][0]["weather"][0]["main"]  = true;
    filter["list"][0]["wind"]["speed"]       = true;

    StaticJsonDocument<6144> *doc = new StaticJsonDocument<6144>();
    if (!doc) {
        Serial.println("[forecast] OOM for JSON doc");
        s_forecast_fetching = false;
        vTaskDelete(NULL);
        return;
    }

    DeserializationError err = deserializeJson(*doc, client,
                                               DeserializationOption::Filter(filter));
    client.stop();

    if (err) {
        Serial.printf("[forecast] JSON parse error: %s\n", err.c_str());
        Serial.printf("[forecast] heap after parse error: free=%u largest=%u\n",
                      (unsigned)ESP.getFreeHeap(),
                      (unsigned)heap_caps_get_largest_free_block(MALLOC_CAP_8BIT));
        delete doc;
        s_forecast_fetching = false;
        vTaskDelete(NULL);
        return;
    }

    time_t now_ts = time(nullptr);
    struct tm now_tm;
    localtime_r(&now_ts, &now_tm);
    int today_mday = now_tm.tm_mday;

    struct {
        int   mday, wday;
        float hi, lo;
        int   cond_votes[5];
    } days[WTH_FORECAST_DAYS];
    int day_count = 0;

    JsonArray list = (*doc)["list"];
    Serial.printf("[forecast] list size=%d, today_mday=%d\n", (int)list.size(), today_mday);
    if (list.isNull()) {
        Serial.println("[forecast] list is null (unexpected payload shape)");
    }
    for (JsonObject entry : list) {
        time_t dt = (time_t)entry["dt"].as<long>();
        if (dt <= 0) {
            Serial.println("[forecast] entry missing/invalid dt; skipping");
            continue;
        }
        struct tm tm;
        localtime_r(&dt, &tm);
        if (tm.tm_mday == today_mday) continue;

        int di = -1;
        for (int i = 0; i < day_count; i++) {
            if (days[i].mday == tm.tm_mday) { di = i; break; }
        }
        if (di < 0) {
            if (day_count >= WTH_FORECAST_DAYS) continue;
            di = day_count++;
            days[di].mday = tm.tm_mday;
            days[di].wday = tm.tm_wday;
            days[di].hi   = -999.0f;
            days[di].lo   =  999.0f;
            memset(days[di].cond_votes, 0, sizeof(days[di].cond_votes));
        }

        float hi = entry["main"]["temp_max"] | -999.0f;
        float lo = entry["main"]["temp_min"] |  999.0f;
        if (hi > days[di].hi) days[di].hi = hi;
        if (lo < days[di].lo) days[di].lo = lo;

        const char *cond_str = entry["weather"][0]["main"] | "Unknown";
        float wind_mps       = entry["wind"]["speed"]      | 0.0f;
        int c = (int)_cond_from_owm(cond_str, wind_mps);
        if (c < 5) days[di].cond_votes[c]++;
    }
    delete doc;
    Serial.printf("[forecast] grouped day_count=%d\n", day_count);

    static const char *const WDAY_NAMES[] = {"Sun","Mon","Tue","Wed","Thu","Fri","Sat"};
    for (int i = 0; i < day_count && i < WTH_FORECAST_DAYS; i++) {
        strncpy(s_forecast[i].day, WDAY_NAMES[days[i].wday], 3);
        s_forecast[i].day[3]    = '\0';
        s_forecast[i].hi_f      = (days[i].hi > -990.0f) ? (int)(days[i].hi + 0.5f) : 0;
        s_forecast[i].lo_f      = (days[i].lo <  990.0f) ? (int)(days[i].lo - 0.5f) : 0;
        int best = 0;
        for (int c = 1; c < 5; c++)
            if (days[i].cond_votes[c] > days[i].cond_votes[best]) best = c;
        s_forecast[i].condition = (WeatherCondition)best;
        s_forecast[i].valid     = true;
        Serial.printf("[forecast] %s  hi=%dF lo=%dF\n",
                      s_forecast[i].day, s_forecast[i].hi_f, s_forecast[i].lo_f);
    }

    s_forecast_valid    = (day_count > 0);
    if (!s_forecast_valid) {
        Serial.println("[forecast] No valid forecast days produced");
    }
    Serial.printf("[forecast] done valid=%s\n", s_forecast_valid ? "true" : "false");
    s_forecast_fetching = false;
    vTaskDelete(NULL);
}

static void weather_fetch() {
    if (s_weather_fetching || !time_wifi_connected()) return;
    s_weather_fetching = true;
    BaseType_t ok = xTaskCreate(_weather_fetch_task, "weather", 16384, NULL, 1, NULL);
    if (ok != pdPASS) {
        s_weather_fetching = false;
        Serial.println("[weather] Failed to start fetch task");
    }
}

static void forecast_fetch() {
    if (s_forecast_fetching || !time_wifi_connected()) return;
    s_forecast_fetching = true;
    Serial.println("[forecast] Starting forecast task");
    BaseType_t ok = xTaskCreate(_forecast_fetch_task, "forecast", 4096, NULL, 1, NULL);
    if (ok != pdPASS) {
        s_forecast_fetching = false;
        Serial.printf("[forecast] Failed to start task (free=%u largest=%u)\n",
                      (unsigned)ESP.getFreeHeap(),
                      (unsigned)heap_caps_get_largest_free_block(MALLOC_CAP_8BIT));
    }
}

static const WeatherData *weather_get()    { return &s_weather; }
static const ForecastDay *forecast_get()   { return s_forecast; }
static bool               forecast_valid() { return s_forecast_valid; }
#endif
