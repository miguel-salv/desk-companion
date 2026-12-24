// Where the sun is, from a place and the time. No internet needed.
// Short formulas from the US Naval Observatory's "Approximate Solar Coordinates".
// Checked against its published times in tests/two_skies_tests.cpp.
#pragma once
#include <cstdint>

struct SunAt {
    float height = -90;  // degrees above the horizon
    float east = 0;      // -1 in the morning, 1 in the evening, 0 at noon and midnight
};
SunAt sun_at(float lat, float lon, int64_t utc);

struct SunDay {
    enum class Kind { Normal, AlwaysUp, AlwaysDown } kind = Kind::Normal;
    int64_t rise = 0, noon = 0, set = 0;  // UTC
    int daylight_s = 0;
};
// The day whose solar noon is nearest to this time. About 40 short sums, so
// ask when something changes, not every loop.
SunDay sun_day(float lat, float lon, int64_t near_midday_utc);
