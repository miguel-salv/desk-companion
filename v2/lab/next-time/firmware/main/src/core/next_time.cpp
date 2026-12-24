#include "next_time.h"
#include <algorithm>
#include <sstream>
#include "brain.h"
#include "dates.h"

static constexpr int DAY_MIN = 20000, DAY_MAX = 60000;                  // 2024 to 2134
static constexpr int64_t UTC_MIN = 1767225600, UTC_MAX = 4102444800;    // 2026 to 2100
static constexpr int64_t DAY_S = 86400;

const char *next_name(NextKind k) {
    static const char *const names[] = {"CALL", "DATE NIGHT", "VISIT", "TRIP", "BIRTHDAY", "BIG DAY"};
    return names[(int)k];
}
bool next_is_timed(NextKind k) { return k == NextKind::Call || k == NextKind::Night; }

static const char *const WEEK[] = {"SUN", "MON", "TUE", "WED", "THU", "FRI", "SAT"};
static const char *const MONTHS[] = {"JAN", "FEB", "MAR", "APR", "MAY", "JUN", "JUL", "AUG", "SEP", "OCT", "NOV", "DEC"};

static std::string month_day(int day) {
    const NextDate d = next_date(day);
    return std::string(MONTHS[d.month - 1]) + " " + std::to_string(d.day);
}
std::string next_day_name(int day) { return std::string(WEEK[weekday_of(day)]) + " " + month_day(day); }
std::string next_clock_name(int m) {
    char s[16];
    snprintf(s, sizeof s, "%d:%02d %s", m / 60 % 12 ? m / 60 % 12 : 12, m % 60, m >= 720 ? "PM" : "AM");
    return s;
}

// ---- Working out what both sides add up to ----

// Neither the order they arrived in nor this clock's time zone may matter here,
// or the two clocks could disagree.
static int64_t order(const NextPlan &p) { return p.all_day ? p.at * DAY_S : p.at; }
static bool gone_everywhere(const NextPlan &p, int64_t utc) { return utc && utc >= (p.all_day ? (p.at + 1) * DAY_S + 12 * 3600 : p.at); }

static NextPlan joined(const NextPlan &a, const NextPlan &b) {  // the same plan, asked for twice
    NextPlan p = a;
    p.made = std::min(a.made, b.made);
    return p;
}

NextTime::Look NextTime::look(const Slot &s, int64_t utc) {
    const Say &a = s.mine, &b = s.theirs;
    const bool mine_last = a.n && a.seen >= b.n, theirs_last = b.n && b.seen >= a.n;
    if (!a.n && !b.n) return {};
    if (mine_last && !theirs_last) return {a.agreed, a.asked, true, false};
    if (theirs_last && !mine_last) return {b.agreed, b.asked, false, false};

    // Both spoke before hearing the other.
    Look l;
    if (a.asked && b.asked) {
        if (a.asked.same(b.asked)) {  // they both want the same, so that's a yes
            l.agreed = joined(a.asked, b.asked);
            return l;
        }
        const bool mine_first = order(a.asked) != order(b.asked) ? order(a.asked) < order(b.asked) : a.asked.all_day;
        const NextPlan &first = mine_first ? a.asked : b.asked;
        l.by_me = mine_first != gone_everywhere(first, utc);  // the sooner one, unless it has been and gone
        l.asked = l.by_me ? a.asked : b.asked;
        l.clash = true;
        if (a.agreed && b.agreed && a.agreed.same(b.agreed)) l.agreed = joined(a.agreed, b.agreed);
    } else if (a.asked || b.asked) {  // asking for something new beats a yes or a no to something old
        const Say &asker = a.asked ? a : b, &other = a.asked ? b : a;
        l.asked = asker.asked;
        l.by_me = a.asked.at != 0;
        if (other.agreed) l.agreed = asker.agreed;
    } else if (a.agreed && b.agreed) {  // calling it off beats keeping it
        l.agreed = a.agreed.same(b.agreed) ? joined(a.agreed, b.agreed) : order(a.agreed) < order(b.agreed) ? a.agreed : b.agreed;
    }
    return l;
}

