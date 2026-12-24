#include "alarm.h"
#include <ctime>
#include <initializer_list>
#include "dates.h"

static int64_t instant(struct tm day, int day_offset, int hour, int minute, int &number) {
    day.tm_mday += day_offset;
    day.tm_hour = hour;
    day.tm_min = minute;
    day.tm_sec = 0;
    day.tm_isdst = -1;
    time_t t = mktime(&day);
    number = day_number(day);
    return (int64_t)t;
}

void Alarm::changed(int64_t utc) {
    last_rung_day = 0;
    if (!utc) return;
    time_t now = (time_t)utc;
    struct tm today;
    localtime_r(&now, &today);
    int number;
    bool passed = instant(today, 0, hour, minute, number) <= utc;
    last_rung_day = passed ? number : number - 1;
}

bool Alarm::check(int64_t utc) {
    time_t now = (time_t)utc;
    struct tm today;
    localtime_r(&now, &today);
    if (last_rung_day > day_number(today)) last_rung_day = 0;  // the clock had been ahead
    if (!on) return false;
    // Yesterday matters for an alarm just before midnight.
    for (int offset : {-1, 0}) {
        int number;
        int64_t late = utc - instant(today, offset, hour, minute, number);
        if (late >= 0 && late <= LATE_SECONDS && number > last_rung_day) {
            last_rung_day = number;
            return true;
        }
    }
    return false;
}
