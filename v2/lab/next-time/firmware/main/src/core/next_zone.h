// A time zone, from the text the clock already keeps for it, such as
// "EST5EDT,M3.2.0,M11.1.0". The system can only hold one zone at a time, and
// Next Time needs two: ours and theirs, on any date, summer time included.
#pragma once
#include <cstdint>
#include <string>

class NextZone {
public:
    bool set(const std::string &posix);  // false, and nothing changes, if it makes no sense
    bool known() const { return !text_.empty(); }
    const std::string &text() const { return text_; }

    int offset(int64_t utc) const;                 // seconds ahead of UTC at that moment
    int day(int64_t utc) const;                    // the date there, as in dates.h
    int minute(int64_t utc) const;                 // minutes since midnight there
    // The moment a clock there shows this. A time skipped when summer time
    // starts becomes the one an hour later. One that happens twice is the first.
    int64_t utc(int day, int minute) const;

private:
    struct Rule { char kind = 'M'; int month = 0, week = 0, day = 0, seconds = 7200; };
    static bool read_rule(const char *&s, Rule &r);
    static int64_t moment(const Rule &r, int year);  // local seconds
    std::string text_;
    int std_ = 0, dst_ = 0;
    bool summer_ = false;
    Rule from_, to_;
};

struct NextDate { int year, month, day; };
NextDate next_date(int day_number);  // the opposite of day_number() in dates.h
