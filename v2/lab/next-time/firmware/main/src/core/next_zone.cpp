#include "next_zone.h"
#include <cctype>
#include <cstdlib>
#include "dates.h"

NextDate next_date(int n) {
    n += 719468;
    const int era = (n >= 0 ? n : n - 146096) / 146097, doe = n - era * 146097;
    const int yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
    const int doy = doe - (365 * yoe + yoe / 4 - yoe / 100), mp = (5 * doy + 2) / 153;
    const int month = mp < 10 ? mp + 3 : mp - 9;
    return {yoe + era * 400 + (month <= 2), month, doy - (153 * mp + 2) / 5 + 1};
}

static int floor_day(int64_t seconds) { return (int)((seconds >= 0 ? seconds : seconds - 86399) / 86400); }

static bool read_name(const char *&s) {
    const char *start = s;
    if (*s == '<') {
        while (*s && *s != '>') s++;
        if (!*s) return false;
        s++;
        return s - start >= 5;
    }
    while (isalpha((unsigned char)*s)) s++;
    return s - start >= 3;
}
static bool read_number(const char *&s, int &out, int most) {
    if (!isdigit((unsigned char)*s)) return false;
    for (out = 0; isdigit((unsigned char)*s); s++) if ((out = out * 10 + (*s - '0')) > most) return false;
    return true;
}
static bool read_time(const char *&s, int &out) {  // [+-]hours[:minutes[:seconds]]
    const int sign = *s == '-' ? -1 : 1;
    if (*s == '-' || *s == '+') s++;
    int h, m = 0, sec = 0;
    if (!read_number(s, h, 167)) return false;
    if (*s == ':' && !read_number(++s, m, 59)) return false;
    if (*s == ':' && !read_number(++s, sec, 59)) return false;
    out = sign * (h * 3600 + m * 60 + sec);
    return true;
}
bool NextZone::read_rule(const char *&s, Rule &r) {
    r = Rule();
    if (*s == 'M') {
        if (!read_number(++s, r.month, 12) || *s != '.' || !read_number(++s, r.week, 5) || *s != '.' || !read_number(++s, r.day, 6)) return false;
        if (!r.month || !r.week) return false;
    } else {
        r.kind = *s == 'J' ? 'J' : '0';
        if (*s == 'J') s++;
        if (!read_number(s, r.day, 365) || (r.kind == 'J' && !r.day)) return false;
    }
    return *s != '/' || read_time(++s, r.seconds);
}

bool NextZone::set(const std::string &posix) {
    if (posix.empty() || posix.size() > 60) return false;
    for (char c : posix) if (c <= ' ' || c > '~') return false;
    NextZone z;
    const char *s = posix.c_str();
    if (!read_name(s) || !read_time(s, z.std_)) return false;
    z.std_ = z.dst_ = -z.std_;  // written the other way round, as hours behind
    if (*s) {
        z.summer_ = true;
        z.dst_ += 3600;
        if (!read_name(s)) return false;
        if (*s && *s != ',') {
            if (!read_time(s, z.dst_)) return false;
            z.dst_ = -z.dst_;
        }
        const char *rules = *s ? s + 1 : "M3.2.0,M11.1.0";  // what the system assumes too
        if (!read_rule(rules, z.from_) || *rules != ',' || !read_rule(++rules, z.to_) || *rules) return false;
    }
    if (std::abs(z.std_) > 15 * 3600 || std::abs(z.dst_) > 16 * 3600) return false;
    z.text_ = posix;
    *this = z;
    return true;
}

int64_t NextZone::moment(const Rule &r, int year) {
    int day = day_number(year, 1, 1);
    if (r.kind == 'M') {
        const int first = day_number(year, r.month, 1);
        const int next = r.month == 12 ? day_number(year + 1, 1, 1) : day_number(year, r.month + 1, 1);
        day = first + (r.day - weekday_of(first) + 7) % 7 + 7 * (r.week - 1);
        if (day >= next) day -= 7;  // week 5 means the last one
    } else if (r.kind == 'J') {
        const bool leap = day_number(year, 3, 1) - day_number(year, 2, 28) == 2;
        day += r.day - 1 + (leap && r.day >= 60);
    } else {
        day += r.day;
    }
    return (int64_t)day * 86400 + r.seconds;
}

int NextZone::offset(int64_t utc) const {
    if (!summer_) return std_;
    const int year = next_date(floor_day(utc + std_)).year;
    const int64_t from = moment(from_, year) - std_, to = moment(to_, year) - dst_;
    const bool on = from < to ? utc >= from && utc < to : utc >= from || utc < to;  // the south has it over new year
    return on ? dst_ : std_;
}
int NextZone::day(int64_t utc) const { return floor_day(utc + offset(utc)); }
int NextZone::minute(int64_t utc) const {
    const int64_t local = utc + offset(utc);
    return (int)((local - (int64_t)floor_day(local) * 86400) / 60);
}
int64_t NextZone::utc(int day, int minute) const {
    const int64_t wall = (int64_t)day * 86400 + minute * 60;
    const int early = std_ > dst_ ? std_ : dst_, late = std_ + dst_ - early;
    if (offset(wall - early) == early) return wall - early;
    return wall - late;  // also right for a time that was skipped
}
