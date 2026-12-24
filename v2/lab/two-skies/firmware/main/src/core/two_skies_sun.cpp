#include "two_skies_sun.h"
#include <algorithm>
#include <cmath>

static constexpr float RAD = 0.017453293f;
static constexpr float RISE = -0.833f;  // the top edge shows, lifted a little by the air

static float turn(double degrees) {  // into -180 to 180
    degrees = fmod(degrees, 360.0);
    return (float)(degrees > 180 ? degrees - 360 : degrees < -180 ? degrees + 360 : degrees);
}

// The board does double sums in software, so only the big numbers are double.
static float height_at(float lat, float lon, int64_t utc, float *hour_angle) {
    const double day = (double)(utc - 946728000) / 86400.0;  // since noon, 1 Jan 2000
    const float g = turn(357.529 + 0.98560028 * day) * RAD;
    const float l = (turn(280.459 + 0.98564736 * day) + 1.915f * sinf(g) + 0.020f * sinf(2 * g)) * RAD;
    const float tilt = (23.439f - 0.00000036f * (float)day) * RAD;
    const float right_ascension = atan2f(cosf(tilt) * sinf(l), cosf(l)) / RAD;
    const float declination = asinf(sinf(tilt) * sinf(l));
    const float h = turn(280.46061837 + 360.98564737 * day + lon - right_ascension);
    if (hour_angle) *hour_angle = h;
    const float s = sinf(lat * RAD) * sinf(declination) + cosf(lat * RAD) * cosf(declination) * cosf(h * RAD);
    return asinf(std::clamp(s, -1.0f, 1.0f)) / RAD;
}

SunAt sun_at(float lat, float lon, int64_t utc) {
    float h;
    const float height = height_at(lat, lon, utc, &h);
    return {height, sinf(h * RAD)};
}

SunDay sun_day(float lat, float lon, int64_t near) {
    SunDay d;
    float h;
    height_at(lat, lon, near, &h);
    d.noon = near - (int64_t)lroundf(h * 240);
    height_at(lat, lon, d.noon, &h);
    d.noon -= (int64_t)lroundf(h * 240);
    if (height_at(lat, lon, d.noon, nullptr) < RISE) {
        d.kind = SunDay::Kind::AlwaysDown;
        return d;
    }
    // From noon to the midnight on either side the sun only goes one way, so halve the gap.
    auto edge = [&](int64_t midnight) {
        int64_t up = d.noon, down = midnight;
        if (height_at(lat, lon, down, nullptr) >= RISE) return down;
        while (std::abs(up - down) > 1) {
            const int64_t mid = (up + down) / 2;
            (height_at(lat, lon, mid, nullptr) >= RISE ? up : down) = mid;
        }
        return up;
    };
    d.rise = edge(d.noon - 43200);
    d.set = edge(d.noon + 43200);
    d.daylight_s = (int)(d.set - d.rise);
    if (d.daylight_s >= 86400) d.kind = SunDay::Kind::AlwaysUp;
    return d;
}