int64_t NextTime::ends(const NextPlan &p, NextKind kind) const {
    if (p.all_day) return ours_.utc((int)p.at + 1, 0);
    if (kind == NextKind::Call) return p.at + 3600;
    if (kind == NextKind::Night) return p.at + 3 * 3600;
    return std::max(p.at + 3600, ours_.utc(ours_.day(p.at) + 1, 0));
}

bool NextTime::chimes(const NextPlan &plan, const Local &l) const {
    if (plan.all_day) return false;
    return l.chime >= 0 ? l.chime : !DisplayPolicy::night(ours_.minute(plan.at - CHIME_S) / 60);
}

std::vector<NextCard> NextTime::cards(int64_t utc) const {
    std::vector<NextCard> all;
    // Where a plan has got to. False if it is too old to show.
    auto agreed = [&](NextCard &c, const NextPlan &plan, const Local &l, bool late) {
        if (!plan) return false;
        c.plan = plan;
        c.late = late;
        c.chime = chimes(plan, l);
        c.mode = !utc || utc < moment(plan) ? NextCard::Mode::Ahead : utc < ends(plan, c.kind) && !late ? NextCard::Mode::Now : NextCard::Mode::Over;
        return c.mode != NextCard::Mode::Over || (l.away != plan.at && utc < ends(plan, c.kind) + 2 * DAY_S);
    };
    for (int k = 0; k < NEXT_KINDS; k++) {
        NextCard c;
        c.kind = (NextKind)k;
        if (agreed(c, own_[k].plan, own_[k].local, false)) all.push_back(c);

        const Slot &s = slots_[k];
        const Look l = look(s, utc);
        c = {};
        c.shared = true;
        c.kind = (NextKind)k;
        c.on_way = s.mine.n > s.arrived;
        c.clash = l.clash;
        NextCard was = c;
        const bool standing = agreed(was, l.agreed, s.local, s.late);
        if (l.asked && (!utc || utc < too_late(l.asked))) {
            c.mode = l.by_me ? NextCard::Mode::Asked : NextCard::Mode::Ask;
            c.plan = l.asked;
            if (standing && was.mode != NextCard::Mode::Over) c.instead_of = l.agreed;
            all.push_back(c);
        } else if (standing && was.mode != NextCard::Mode::Over) {
            all.push_back(was);
        } else if (l.asked && utc < too_late(l.asked) + DAY_S) {
            c.mode = NextCard::Mode::Passed;
            c.plan = l.asked;
            all.push_back(c);
        } else if (s.off && utc < too_late(s.off)) {
            c.mode = NextCard::Mode::Off;
            c.plan = s.off;
            c.declined = s.declined;
            all.push_back(c);
        } else if (standing) {
            all.push_back(was);
        }
    }
    auto rank = [](const NextCard &c) {
        using M = NextCard::Mode;
        return c.mode == M::Ask ? 0 : c.mode == M::Now ? 1 : c.mode == M::Ahead || c.mode == M::Asked ? 2 : 3;
    };
    std::stable_sort(all.begin(), all.end(), [&](const NextCard &x, const NextCard &y) {
        return rank(x) != rank(y) ? rank(x) < rank(y) : moment(x.plan) < moment(y.plan);
    });
    return all;
}

bool NextTime::find(const NextCard &seen, NextCard &now, int64_t utc) const {
    for (const NextCard &c : cards(utc))
        if (c.shared == seen.shared && c.kind == seen.kind && c.mode == seen.mode && c.plan.same(seen.plan)) { now = c; return true; }
    return false;
}

// ---- Saying something ----

void NextTime::fail(int64_t now) {
    toast_ = "COULD NOT SAVE IT";
    toast_until_ = now + 4000;
}

