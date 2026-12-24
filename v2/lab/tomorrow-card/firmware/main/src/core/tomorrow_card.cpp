#include "tomorrow_card.h"
#include <algorithm>
#include <cstdlib>
#include <sstream>
#include "brain.h"
#include "dates.h"

static constexpr int NOON = 12 * 60;
using Did = TomorrowCard::Did;

// ---- Words ----

std::string card_time(int at) {
    if (at < 0) return "NO ALARM";
    char s[16];
    const int h = at / 60;
    snprintf(s, sizeof s, "%d:%02d %s", h % 12 ? h % 12 : 12, at % 60, h >= 12 ? "PM" : "AM");
    return s;
}

const char *weekday_name(int weekday) {
    static const char *const names[] = {"SUNDAY", "MONDAY", "TUESDAY", "WEDNESDAY", "THURSDAY", "FRIDAY", "SATURDAY"};
    return names[weekday];
}

std::string card_day(int day, int64_t utc) {
    const int ahead = day - Alarm::today(utc);
    return ahead == 0 ? "TODAY" : ahead == 1 ? "TOMORROW" : std::string(weekday_name(weekday_of(day)), 3);
}

bool card_out(Brain &b) {
    const int64_t utc = b.utc();
    if (!utc || b.hour() < 0) return false;
    return b.hour() >= TomorrowCard::EVENING || (b.hour() < 12 && b.alarm.coming(utc) == Alarm::today(utc));
}

// "once" only shows if it differs from what would have rung anyway.
static bool just_once(const Alarm &a, int day) { return a.once.day == day && a.once.at != a.usual(weekday_of(day)); }

std::string alarm_corner(Brain &b) {
    const Alarm &a = b.alarm;
    const int64_t utc = b.utc();
    if (!utc) return a.on ? card_time(a.own_time()) : "";
    const Alarm::Next n = a.next(utc);
    if (n.at == Alarm::NONE) return "";
    return n.day <= a.coming(utc) ? card_time(n.at) : "NO ALARM";
}

static std::string words(Brain &b, bool night) {
    const Alarm &a = b.alarm;
    const int64_t utc = b.utc();
    if (!utc) return a.on ? "ALARM " + card_time(a.own_time()) : night ? "" : "NO ALARM SET";
    const Alarm::Next n = a.next(utc);
    if (n.at == Alarm::NONE) return night ? "" : "NO ALARM SET";
    if (n.day > a.coming(utc)) return "NO ALARM UNTIL " + std::string(weekday_name(weekday_of(n.day)), 3) + " " + card_time(n.at);
    return (night ? "ALARM" : card_day(n.day, utc)) + " " + card_time(n.at) + (just_once(a, n.day) ? ", JUST ONCE" : "");
}
std::string alarm_line(Brain &b) { return words(b, false); }
std::string alarm_night(Brain &b) { return words(b, true); }

// ---- Choosing ----

// Written, then read back. If it isn't there, the old choice still stands, both here and on the flash.
static bool keep_once(Platform &p, Alarm &a, Alarm::Once next) {
    const Alarm::Once was = a.once;
    a.set_once(next);
    const int32_t v = a.pack_once();
    p.saveInt("alarm_once", v);
    if (p.loadInt("alarm_once", 0) == v) return true;
    a.set_once(was);
    return false;
}

Did TomorrowCard::choose(Platform &p, Brain &b, int day, int at) {
    Alarm &a = b.alarm;
    const int64_t utc = b.utc();
    if (!utc) return Did::NoTime;
    if (day != a.coming(utc)) return Did::NewDay;
    const int usual = a.usual(weekday_of(day));
    if (at == Alarm::USUAL) at = usual;
    if (at != Alarm::NONE && Alarm::when(day, at) <= utc) return Did::Gone;
    if (!keep_once(p, a, at == usual ? Alarm::Once{} : Alarm::Once{day, at})) return Did::NotSaved;
    if (a.last_rung_day >= day) { a.last_rung_day = day - 1; b.save_soon(); }
    if (at != Alarm::NONE && at != usual && at != other_) { other_ = at; save(p); }
    return Did::Ok;
}

Did TomorrowCard::every(Platform &p, Brain &b, int weekday, int at) {
    Alarm &a = b.alarm;
    const Alarm was = a;
    const int64_t utc = b.utc();
    a.set_week(weekday, at, utc);
    p.saveText("alarm_week", a.pack_week());
    if (p.loadText("alarm_week", "") != a.pack_week()) { a = was; return Did::NotSaved; }
    if (a.last_rung_day != was.last_rung_day) b.save_soon();
    // If tomorrow's choice is now the usual one, it isn't a choice any more.
    if (a.once.day && !just_once(a, a.once.day)) keep_once(p, a, {});
    return Did::Ok;
}

int TomorrowCard::other(Brain &b, int day) const {
    const int usual = b.alarm.usual(weekday_of(day)), base = usual == Alarm::NONE ? b.alarm.own_time() : usual;
    if (other_ != Alarm::NONE && other_ != usual) return other_;
    if (usual == Alarm::NONE) return base;  // the alarm is off: offer its own time, for this once
    return base + 120 < 24 * 60 ? base + 120 : base - 60;
}

// ---- Saving, and sharing with the other clock ----

