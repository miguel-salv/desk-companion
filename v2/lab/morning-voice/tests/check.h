// What both test files share.
#pragma once
#include <cstdio>
#include <cstring>
#include <functional>
#include <vector>
#include "core/brain.h"
#include "fake_platform.h"
#include "screen.h"

extern int failures;
#define CHECK(x) do { if (!(x)) { failures++; printf("  FAILED %s:%d: %s\n", strrchr(__FILE__, '/') + 1, __LINE__, #x); } } while (0)

using Test = std::pair<const char *, std::function<void()>>;
#define T(f) {#f, f}
std::vector<Test> link_tests(), setup_tests(), play_tests(), voice_tests(), feature_tests(), morning_voice_tests();

static const int64_t SEC = 1000, MIN = 60 * SEC, HOUR = 60 * MIN, DAY = 24 * HOUR;

struct World {
    FakePlatform p;
    Brain b{p, SCREEN_W, SCREEN_H, 160};
    explicit World(bool configured = true, const char *tz = "EST5EDT,M3.2.0,M11.1.0") {
        if (configured) {
            p.texts = {{"wifi_ssid", "net"}, {"wifi_pass", "pw"}, {"city", "Test Ville,US"},
                       {"timezone", tz}, {"weather_key", "abc"}};
        }
    }
    void run(int64_t ms, int64_t step = 500) {
        for (int64_t end = p.ms + ms; p.ms < end;) { p.ms += step; b.tick(); }
    }
    std::string hhmm() {
        struct tm t;
        if (!b.local_time(t)) return "unknown";
        char s[8];
        snprintf(s, sizeof s, "%02d:%02d", t.tm_hour, t.tm_min);
        return s;
    }
    // Move the outside world so the local clock would read this at ms = 0.
    void starts_at(int y, int mo, int d, int h, int mi) {
        timezone_apply(p.texts["timezone"]);
        struct tm t = {};
        t.tm_year = y - 1900; t.tm_mon = mo - 1; t.tm_mday = d; t.tm_hour = h; t.tm_min = mi;
        t.tm_isdst = -1;
        p.real_utc = mktime(&t);
    }
};