// Nothing is sent, or shown, unless it was saved first.
bool NextTime::say(Platform &p, int kind, const NextPlan &agreed, const NextPlan &asked) {
    Slot &s = slots_[kind];
    const Slot before = s;
    s.mine = {s.mine.n + 1, s.theirs.n, agreed, asked};
    s.news = News::None;
    s.late = false;
    s.off = {};
    // No need to announce something agreed on the day itself.
    if (agreed && utc_ && ours_.day(moment(agreed)) == ours_.day(utc_) && !next_is_timed((NextKind)kind)) s.local.told = agreed.at;
    if (!save(p)) {
        s = before;
        fail(p.nowMs());
        return false;
    }
    due_ = true;
    opened();  // they have answered, so the banner that asked can go
    version_++;
    return true;
}

bool NextTime::set(Platform &p, Brain &b, bool shared, NextKind kind, NextPlan plan) {
    const int64_t utc = utc_ = b.utc();
    if (!utc || !plan || too_late(plan) <= utc) return false;
    plan.made = utc;
    if (!shared) {
        Own &o = own_[(int)kind];
        const Own before = o;
        if (o.plan && utc < ends(o.plan, kind)) plan.made = o.plan.made;  // moved, so Kirby keeps the ground he has covered
        if (!plan.same(o.plan)) o = {plan, {}};
        if (ours_.day(moment(plan)) == ours_.day(utc) && !next_is_timed(kind)) o.local.told = plan.at;
        if (!save(p)) { o = before; fail(p.nowMs()); return false; }
        version_++;
        return true;
    }
    if (!b.pal.link.pairing().ready()) return false;
    Look l = look(slots_[(int)kind], utc);
    if (l.agreed && ends(l.agreed, kind) <= utc) l.agreed = {};
    const bool open = l.asked && utc < too_late(l.asked);
    if (open && plan.same(l.asked)) return l.by_me || say(p, (int)kind, l.asked, {});  // they had asked for just this
    if (l.agreed && plan.same(l.agreed)) return !open || say(p, (int)kind, l.agreed, {});
    if (l.agreed) plan.made = l.agreed.made;
    return say(p, (int)kind, l.agreed, plan);
}

bool NextTime::yes(Platform &p, Brain &b, const NextCard &seen) {
    NextCard c;
    utc_ = b.utc();
    if (seen.mode != NextCard::Mode::Ask || !utc_ || !find(seen, c, utc_)) return false;
    return say(p, (int)c.kind, c.plan, {});
}
bool NextTime::no(Platform &p, Brain &b, const NextCard &seen) {
    NextCard c;
    utc_ = b.utc();
    if (!seen.shared || !find(seen, c, utc_)) return false;
    return say(p, (int)c.kind, c.instead_of, {});
}
bool NextTime::call_off(Platform &p, Brain &b, const NextCard &seen) {
    NextCard c;
    utc_ = b.utc();
    if (!find(seen, c, utc_)) return false;
    if (c.shared) return say(p, (int)c.kind, {}, {});
    Own &o = own_[(int)c.kind];
    const Own before = o;
    o = {};
    if (!save(p)) { o = before; fail(p.nowMs()); return false; }
    version_++;
    return true;
}
bool NextTime::put_away(Platform &p, const NextCard &seen) {
    if (seen.mode == NextCard::Mode::Off) slots_[(int)seen.kind].off = {};
    else local(seen).away = seen.plan.at;
    version_++;
    return save(p);  // if not, it comes back after a restart, which is no harm
}
bool NextTime::toggle_chime(Platform &p, const NextCard &seen) {
    Local &l = local(seen);
    l.chime = !chimes(seen.plan, l);
    version_++;
    return save(p);
}

// ---- Between the clocks ----

