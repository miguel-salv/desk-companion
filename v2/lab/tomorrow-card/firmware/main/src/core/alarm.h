// The daily alarm. Rings once per day, even if the clock was off, wrong or
// fast-forwarded at the exact minute.
//
// hour, minute and on are the usual alarm, as in v2. Two small things sit on top:
// week[] gives a weekday its own time, and once changes a single morning. "once"
// holds the date it is for, so it can't apply to any other, and nothing has to
// remember to clear it.
#pragma once
#include <cstdint>
#include <string>

class Alarm {
public:
    static constexpr int NONE = -1, USUAL = -2;  // instead of a time, in minutes after midnight

    int hour = 7, minute = 0;
    bool on = false;
    int last_rung_day = 0;  // saved, so a restart doesn't ring twice
    int week[7] = {USUAL, USUAL, USUAL, USUAL, USUAL, USUAL, USUAL};  // 0 is Sunday
    struct Once { int day = 0, at = NONE; } once;                     // at: a time, or NONE
    int rang_at = 0;        // the time it last started ringing for

    // Call after changing the usual alarm by hand. What was just set is what happens
    // next, whatever the card or the weekday said. A time that has already passed
    // today waits for tomorrow. Pass utc = 0 if the time is unknown.
    void by_hand(int64_t utc);
    // Call after a time zone change. Every choice stays, at its time on the wall.
    void changed(int64_t utc);
    void set_once(Once o) { once = o; hand_ = false; }
    void set_week(int weekday, int at, int64_t utc);

    // True once, when it should start ringing.
    bool check(int64_t utc);

    int own_time() const { return hour * 60 + minute; }
    int usual(int weekday) const;      // a time or NONE, without "once"
    int at(int day) const;             // a time or NONE: what rings on this date
    int coming(int64_t utc) const;     // the morning a choice is about: today's until it has gone, then tomorrow's
    static int64_t when(int day, int at);  // as UTC
    static int today(int64_t utc);
    struct Next { int day = 0, at = NONE; };
    Next next(int64_t utc) const;      // the next to ring. at is NONE if nothing will within eight days

    // For saving. "once" is a single number, so a power cut can't split it. Anything
    // that makes no sense is read as "the usual".
    int32_t pack_once() const;
    void unpack_once(int32_t v);
    std::string pack_week() const;
    void unpack_week(const std::string &s);

    static constexpr int64_t LATE_SECONDS = 10 * 60;

private:
    bool hand_ = false;  // "once" came from by_hand(), so the next change by hand replaces it
};
