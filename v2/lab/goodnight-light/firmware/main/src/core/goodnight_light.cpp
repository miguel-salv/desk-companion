#include "goodnight_light.h"
#include <algorithm>
#include <ctime>
#include <sstream>
#include "brain.h"

int64_t GoodnightLight::next_morning(int64_t utc) {
    const time_t t = (time_t)utc;
    struct tm day;
    localtime_r(&t, &day);
    if (day.tm_hour >= DisplayPolicy::NIGHT_END) day.tm_mday++;
    day.tm_hour = DisplayPolicy::NIGHT_END;
    day.tm_min = day.tm_sec = 0;
    day.tm_isdst = -1;
    return (int64_t)mktime(&day);
}

// ---- Saving ----

void GoodnightLight::begin(Platform &p, Brain &) {
    std::istringstream s(Features::load(p, *this, "state"));
    int version;
    Mine m;
    Theirs t;
    bool unsent, told;
    if (!(s >> version >> m.said >> m.ends >> m.back >> unsent >> told >> t.said >> t.ends >> t.in_time) || version != 1) return;
    mine_ = m;
    theirs_ = t;
    unsent_ = unsent;
    told_ = told;
}

void GoodnightLight::save(Platform &p) {
    std::ostringstream s;
    s << 1 << ' ' << mine_.said << ' ' << mine_.ends << ' ' << mine_.back << ' ' << unsent_ << ' ' << told_ << ' '
      << theirs_.said << ' ' << theirs_.ends << ' ' << theirs_.in_time;
    Features::save(p, *this, "state", s.str());  // if it can't be saved, it still works until the power goes
}

void GoodnightLight::forget(Platform &p, Brain &) {
    *this = GoodnightLight();
    Features::remove(p, *this, "state");
}

// ---- This end ----

bool GoodnightLight::bedtime(Brain &b) const {
    return b.hour() >= DisplayPolicy::EVENING || (b.hour() >= 0 && b.hour() < BEDTIME_ENDS);
}

bool GoodnightLight::pull(Brain &b) {
    if (!bedtime(b) || b.ringing() != Ringing::No) return false;
    b.sleep_now();
    // Pulled again the same night, it only dims the screen. Taking the light
    // away has to be meant, so that is somewhere else.
    if (!given() && b.pal.link.pairing().ready()) pulled_at_ = b.now();
    return true;
}

void GoodnightLight::take_back(Platform &p) {
    pulled_at_ = -1;
    if (!mine_.said) return;
    if (told_) mine_.back = unsent_ = true;
    else { mine_ = {}; unsent_ = false; }  // it never left
    save(p);
}

bool GoodnightLight::on_the_way(Brain &b) const {
    for (const Message &m : b.pal.link.outbox())
        if (m.kind == Kind::App && m.body.rfind("gnight\n", 0) == 0) return true;
    return false;
}

// One at a time, and always the latest. So if the other clock is off for a
// week, one old goodnight waits for it, not seven.
void GoodnightLight::send(Platform &p, Brain &b, int64_t now) {
    if (!unsent_ || now < retry_at_) return;
    retry_at_ = now + RETRY_MS;
    if (on_the_way(b)) return;
    const std::string text = "1 " + std::to_string(mine_.said) + " " + std::to_string(mine_.back ? 0 : mine_.ends);
    if (b.features.send(p, b, *this, text) != Sent::Ok) return;
    unsent_ = false;
    told_ = !mine_.back;
    if (mine_.back) mine_ = {};
    save(p);
}

// ---- The other end ----

void GoodnightLight::hear(Platform &p, Brain &b, const std::string &payload, int64_t) {
    std::istringstream s(payload);
    int version;
    int64_t said, ends;
    if (!(s >> version >> said >> ends) || version < 1 || said <= 0) return;  // a later version may add more after these
    if (ends == 0) theirs_ = {};
    else if (ends > said && ends <= said + LONGEST_S) theirs_ = {said, ends, false};
    else return;
    look_at_the_time(p, b);
    save(p);
}

// Decides which lights are still up. Nothing is decided without the time.
void GoodnightLight::look_at_the_time(Platform &p, Brain &b) {
    const int64_t now = b.utc();
    lit_ = false;
    if (!now) return;
    bool changed = false;
    const bool ahead = theirs_.said > now + AHEAD_S;
    if (ahead && b.clock.source() == ClockKeeper::Source::Internet) {
        theirs_ = {};  // their clock was wrong. Don't let it turn up on some later night
        changed = true;
    } else if (theirs_.said && !ahead) {
        const int64_t here = next_morning(theirs_.said), over = std::max(here, theirs_.ends);
        const int64_t touched = now - (b.now() - b.last_touch()) / 1000;
        const bool seen = touched >= over && b.ringing() == Ringing::No;
        if (now >= over && (!theirs_.in_time || seen || now >= here + LINGER_S)) {
            theirs_ = {};
            changed = true;
        } else {
            if (!theirs_.in_time) theirs_.in_time = changed = true;
            const bool night_here = b.hour() >= DisplayPolicy::EVENING || b.hour() < DisplayPolicy::NIGHT_END;
            lit_ = now < theirs_.ends || now >= over || night_here;
        }
    }
    // Ours is only ever drawn beside theirs, so it stays as long as theirs does.
    if (mine_.said && (now >= mine_.ends + (lit_ ? LINGER_S : 0) || mine_.said > now + LONGEST_S)) {
        mine_ = {};
        unsent_ = told_ = false;  // too late to be worth sending
        changed = true;
    }
    if (changed) save(p);
}

void GoodnightLight::tick(Platform &p, Brain &b, int64_t now) {
    if (undoing()) {
        const bool rang = b.ringing() != Ringing::No;  // that counts as a touch, but nobody touched it
        if (!rang && b.last_touch() > pulled_at_) {
            pulled_at_ = -1;
            undone_++;
        } else if (b.utc() && (rang || now - pulled_at_ >= UNDO_MS)) {
            pulled_at_ = -1;
            mine_ = {b.utc(), next_morning(b.utc()), false};
            unsent_ = true;
            retry_at_ = 0;
            save(p);
        }
    }
    if (now - looked_ >= 1000 || now < looked_) {
        looked_ = now;
        look_at_the_time(p, b);
    }
    send(p, b, now);
}

// For scripts: pull, back, hear 1 SAID ENDS, or theirs N for a light from N minutes ago.
std::string GoodnightLight::debug(Platform &p, Brain &b, const std::string &cmd) {
    std::istringstream s(cmd);
    std::string word;
    s >> word;
    if (word == "pull") pull(b);
    if (word == "back") take_back(p);
    if (word == "hear") { std::string rest; std::getline(s >> std::ws, rest); hear(p, b, rest, 0); }
    if (word == "theirs") {
        int minutes = 0;
        s >> minutes;
        const int64_t said = b.utc() - minutes * 60;
        hear(p, b, "1 " + std::to_string(said) + " " + std::to_string(next_morning(said)), said);
    }
    return std::string("given=") + (given() ? "1" : "0") + " undoing=" + (undoing() ? "1" : "0") + " waiting=" + (waiting(b) ? "1" : "0") +
           " lit=" + (lit_ ? "1" : "0") + " both=" + (both() ? "1" : "0");
}