static bool plan_ok(const NextPlan &p) { return p.all_day ? p.at >= DAY_MIN && p.at <= DAY_MAX : p.at >= UTC_MIN && p.at <= UTC_MAX; }
static std::ostream &operator<<(std::ostream &o, const NextPlan &p) { return o << ' ' << p.all_day << ' ' << p.at << ' ' << p.made; }
static std::istream &operator>>(std::istream &i, NextPlan &p) {
    if (i >> p.all_day >> p.at >> p.made && !plan_ok(p)) p = {};
    return i;
}

// Everything, every time. It is under 700 bytes, and then a lost, late or
// repeated one never matters.
//   1 zone
//   kind n heard seen agreed asked       (a plan is: all day? when made)
std::string NextTime::message() const {
    std::ostringstream o;
    o << "1 " << (ours_.known() ? ours_.text() : "-") << '\n';
    for (int k = 0; k < NEXT_KINDS; k++) {
        const Slot &s = slots_[k];
        if (s.mine.n || s.theirs.n) o << k << ' ' << s.mine.n << ' ' << s.theirs.n << ' ' << s.mine.seen << s.mine.agreed << s.mine.asked << '\n';
    }
    return o.str();
}

void NextTime::hear(Platform &p, Brain &b, const std::string &payload, int64_t) {
    const int64_t utc = utc_ = b.utc();
    std::istringstream lines(payload);
    std::string line, zone;
    int format = 0;
    if (!std::getline(lines, line) || !(std::istringstream(line) >> format >> zone) || format < 1) return;
    theirs_.set(zone);  // keeps the old one if this makes no sense
    used_ = true;
    bool stale = false;
    while (std::getline(lines, line)) {
        std::istringstream in(line);
        int k;
        uint32_t heard;
        Say next;
        // A newer version may add to the end of a line, or send kinds we don't have.
        if (!(in >> k >> next.n >> heard >> next.seen >> next.agreed >> next.asked) || k < 0 || k >= NEXT_KINDS || next.n > 1000000000) continue;
        Slot &s = slots_[k];
        stale |= heard < s.mine.n;
        if (next.n <= s.theirs.n) continue;
        const Look was = look(s, utc);
        s.theirs = next;
        const Look is = look(s, utc);
        const bool was_on = was.agreed && (!utc || utc < ends(was.agreed, (NextKind)k));
        s.late = false;
        s.off = {};
        s.news = News::None;
        if (is.clash) {
            s.news = is.by_me ? News::ClashOurs : News::ClashTheirs;
        } else if (is.asked && !is.by_me) {
            if (!was.asked.same(is.asked) || was.by_me) s.news = is.agreed || was.asked ? News::Move : News::Ask;
        } else if (is.agreed && !is.asked && !is.agreed.same(was.agreed)) {
            const bool both = s.mine.asked && s.theirs.asked;
            s.late = utc && ends(is.agreed, (NextKind)k) <= utc;
            s.news = s.late ? News::LateYes : both ? News::Same : News::Yes;
            if (utc && ours_.day(moment(is.agreed)) == ours_.day(utc) && !next_is_timed((NextKind)k)) s.local.told = is.agreed.at;
        } else if (was_on && !is.agreed) {
            s.news = News::Off;
            s.off = was.agreed;
            s.declined = false;
        } else if (was.asked && was.by_me && !is.asked) {
            s.news = News::No;
            if (!is.agreed) s.off = was.asked;
            s.declined = true;
        }
        if (s.off && utc && too_late(s.off) <= utc) { s.off = {}; s.news = News::None; }  // it no longer matters
    }
    if (stale && !on_way(b)) due_ = true;  // they missed something, perhaps in a power cut
    unsaved_ = !save(p);
    version_++;
}

bool NextTime::on_way(Brain &b) {
    for (const Message &m : b.pal.link.outbox()) if (m.kind == Kind::App && m.body.rfind("next\n", 0) == 0) return true;
    return false;
}