void TomorrowCard::begin(Platform &p, Brain &) {
    std::istringstream in(Features::load(p, *this, "state"));
    int version = 0, other = 0, share = 0, up = 0;
    int64_t utc = 0;
    std::string sent;
    if (!(in >> version >> other >> share >> up >> utc) || version != 1) return;
    std::getline(in >> std::ws, sent);
    if (other >= 0 && other < 24 * 60) other_ = other;
    share_ = share == 1;
    theirs_.up = up != 0;
    theirs_.utc = utc;
    sent_ = sent;
}

bool TomorrowCard::save(Platform &p) {
    std::ostringstream s;
    s << "1 " << other_ << " " << share_ << " " << theirs_.up << " " << theirs_.utc << "\n" << sent_;
    return Features::save(p, *this, "state", s.str());
}

bool TomorrowCard::share(Platform &p, bool yes) {
    const bool was = share_;
    share_ = yes;
    look_at_ = 0;
    if (save(p)) return true;
    if (yes) share_ = was;
    else Features::remove(p, *this, "state");  // a full disk must not turn it back on after a restart
    return !yes;
}

// "1 UP utc" or "1 NO utc". Nothing about whether it rang, or was changed, or when.
std::string TomorrowCard::to_share(Brain &b) const {
    const int day = b.alarm.coming(b.utc()), at = b.alarm.at(day);
    return (at == Alarm::NONE ? "1 NO " : "1 UP ") + std::to_string(Alarm::when(day, at == Alarm::NONE ? NOON : at));
}

void TomorrowCard::tick(Platform &p, Brain &b, int64_t now) {
    if (now < look_at_ || !b.utc() || !b.pal.link.pairing().ready()) return;
    look_at_ = now + 1000;
    std::string want;
    if (share_) {
        // Only while the card is out. Otherwise a new time would leave the moment the alarm rang.
        if (!card_out(b)) return;
        want = to_share(b);
    } else {
        if (sent_.empty()) return;
        want = "1 OFF";
    }
    if (want != want_) { want_ = want; want_since_ = now; }
    if (want == sent_ || (share_ && now - want_since_ < SETTLE_MS)) return;
    // One waits at a time, however long the other clock is off.
    const std::string mine = std::string(tag()) + "\n";
    for (const Message &m : b.pal.link.outbox())
        if (m.kind == Kind::App && m.body.rfind(mine, 0) == 0) return;
    if (b.features.send(p, b, *this, want) != Sent::Ok) { look_at_ = now + 5000; return; }
    sent_ = share_ ? want : "";
    save(p);
}

void TomorrowCard::hear(Platform &p, Brain &, const std::string &payload, int64_t) {
    std::istringstream in(payload);
    std::string version, word;
    int64_t utc = 0;
    if (!(in >> version >> word) || version != "1") return;
    if (word == "OFF") theirs_ = {};
    else if ((word == "UP" || word == "NO") && in >> utc && utc > 0) { theirs_.up = word == "UP"; theirs_.utc = utc; }
    else return;
    save(p);
}

void TomorrowCard::forget(Platform &p, Brain &) {
    share_ = false;  // that was for someone else
    sent_.clear();
    want_.clear();
    theirs_ = {};
    if (other_ == Alarm::NONE || !save(p)) Features::remove(p, *this, "state");
}

std::string TomorrowCard::theirs(Brain &b) const {
    const int64_t utc = b.utc();
    // Gone once that moment comes, so it never turns into "are they up yet?"
    if (!utc || theirs_.utc <= utc || theirs_.utc > utc + 40 * 3600) return "";
    if (!theirs_.up) return "THEY CAN SLEEP IN";
    const time_t t = (time_t)theirs_.utc;
    struct tm here;
    localtime_r(&t, &here);
    const int64_t ours = ((int64_t)day_number(here) * 1440 + here.tm_hour * 60 + here.tm_min) - theirs_.utc / 60;
    const TheirStatus &they = b.pal.theirs();
    const bool same = they.at_utc && they.utc_offset_min == ours;
    return "THEY'RE UP AT " + card_time(here.tm_hour * 60 + here.tm_min) + (same ? "" : " HERE");
}

std::string TomorrowCard::news(Brain &b) { return alarm_corner(b); }

// "": what is planned. "usual", "none", "other" or minutes: choose. "every 6 540" (or -1, -2). "share on".
std::string TomorrowCard::debug(Platform &p, Brain &b, const std::string &cmd) {
    static const char *const did[] = {"ok", "no time", "new day", "gone", "not saved"};
    std::istringstream in(cmd);
    std::string word, more;
    in >> word >> more;
    const int64_t utc = b.utc();
    const int day = utc ? b.alarm.coming(utc) : 0;
    std::string result;
    if (word == "share") result = share(p, more == "on") ? "ok" : "not saved";
    else if (word == "every") { int at = Alarm::USUAL; in >> at; result = did[(int)every(p, b, std::clamp(atoi(more.c_str()), 0, 6), at)]; }
    else if (word == "off" || word == "on") { b.alarm.on = word == "on"; b.alarm_changed(); }
    else if (!word.empty())
        result = did[(int)choose(p, b, day, word == "usual" ? (int)Alarm::USUAL : word == "none" ? (int)Alarm::NONE : word == "other" ? other(b, day) : atoi(word.c_str()))];
    return result + " night='" + alarm_night(b) + "' line='" + alarm_line(b) + "' out=" + std::to_string(card_out(b)) +
           " share=" + std::to_string(share_) + " theirs='" + theirs(b) + "' week='" + b.alarm.pack_week() + "'";
}
