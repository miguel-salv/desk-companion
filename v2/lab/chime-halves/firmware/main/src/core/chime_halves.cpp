#include "chime_halves.h"
#include <algorithm>
#include <cstdlib>
#include <sstream>
#include "brain.h"
#include "dates.h"

static bool real(int a, int b) { return a >= 0 && a < ChimeHalves::HEIGHTS && b >= 0 && b < ChimeHalves::HEIGHTS; }

// ---- The notes ----

// Five notes to the octave, so any four sound well together. It starts on the
// sixth of the scale, which leaves out the low note that clock tower tunes need.
int ChimeHalves::hz(int height) {
    static const int notes[HEIGHTS] = {494, 587, 659, 740, 880, 988, 1175, 1319};
    return notes[std::clamp(height, 0, HEIGHTS - 1)];
}

// Something new every day. The first half wanders, the second comes to rest
// on one of the scale's quieter notes.
ChimeHalves::Half ChimeHalves::kirby(int half) const {
    static const int rests[3] = {1, 4, 6};
    const int day = std::max(0, today_), step = 1 + day / 2 % 3;
    if (half == 0) {
        const int from = day * 3 % HEIGHTS;
        return {from, from + step < HEIGHTS && day % 5 < 3 ? from + step : from >= step ? from - step : from + step};
    }
    const int to = rests[day % 3];
    return {to + step < HEIGHTS && day % 5 > 1 ? to + step : to >= step ? to - step : to + step, to};
}

int ChimeHalves::first_of_mine(Brain &b) const {
    const Pairing &p = b.pal.link.pairing();
    return p.ready() && !p.first() ? HALF : 0;
}

ChimeHalves::Whose ChimeHalves::whose(Brain &b, int note) const {
    if (note / HALF == first_of_mine(b) / HALF) return Whose::Mine;
    return theirs_ == NOBODY ? Whose::Kirby : Whose::Theirs;
}

bool ChimeHalves::waiting(Brain &b) const {
    return b.pal.link.pairing().ready() && mine_ != NOBODY && (mine_ != told_ || on_the_way(b));
}

std::array<int, ChimeHalves::NOTES> ChimeHalves::tune(Brain &b) const {
    std::array<int, NOTES> all;
    for (int half = 0; half < NOTES / HALF; half++) {
        const Half &chosen = whose(b, half * HALF) == Whose::Mine ? mine_ : theirs_;
        const Half h = chosen == NOBODY ? kirby(half) : chosen;
        for (int i = 0; i < HALF; i++) all[half * HALF + i] = h[i];
    }
    return all;
}

void ChimeHalves::move(Platform &p, Brain &b, int note, int height) {
    if (note < 0 || note >= NOTES || height < 0 || height >= HEIGHTS || whose(b, note) != Whose::Mine) return;
    const int from = first_of_mine(b);
    const auto now = tune(b);
    if (now[note] == height && chosen()) return;  // keeping what Kirby picked is a choice too
    mine_ = {now[from], now[from + 1]};  // from now on both are ours, not Kirby's
    mine_[note - from] = height;
    changed(p);
}

bool ChimeHalves::fresh(Brain &b, int note) const {
    return whose(b, note) == Whose::Theirs && fresh_ >> (note % HALF) & 1;
}

void ChimeHalves::heard(Platform &p) {
    if (!fresh_) return;
    fresh_ = 0;
    changed(p);
}

// ---- When it rings ----

void ChimeHalves::set_on(Platform &p, On on) {
    if (on == On::NotToday && !today_) on = On::No;  // which day is today?
    on_ = on != On::No;
    off_day_ = on == On::NotToday ? today_ : 0;
    changed(p);
}
void ChimeHalves::set_hours(Platform &p, uint32_t hours) { hours_ = hours & ALL_HOURS; changed(p); }
void ChimeHalves::set_loudness(Platform &p, int loudness) { loudness_ = std::clamp(loudness, 0, 2); changed(p); }

std::string ChimeHalves::next(Brain &b) const {
    if (on() == On::No) return "SWITCHED\nOFF";
    if (!hours_) return "NO HOURS\nCHOSEN";
    if (b.hour() < 0) return "NO TIME\nYET";
    if (on() == On::NotToday) return "BACK\nTOMORROW";
    for (int h = b.hour() + 1; h <= LAST_HOUR; h++)
        if (rings_at(h)) return "NEXT AT\n" + std::to_string(h % 12 ? h % 12 : 12) + (h < 12 ? " AM" : " PM");
    return "NEXT ONE\nTOMORROW";
}

// True once, as the clock passes a local hour. Both the time and the local
// offset must have run on normally since the last look, or it isn't passing.
bool ChimeHalves::passed_the_hour(Brain &b, int64_t now) {
    const int64_t was_utc = seen_utc_, was_ms = seen_ms_;
    const long was_offset = seen_offset_;
    struct tm t;
    if (!b.clock.local(now, t)) {
        seen_utc_ = 0;
        today_ = 0;
        return false;
    }
    const int64_t utc = b.clock.utc(now);
    today_ = day_number(t);
    const int64_t local = (int64_t)today_ * 86400 + t.tm_hour * 3600 + t.tm_min * 60 + t.tm_sec;
    seen_utc_ = utc;
    seen_ms_ = now;
    seen_offset_ = (long)(local - utc);
    if (!was_utc) return false;
    if (seen_offset_ != was_offset) {
        last_hour_ = 0;  // the same hour may come round again
        return false;
    }
    const int64_t by = utc - was_utc, real_ms = now - was_ms;
    if (by < 0 || by > LATE_S * 2 || std::abs(by * 1000 - real_ms) > LATE_S * 1000) return false;
    const int64_t hour = local / 3600;
    if (hour == (local - by) / 3600 || local % 3600 > LATE_S || hour == last_hour_) return false;
    last_hour_ = hour;  // so a small correction backwards can't ring it twice
    return true;
}