void NextTime::forget(Platform &p, Brain &) {
    for (Slot &s : slots_) s = {};
    theirs_ = guess_ = {};
    guess_minutes_ = -9999;
    zone_sent_.clear();
    due_ = posted_ = used_ = false;
    version_++;
    if (!Features::load(p, *this, "dates").empty()) save(p);  // what is only ours stays
}

// ---- Saving ----

bool NextTime::save(Platform &p) {
    std::ostringstream o;
    auto put = [&](const Local &l) { o << ' ' << l.chime << ' ' << l.told << ' ' << l.away; };
    o << "Z " << (theirs_.known() ? theirs_.text() : "-") << ' ' << (zone_sent_.empty() ? "-" : zone_sent_) << '\n';
    for (int k = 0; k < NEXT_KINDS; k++) {
        const Slot &s = slots_[k];
        if (s.mine.n || s.theirs.n) {
            o << "S " << k;
            for (const Say *w : {&s.mine, &s.theirs}) o << ' ' << w->n << ' ' << w->seen << w->agreed << w->asked;
            o << ' ' << s.sent << ' ' << s.arrived << ' ' << (int)s.news << ' ' << s.late << ' ' << s.declined << s.off;
            put(s.local);
            o << '\n';
        }
        if (own_[k].plan) {
            o << "O " << k << own_[k].plan;
            put(own_[k].local);
            o << '\n';
        }
    }
    if (!Features::save(p, *this, "dates", o.str())) return false;
    unsaved_ = false;
    return true;
}

void NextTime::load(Platform &p) {
    std::istringstream lines(Features::load(p, *this, "dates"));
    for (std::string line; std::getline(lines, line);) {
        std::istringstream in(line);
        used_ = true;
        char what;
        int k = -1, news = 0;
        auto get = [&](Local &l) -> bool { return !!(in >> l.chime >> l.told >> l.away); };
        if (!(in >> what)) continue;
        if (what == 'Z') {
            std::string theirs, sent;
            if (in >> theirs >> sent) { theirs_.set(theirs); if (sent != "-") zone_sent_ = sent; }
            continue;
        }
        if (!(in >> k) || k < 0 || k >= NEXT_KINDS) continue;
        if (what == 'O') {
            Own o;
            if (in >> o.plan && get(o.local)) own_[k] = o;
        } else if (what == 'S') {
            Slot s;
            for (Say *w : {&s.mine, &s.theirs}) in >> w->n >> w->seen >> w->agreed >> w->asked;
            if (!(in >> s.sent >> s.arrived >> news >> s.late >> s.declined >> s.off) || !get(s.local)) continue;
            s.news = (News)std::clamp(news, 0, (int)News::Off);
            slots_[k] = s;
            posted_ |= s.sent > s.arrived;
            due_ = true;  // say it again once after a restart, in case something was missed
        }
    }
}

void NextTime::begin(Platform &p, Brain &b) {
    ours_.set(b.settings().timezone);
    load(p);
}

// ---- Over time ----

void NextTime::announce(Brain &b, int64_t now, const std::string &text, Chime chime) {
    toast_ = text;
    toast_until_ = now + TOAST_MS;
    chime_ = chime;
    b.light_up();
    version_++;
}

void NextTime::remind(Platform &p, Brain &b, int64_t now, int64_t utc) {
    for (const NextCard &c : cards(utc)) {
        const NextPlan plan = c.instead_of ? c.instead_of : c.plan;  // still on until they agree to move it
        const bool on = c.mode == NextCard::Mode::Ahead || c.mode == NextCard::Mode::Now || c.instead_of;
        Local &l = local(c);
        if (!on || l.told == plan.at) continue;
        const std::string name = next_name(c.kind);
        if (c.kind == NextKind::Call) {
            // This may come at night, if this clock's owner said so.
            if (!chimes(plan, l) || utc < plan.at - CHIME_S || utc >= plan.at) continue;
            const int minutes = (int)((plan.at - utc + 59) / 60);
            announce(b, now, c.on_way ? "CALL SOON, BUT NOT SENT YET" : "CALL IN " + std::to_string(minutes) + " MIN", Chime::Soon);
        } else {
            if (b.quiet() || ours_.day(moment(plan)) != ours_.day(utc)) continue;
            announce(b, now, name + " IS TODAY!", Chime::Good);
            b.mood.cheer(now);
        }
        l.told = plan.at;
        save(p);
        return;
    }
}

