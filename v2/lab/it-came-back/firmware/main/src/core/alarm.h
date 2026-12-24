// The daily alarm. Rings once per day, even if the clock was off, wrong or
// fast-forwarded at the exact minute.
#pragma once
#include <cstdint>

class Alarm {
public:
    int hour = 7, minute = 0;
    bool on = false;
    int last_rung_day = 0;  // saved, so a restart doesn't ring twice

    // Call after changing the time or switching it on. A time that has already
    // passed today waits for tomorrow. Pass utc = 0 if the time is unknown.
    void changed(int64_t utc);

    // True once, when it should start ringing.
    bool check(int64_t utc);

    static constexpr int64_t LATE_SECONDS = 10 * 60;
};
