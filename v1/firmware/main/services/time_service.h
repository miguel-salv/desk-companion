#ifndef TIME_SERVICE_H
#define TIME_SERVICE_H

#include <Arduino.h>
#include <WiFi.h>
#include <time.h>

#ifndef MANUAL_CLOCK_YEAR
#define MANUAL_CLOCK_YEAR   2026
#define MANUAL_CLOCK_MONTH  4
#define MANUAL_CLOCK_DAY    20
#define MANUAL_CLOCK_HOUR   12
#define MANUAL_CLOCK_MINUTE 0
#define MANUAL_CLOCK_SECOND 0
#endif

#ifndef TIMEZONE_POSIX
#define TIMEZONE_POSIX "UTC0"
#endif

static bool        s_use_ntp          = false;
static uint32_t    s_clock_origin_ms   = 0;
static time_t      s_clock_base_epoch  = 0;
static bool        s_clock_inited      = false;

static void _time_init_manual(void) {
    struct tm tm = {};
    tm.tm_year  = MANUAL_CLOCK_YEAR - 1900;
    tm.tm_mon   = MANUAL_CLOCK_MONTH - 1;
    tm.tm_mday  = MANUAL_CLOCK_DAY;
    tm.tm_hour  = MANUAL_CLOCK_HOUR;
    tm.tm_min   = MANUAL_CLOCK_MINUTE;
    tm.tm_sec   = MANUAL_CLOCK_SECOND;
    tm.tm_isdst = -1;

    s_clock_base_epoch = mktime(&tm);
    if (s_clock_base_epoch == (time_t)-1) {
        Serial.println("[time] mktime failed — using epoch 0");
        s_clock_base_epoch = 0;
    }

    s_clock_origin_ms = millis();
    s_clock_inited    = true;

    Serial.printf("[time] Manual clock start: %04d-%02d-%02d %02d:%02d:%02d (local)\n",
                  MANUAL_CLOCK_YEAR, MANUAL_CLOCK_MONTH, MANUAL_CLOCK_DAY,
                  MANUAL_CLOCK_HOUR, MANUAL_CLOCK_MINUTE, MANUAL_CLOCK_SECOND);
}

static void time_service_init(void) {
    s_use_ntp = false;

    if (WiFi.status() == WL_CONNECTED) {
        configTime(0, 0, "pool.ntp.org", "time.nist.gov");
        if (TIMEZONE_POSIX[0] != '\0') {
            setenv("TZ", TIMEZONE_POSIX, 1);
            tzset();
        }

        struct tm timeinfo;
        bool got = false;
        for (int i = 0; i < 20; i++) {
            if (getLocalTime(&timeinfo)) {
                got = true;
                break;
            }
            delay(500);
        }
        if (got) {
            s_use_ntp      = true;
            s_clock_inited = true;
            Serial.println("[time] NTP synced (WiFi)");
            return;
        }
        Serial.println("[time] NTP failed — falling back to manual clock");
    }

    _time_init_manual();
}

static bool time_wifi_connected(void) {
    return WiFi.status() == WL_CONNECTED;
}

static bool time_get(struct tm *out) {
    if (!out || !s_clock_inited)
        return false;

    if (s_use_ntp) {
        time_t now = time(nullptr);
        /* Reject obviously unset SNTP time (before ~2021) */
        if (now < (time_t)1609459200)
            return false;
        localtime_r(&now, out);
        return true;
    }

    uint32_t elapsed_s = (millis() - s_clock_origin_ms) / 1000u;
    time_t   now       = s_clock_base_epoch + (time_t)elapsed_s;
    localtime_r(&now, out);
    return true;
}

static void time_get_hhmm(char *buf) {
    struct tm t;
    if (time_get(&t)) {
        snprintf(buf, 6, "%02d:%02d", t.tm_hour, t.tm_min);
    } else {
        snprintf(buf, 6, "--:--");
    }
}

static void time_get_hhmmss(char *buf) {
    struct tm t;
    if (time_get(&t)) {
        snprintf(buf, 9, "%02d:%02d:%02d", t.tm_hour, t.tm_min, t.tm_sec);
    } else {
        snprintf(buf, 9, "--:--:--");
    }
}
#endif