void NextTime::tell(Platform &p, Brain &b, int64_t now, int64_t utc) {
    for (int k = 0; k < NEXT_KINDS; k++) {
        Slot &s = slots_[k];
        if (s.news == News::None) continue;
        const News news = s.news;
        const Look l = look(s, utc);
        const std::string name = next_name((NextKind)k);
        s.news = News::None;
        const bool open = l.asked && utc < too_late(l.asked);
        if (news >= News::Ask && news <= News::ClashOurs && !open) { save(p); continue; }  // the card says it has passed
        switch (news) {
            case News::Ask:
                announce(b, now, name + "? " + day_text(l.asked, utc) + (l.asked.all_day ? "" : " " + next_clock_name(ours_.minute(l.asked.at))), Chime::Ask);
                break;
            case News::Move: announce(b, now, std::string(l.asked.all_day ? "NEW DAY" : "NEW TIME") + " FOR THE " + name + "?", Chime::Ask); break;
            case News::ClashTheirs: announce(b, now, "BOTH ASKED. THEIRS IS SOONER", Chime::Ask); break;
            case News::ClashOurs:   announce(b, now, "BOTH ASKED. YOURS IS SOONER", Chime::Soft); break;
            case News::Yes:         announce(b, now, "THEY SAID YES: " + name, Chime::Good); break;
            case News::LateYes:     announce(b, now, "YES, BUT THE TIME HAS PASSED", Chime::Soft); break;
            case News::Same:        announce(b, now, "YOU BOTH PICKED THE SAME " + std::string(l.agreed.all_day ? "DAY" : "TIME"), Chime::Good); break;
            case News::No:          announce(b, now, l.agreed ? "LET'S KEEP IT AS IT WAS" : name + ": NOT THIS TIME", Chime::Soft); break;
            case News::Off:         announce(b, now, name + " IS OFF FOR NOW", Chime::Soft); break;
            case News::None: break;
        }
        save(p);
        return;
    }
}

// Good for the next few weeks, until the clocks change there.
void NextTime::guess(const TheirStatus &s) {
    if (theirs_.known() || !s.at_utc || guess_minutes_ == s.utc_offset_min) return;
    guess_minutes_ = s.utc_offset_min;
    const int m = std::abs(guess_minutes_);
    guess_.set("<now>" + std::string(guess_minutes_ > 0 ? "-" : "") + std::to_string(m / 60) + ":" + std::to_string(m % 60));
    version_++;
}

