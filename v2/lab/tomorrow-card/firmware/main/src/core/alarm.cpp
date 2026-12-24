#include "alarm.h"
#include <algorithm>
#include <ctime>
#include <initializer_list>
#include <sstream>
#include "dates.h"

static constexpr int DAY_MINUTES = 24 * 60, NOON = 12 * 60;
static bool is_time(int at) { return at >= 0 && at < DAY_MINUTES; }

int64_t Alarm::when(int day, int at) {
    const time_t date = (time_t)day * 86400;
    struct tm t;
    gmtime_r(&date, &t);
    t.tm_hour = at / 60;
    t.tm_min = at % 60;
    t.tm_isdst = -1;
    return (int64_t)mktime(&t);
}

int Alarm::today(int64_t utc) {
    const time_t now = (time_t)utc;
    struct tm t;
    localtime_r(&now, &t);
    return day_number(t);
}

int Alarm::usual(int weekday) const {
    if (!on) return NONE;
    return week[weekday] == USUAL ? own_time() : week[weekday];
}

int Alarm::at(int day) const { return once.day == day ? once.at : usual(weekday_of(day)); }

void Alarm::by_hand(int64_t utc) {
    last_rung_day = 0;
    if (!utc || !on) once = {};
    if (!utc) return;
    const int now = today(utc), day = when(now, own_time()) <= utc ? now + 1 : now;
    last_rung_day = day - 1;
    if (once.day == day || hand_) once = {};
    hand_ = on && usual(weekday_of(day)) != own_time();  // this weekday has its own time, but not this once
    if (hand_) once = {day, own_time()};
}

void Alarm::changed(int64_t utc) {
    last_rung_day = 0;
    if (!utc) return;
    const int now = today(utc), a = at(now);
    last_rung_day = a != NONE && when(now, a) <= utc ? now : now - 1;
}

void Alarm::set_week(int weekday, int at_, int64_t utc) {
    const Alarm before = *this;
    week[weekday] = at_ == own_time() ? USUAL : at_;
    if (!utc) return;
    // A new time that has just gone must not ring now. But if the old one was
    // due this very second, let it.
    for (int day : {today(utc) - 1, today(utc)}) {
        const int a = at(day), b = before.at(day);
        if (a == b || a == NONE || day <= last_rung_day || when(day, a) > utc) continue;
        if (b == NONE || when(day, b) > utc || utc - when(day, b) > LATE_SECONDS) last_rung_day = day;
    }
}

bool Alarm::check(int64_t utc) {
    const int now = today(utc);
    if (last_rung_day > now) last_rung_day = 0;  // the clock had been ahead
    // Yesterday matters for an alarm just before midnight.
    for (int day : {now - 1, now}) {
        const int a = at(day);
        if (a == NONE || day <= last_rung_day) continue;
        const int64_t late = utc - when(day, a);
        if (late >= 0 && late <= LATE_SECONDS) {
            last_rung_day = day;
            rang_at = a;
            return true;
        }
    }
    return false;
}

int Alarm::coming(int64_t utc) const {
    const int now = today(utc);
    if (last_rung_day == now) return now + 1;
    int a = at(now);
    // Nothing rings today. Until the time it would have, minds can still change:
    // until midday if it was chosen, so a slip can be put right.
    if (a == NONE) {
        a = usual(weekday_of(now));
        if (a == NONE) a = own_time();
        if (once.day == now) a = std::max(a, NOON);
    }
    return when(now, a) > utc ? now : now + 1;
}

Alarm::Next Alarm::next(int64_t utc) const {
    const int now = today(utc);
    for (int day = now; day <= now + 8; day++) {
        const int a = at(day);
        if (a == NONE || (day <= last_rung_day && last_rung_day <= now) || when(day, a) <= utc) continue;
        return {day, a};
    }
    return {};
}

// ---- Saving ----

static constexpr int SPAN = 2048, NOTHING = SPAN - 1;

int32_t Alarm::pack_once() const { return once.day > 0 ? once.day * SPAN + (once.at == NONE ? NOTHING : once.at) : 0; }

void Alarm::unpack_once(int32_t v) {
    set_once({});
    if (v < SPAN) return;
    const int a = v % SPAN;
    if (a == NOTHING || is_time(a)) once = {v / SPAN, a == NOTHING ? NONE : a};
}

std::string Alarm::pack_week() const {
    std::string s;
    for (int a : week) s += (s.empty() ? "" : " ") + std::to_string(a);
    return s;
}

void Alarm::unpack_week(const std::string &s) {
    std::istringstream in(s);
    int read[7];
    bool good = true;
    for (int &a : read) good = good && in >> a && (a == NONE || a == USUAL || is_time(a));
    for (int i = 0; i < 7; i++) week[i] = good ? read[i] : (int)USUAL;
}