void ChimeHalves::tick(Platform &p, Brain &b, int64_t now) {
    if (passed_the_hour(b, now) && on() == On::Yes && rings_at(b.hour()) && !b.quiet() && b.ringing() == Ringing::No &&
        !b.timer.running() && !held_ && !b.is_feature_busy() && b.game.state != StarCatch::State::Playing) rung_++;

    if (save_at_ >= 0 && now >= save_at_) {
        saved_ = save(p);
        save_at_ = saved_ ? -1 : now + DISK_RETRY_MS;
    }
    // Only what is safely saved is sent, so a power cut can't leave the other
    // clock with notes that this one has forgotten. One message waits at most.
    if (save_at_ >= 0 || mine_ == NOBODY || mine_ == told_ || now < send_at_ || on_the_way(b)) return;
    send_at_ = now + RETRY_MS;
    std::string s;
    for (int n : {mine_[0], mine_[1], theirs_[0], theirs_[1]}) s += (s.empty() ? "" : " ") + std::to_string(n);
    if (b.features.send(p, b, *this, s) != Sent::Ok) return;
    told_ = mine_;
    save_at_ = now;
}

// ---- Between the clocks ----

bool ChimeHalves::on_the_way(Brain &b) const {
    for (const Message &m : b.pal.link.outbox())
        if (m.kind == Kind::App && m.body.rfind("chime\n", 0) == 0) return true;
    return false;
}

// "mine mine yours yours". The second pair is our half as they have it, so
// that if a message was ever lost, ours is sent again.
void ChimeHalves::hear(Platform &p, Brain &b, const std::string &payload, int64_t) {
    std::istringstream in(payload);
    int a, c, ours, ours_too;
    if (!(in >> a >> c) || !real(a, c)) return;
    const Half now = {a, c}, was = theirs_;
    if (now != was) {
        for (int i = 0; i < HALF; i++) if (now[i] != was[i]) fresh_ |= 1 << i;
        theirs_ = now;
        changed(p, 0);
    }
    if (in >> ours >> ours_too && !on_the_way(b)) {
        const Half told = real(ours, ours_too) ? Half{ours, ours_too} : NOBODY;
        if (told != told_) { told_ = told; changed(p, 0); }
    }
}

// Our half and our hours are our own, so they stay. The new other clock is told.
void ChimeHalves::forget(Platform &p, Brain &) {
    if (theirs_ == NOBODY && told_ == NOBODY) return;
    theirs_ = told_ = NOBODY;
    fresh_ = 0;
    changed(p, 0);
}

// ---- Saving ----

void ChimeHalves::changed(Platform &p, int64_t wait) { save_at_ = p.nowMs() + wait; }

bool ChimeHalves::save(Platform &p) {
    std::ostringstream s;
    s << 1;  // the layout
    for (int n : {mine_[0], mine_[1], theirs_[0], theirs_[1], told_[0], told_[1], fresh_, (int)hours_, loudness_, (int)on_, off_day_}) s << ' ' << n;
    return Features::save(p, *this, "state", s.str());
}

void ChimeHalves::begin(Platform &p, Brain &) {
    std::istringstream s(Features::load(p, *this, "state"));
    int layout, n[11];
    if (!(s >> layout) || layout != 1) return;
    for (int &i : n) if (!(s >> i)) return;
    auto half = [&](int at) { return real(n[at], n[at + 1]) ? Half{n[at], n[at + 1]} : NOBODY; };
    mine_ = half(0);
    theirs_ = half(2);
    told_ = half(4);
    fresh_ = n[6] & 3;
    hours_ = (uint32_t)n[7] & ALL_HOURS;
    loudness_ = std::clamp(n[8], 0, 2);
    on_ = n[9] != 0;
    off_day_ = n[10];
}

// "move 0 5" moves a star, "theirs 3 4" pretends they did, "ring" rings it now.
std::string ChimeHalves::debug(Platform &p, Brain &b, const std::string &cmd) {
    std::istringstream in(cmd);
    std::string word;
    int x = 0, y = 0;
    in >> word >> x >> y;
    if (word == "move") move(p, b, first_of_mine(b) + x, y);
    else if (word == "theirs") hear(p, b, std::to_string(x) + " " + std::to_string(y), b.utc());
    else if (word == "ring") rung_++;
    else if (word == "hours") set_hours(p, (uint32_t)x);
    else if (word == "loud") set_loudness(p, x);
    else if (word == "off") set_on(p, On::No);
    else if (word == "today") set_on(p, On::NotToday);
    else if (word == "on") set_on(p, On::Yes);
    std::string s = "tune=";
    for (int n : tune(b)) s += std::to_string(n);
    return s + " mine_from=" + std::to_string(first_of_mine(b)) + " rung=" + std::to_string(rung_) + " fresh=" + std::to_string(fresh_) +
           " sent=" + std::to_string(mine_ == told_);
}