void NextTime::tick(Platform &p, Brain &b, int64_t now) {
    if (now < next_tick_) return;
    next_tick_ = now + 250;
    ms_ = now;
    const int64_t utc = utc_ = b.utc();
    if (b.settings().timezone != ours_.text() && ours_.set(b.settings().timezone)) version_++;
    if (toast_until_ >= 0 && now >= toast_until_) {
        toast_until_ = -1;
        toast_.clear();
    }

    const bool waiting = on_way(b);
    if (posted_ && !waiting) {
        posted_ = false;
        for (Slot &s : slots_) s.arrived = s.sent;
        save(p);
        version_++;
    }
    const Link &link = b.pal.link;
    if (link.pairing().ready()) {
        if (used_ && zone_sent_ != ours_.text()) due_ = true;
        guess(b.pal.theirs());
        // One at a time: whatever changes while it waits goes in the next.
        if (due_ && !waiting && now >= retry_at_) {
            retry_at_ = now + 5000;
            if (b.features.send(p, b, *this, message()) == Sent::Ok) {
                due_ = false;
                posted_ = true;
                zone_sent_ = ours_.text();
                for (Slot &s : slots_) s.sent = s.mine.n;
                save(p);
                version_++;
            }
        }
    }
    if (unsaved_ && now >= retry_at_) {
        retry_at_ = now + 30000;
        save(p);
    }
    if (!utc) return;

    // Our yes was still waiting when the time came.
    for (int k = 0; k < NEXT_KINDS; k++) {
        Slot &s = slots_[k];
        if (s.late || s.mine.n <= s.arrived || !s.mine.agreed) continue;
        const Look l = look(s, utc);
        if (!l.agreed.same(s.mine.agreed) || s.mine.agreed.same(s.theirs.agreed) || !l.by_me || utc < ends(l.agreed, (NextKind)k)) continue;
        s.late = true;
        save(p);
        version_++;
    }

    if (!toast_.empty() || b.ringing() != Ringing::No || !b.pal.toast().empty()) return;
    remind(p, b, now, utc);
    const bool busy = b.game.state == StarCatch::State::Playing || b.feature_busy() || b.pal.composing || b.pal.reading() || b.setup.is_open();
    if (toast_.empty() && !b.quiet() && !busy) tell(p, b, now, utc);
}

// ---- Words and numbers for the screen ----

int NextTime::days_to(const NextPlan &p, int64_t utc, const NextZone &where) const {
    return (p.all_day ? (int)p.at : where.day(p.at)) - where.day(utc);
}
int NextTime::days_to(const NextPlan &p, int64_t utc) const { return days_to(p, utc, ours_); }

std::string NextTime::day_text(const NextPlan &p, int64_t utc) const {
    const int day = p.all_day ? (int)p.at : ours_.day(p.at), left = day - ours_.day(utc);
    return left == 0 ? "TODAY" : left == 1 ? "TOMORROW" : left > 1 && left < 7 ? WEEK[weekday_of(day)] : month_day(day);
}

NextTime::Left NextTime::left(const NextPlan &p, int64_t utc) const {
    const int64_t s = moment(p) - utc;
    if (s <= 0) return {p.all_day ? Left::Today : Left::Now, 0};
    const int days = days_to(p, utc);
    if (p.all_day || (s >= NEAR_S && days > 0)) return {Left::Days, days};
    if (s < 3600) return {Left::Minutes, (int)(s + 59) / 60};
    return {Left::Clock, ours_.minute(p.at)};  // later today, or not long after midnight
}

NextTime::Glance NextTime::glance(int64_t utc) const {
    if (!utc) return {};
    Glance g;
    for (const NextCard &c : cards(utc)) {
        if (c.mode == NextCard::Mode::Ask && !g.ask) g = {std::string(next_name(c.kind)) + "?", "REPLY", true};
        const bool ahead = c.mode == NextCard::Mode::Ahead || c.mode == NextCard::Mode::Now;
        if (!ahead && !c.instead_of) continue;
        const NextPlan &p = ahead ? c.plan : c.instead_of;
        if (g.ask && moment(p) - utc >= 3600) continue;  // a question goes first, unless it's nearly time
        const Left l = left(p, utc);
        g = {next_name(c.kind), l.form == Left::Today ? "TODAY" : l.form == Left::Now ? "NOW" : l.form == Left::Clock ? next_clock_name(l.value)
             : l.form == Left::Minutes ? std::to_string(l.value) + " MIN" : l.value == 1 ? "TOMORROW" : std::to_string(l.value) + " DAYS", false};
        break;
    }
    return g;
}

std::string NextTime::news(Brain &b) { return glance(b.utc()).when; }

