#pragma once
#include <ctime>

// Whole days since 1 January 1970, for comparing calendar dates.
inline int day_number(int y, int m, int d) {
    y -= m <= 2;
    const int era = (y >= 0 ? y : y - 399) / 400;
    const int yoe = y - era * 400;
    const int doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
    return era * 146097 + yoe * 365 + yoe / 4 - yoe / 100 + doy - 719468;
}
inline int day_number(const struct tm &t) {
    return day_number(t.tm_year + 1900, t.tm_mon + 1, t.tm_mday);
}
inline int weekday_of(int day) { return ((day % 7) + 11) % 7; }  // 0 is Sunday