int NextTime::walked(const NextPlan &p, int64_t utc) const {
    if (!p || !utc || !p.made) return 0;
    const int64_t start = moment(p);
    if (utc >= start) return 1000;
    const int from = ours_.day(p.made), total = (p.all_day ? (int)p.at : ours_.day(p.at)) - from, done = ours_.day(utc) - from;
    const int64_t part = total >= 2 ? (int64_t)done * 1000 / total : start > p.made ? (utc - p.made) * 1000 / (start - p.made) : 0;
    return (int)std::clamp<int64_t>(part, 0, 940);  // the last step is for the moment itself
}

int NextTime::suggest(NextKind kind, int day, int64_t utc) const {
    const int want = kind == NextKind::Call ? 20 * 60 : kind == NextKind::Night ? 19 * 60 : 12 * 60;
    auto up = [](int m) { return m >= 8 * 60 && m < 21 * 60; };
    for (bool both : {true, false}) {
        for (int far = 0; far < 24 * 60; far += 30)
            for (int m : {want - far, want + far}) {
                if (m < 0 || m >= 24 * 60) continue;
                const int64_t at = ours_.utc(day, m);
                if (at < utc + 15 * 60) continue;
                if (both && (!up(m) || (theirs_.known() && !up(theirs_.minute(at))))) continue;
                return m;
            }
    }
    return 23 * 60 + 55;
}

NextPlan NextTime::again(const NextCard &c, int64_t utc) const {
    NextPlan p = c.plan;
    if (!p || !utc) return {};
    if (!p.all_day) {
        const int minute = ours_.minute(p.at);
        int day = ours_.day(p.at);
        do p.at = ours_.utc(day += 7, minute); while (p.at <= utc);
        return p;
    }
    if (c.kind != NextKind::Birthday && c.kind != NextKind::Big) return {};
    NextDate d = next_date((int)p.at);
    do p.at = day_number(++d.year, d.month, d.day); while (p.at <= ours_.day(utc));
    return p;
}

// For scripts and tests: "ask call 3 20:00", "own trip 21", "yes call", "no call", "off call", "ownoff trip", "chime call"
std::string NextTime::debug(Platform &p, Brain &b, const std::string &cmd) {
    std::istringstream in(cmd);
    std::string what, name, time;
    int days = 0, h = 0, m = 0, kind = -1;
    in >> what >> name;
    static const char *const names[] = {"call", "night", "visit", "trip", "birthday", "big"};
    for (int i = 0; i < NEXT_KINDS; i++) if (name == names[i]) kind = i;
    const int64_t utc = b.utc();
    bool ok = true;
    if (kind >= 0) {
        if (what == "ask" || what == "own") {
            in >> days >> time;
            NextPlan plan{true, ours_.day(utc) + days, 0};
            if (sscanf(time.c_str(), "%d:%d", &h, &m) == 2) plan = {false, ours_.utc((int)plan.at, h * 60 + m), 0};
            ok = set(p, b, what == "ask", (NextKind)kind, plan);
        }
        const bool shared = what.rfind("own", 0) != 0;
        for (const NextCard &c : cards(utc)) {
            if ((int)c.kind != kind || c.shared != shared) continue;
            if (what == "yes") ok = yes(p, b, c);
            else if (what == "no") ok = no(p, b, c);
            else if (what == "off" || what == "ownoff") ok = call_off(p, b, c);
            else if (what == "chime") ok = toggle_chime(p, c);
            break;
        }
    }
    static const char *const modes[] = {"ask", "asked", "ahead", "now", "passed", "off", "over"};
    std::string s = ok ? "" : "REFUSED ";
    for (const NextCard &c : cards(utc)) {
        s += std::string(c.shared ? "" : "own ") + next_name(c.kind) + "=" + modes[(int)c.mode] + " " + day_text(c.plan, utc);
        if (!c.plan.all_day) s += " " + next_clock_name(ours_.minute(c.plan.at));
        s += std::string(c.instead_of ? " (moving)" : "") + (c.on_way ? " (on its way)" : "") + "; ";
    }
    const Glance g = glance(utc);
    return s + "glance='" + g.what + " " + g.when + "' toast='" + toast_ + "'";
}
