#include "it_came_back.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <sstream>
#include "brain.h"
#include "doodle.h"
#include "voice.h"

static constexpr size_t MAX_GONE = 200;

// ---- Small sums ----

static uint64_t mix(uint64_t x) {  // splitmix64: spreads any number evenly
    x += 0x9E3779B97F4A7C15ull;
    x = (x ^ (x >> 30)) * 0xBF58476D1CE4E5B9ull;
    x = (x ^ (x >> 27)) * 0x94D049BB133111EBull;
    return x ^ (x >> 31);
}
static uint64_t hash(const std::string &s) {
    uint64_t h = 1469598103934665603ull;
    for (char c : s) h = (h ^ (uint8_t)c) * 1099511628211ull;
    h = mix(h);
    return h ? h : 1;
}
static std::string hex(uint64_t id) {
    char s[20];
    snprintf(s, sizeof s, "%016llx", (unsigned long long)id);
    return s;
}
static uint64_t unhex(const std::string &s) { return strtoull(s.c_str(), nullptr, 16); }
static std::string piece_name(uint64_t id, int part) { return hex(id) + "." + std::to_string(part); }
static bool can_be_kept(Kind k) { return k == Kind::Note || k == Kind::Doodle || k == Kind::Voice; }

// ---- Saving: one list of everything, and a file for each piece ----

const ItCameBack::Item *ItCameBack::find(uint64_t id) const {
    for (const Item &i : items_) if (id && i.id == id) return &i;
    return nullptr;
}

bool ItCameBack::save(Platform &p) {
    std::ostringstream s;
    s << "s " << paused_ << ' ' << opened_ << ' ' << tell_plan_;
    for (const Choice &c : {plan_, heard_, here_}) s << ' ' << c.week << ' ' << hex(c.id);
    s << '\n';
    for (const Item &i : items_)
        s << "m " << hex(i.id) << ' ' << (int)i.kind << ' ' << i.mine << ' ' << i.sent << ' ' << i.kept << ' ' << i.last << ' ' << i.bytes
          << ' ' << (int)i.parts << ' ' << (int)i.have << ' ' << (int)i.shared << ' ' << (i.asleep | i.unwanted << 1 | i.old << 2 | i.doomed << 3) << '\n';
    for (const Gone &g : gone_) s << "g " << hex(g.id) << ' ' << g.both << ' ' << g.tell << '\n';
    version_++;
    dirty_ = !Features::save(p, *this, "box", s.str());  // if so, tick() tries again
    return !dirty_;
}

void ItCameBack::load(Platform &p) {
    std::istringstream all(Features::load(p, *this, "box"));
    for (std::string line; std::getline(all, line);) {
        std::istringstream in(line);
        std::string what, id;
        in >> what;
        if (what == "s") {
            in >> paused_ >> opened_ >> tell_plan_;
            for (Choice *c : {&plan_, &heard_, &here_}) { in >> c->week >> id; c->id = unhex(id); }
        } else if (what == "m") {
            Item i;
            int kind, parts, have, shared, flags;
            if (!(in >> id >> kind >> i.mine >> i.sent >> i.kept >> i.last >> i.bytes >> parts >> have >> shared >> flags)) continue;
            i.id = unhex(id);
            i.kind = (Kind)kind;
            if (!i.id || !can_be_kept(i.kind) || parts < 1 || parts > (int)MAX_PARTS || find(i.id)) continue;
            i.parts = (uint8_t)parts;
            i.have = (uint8_t)std::clamp(have, 0, parts);
            i.shared = (uint8_t)std::clamp(shared, 0, parts);
            i.asleep = flags & 1; i.unwanted = flags & 2; i.old = flags & 4; i.doomed = flags & 8;
            items_.push_back(i);
        } else if (what == "g") {
            Gone g;
            if (in >> id >> g.both >> g.tell && (g.id = unhex(id))) gone_.push_back(g);
        }
    }
}

void ItCameBack::remove_pieces(Platform &p, uint64_t id, int parts) {
    for (int i = 0; i < parts; i++) Features::remove(p, *this, piece_name(id, i));
}

void ItCameBack::drop(Platform &p, uint64_t id) {
    const Item *i = find(id);
    if (!i) return;
    const int parts = i->parts;
    items_.erase(items_.begin() + (i - items_.data()));
    for (Choice *c : {&plan_, &heard_, &here_}) if (c->id == id) c->id = 0;
    remove_pieces(p, id, parts);
}

std::string ItCameBack::body(Platform &p, const Item &i) const {
    std::string all;
    for (int n = 0; n < i.parts; n++) all += Features::load(p, *this, piece_name(i.id, n));
    return all.size() == i.bytes ? all : "";
}

void ItCameBack::begin(Platform &p, Brain &) {
    *this = ItCameBack();  // "Try again" can start it a second time
    load(p);
    // The power went while pieces were being copied. The message is still in the inbox.
    std::istringstream half(Features::load(p, *this, "copying"));
    std::string id;
    int parts;
    if (half >> id >> parts) {
        if (!find(unhex(id))) remove_pieces(p, unhex(id), std::clamp(parts, 0, (int)MAX_PARTS));
        Features::remove(p, *this, "copying");
    }
}

// ---- Keeping ----

// Worked out from the message, so keeping it twice is keeping it once.
uint64_t ItCameBack::reading_id(Brain &b) {
    const Message *m = b.pal.reading();
    return m && can_be_kept(m->kind) ? hash(b.pal.link.pairing().my_box() + ":" + std::to_string(m->number)) : 0;
}

ItCameBack::Result ItCameBack::keep(Platform &p, Brain &b) {
    const Message *m = b.pal.reading();
    const uint64_t id = reading_id(b);
    return id ? keep(p, id, m->kind, m->kind == Kind::Voice ? b.pal.voice() : m->body, m->sent_utc, b.utc()) : Result::Nothing;
}

ItCameBack::Result ItCameBack::keep(Platform &p, uint64_t id, Kind kind, const std::string &data, int64_t sent, int64_t utc) {
    if (has(id)) return Result::Kept;
    if (!id || !can_be_kept(kind) || data.empty() || data.size() > PIECE * MAX_PARTS) return Result::Nothing;
    if (kind == Kind::Doodle && !Doodle().decode(data)) return Result::Nothing;  // it can't be shown now, so not later either
    if (find(id)) drop(p, id);
    const size_t voices = (size_t)std::count_if(items_.begin(), items_.end(), [](const Item &i) { return i.kind == Kind::Voice; });
    if (items_.size() >= MAX_KEPT || (kind == Kind::Voice && voices >= MAX_VOICES)) return Result::Full;

    Item i;
    i.id = id; i.kind = kind; i.sent = sent; i.kept = utc;
    i.bytes = (uint32_t)data.size();
    i.parts = i.have = (uint8_t)((data.size() + PIECE - 1) / PIECE);
    bool ok = i.parts == 1 || Features::save(p, *this, "copying", hex(id) + " " + std::to_string(i.parts));
    for (int n = 0; ok && n < i.parts; n++) ok = Features::save(p, *this, piece_name(id, n), data.substr(n * PIECE, PIECE));
    if (ok) {
        const std::vector<Gone> were = gone_;
        gone_.erase(std::remove_if(gone_.begin(), gone_.end(), [&](const Gone &g) { return g.id == id; }), gone_.end());
        items_.push_back(i);
        ok = save(p);
        if (!ok) { items_.pop_back(); gone_ = were; }
    }
    if (!ok) remove_pieces(p, id, i.parts);
    if (i.parts > 1) Features::remove(p, *this, "copying");
    return ok ? Result::Kept : Result::NotSaved;
}

void ItCameBack::take_out(Platform &p, Brain &b) {
    const uint64_t id = reading_id(b);
    const Item *i = find(id);
    if (!i) return;
    if (i->shared) return let_go(p, id, false);
    drop(p, id);  // nobody else has seen it, so there is nothing to remember
    save(p);
}

// ---- The box ----

std::vector<uint64_t> ItCameBack::box() const {
    std::vector<const Item *> all;
    for (const Item &i : items_) if (i.whole() && !i.old && !i.doomed) all.push_back(&i);
    std::sort(all.begin(), all.end(), [](const Item *a, const Item *b) {
        const int64_t x = a->sent ? a->sent : a->kept, y = b->sent ? b->sent : b->kept;
        return x != y ? x > y : a->id > b->id;
    });
    std::vector<uint64_t> ids;
    for (const Item *i : all) ids.push_back(i->id);
    return ids;
}

bool ItCameBack::none_yet() const {
    return !here_.id && std::none_of(items_.begin(), items_.end(), [](const Item &i) { return i.last; });
}

void ItCameBack::let_go(Platform &p, uint64_t id, bool both) {
    const Item *i = find(id);
    if (!i) return;
    const int parts = i->parts;
    gone_.push_back({id, both, !i->old});  // remembered, so that a copy arriving late can't bring it back
    while (gone_.size() > MAX_GONE) gone_.erase(gone_.begin());
    items_.erase(items_.begin() + (i - items_.data()));
    for (Choice *c : {&plan_, &heard_, &here_}) if (c->id == id) c->id = 0;  // and nothing takes its place this week
    save(p);
    remove_pieces(p, id, parts);  // even if the list couldn't be saved. It then has nothing to show
}

// ---- After pairing again ----

void ItCameBack::forget(Platform &p, Brain &) {
    if (items_.empty() && gone_.empty()) { *this = ItCameBack(); return; }
    // Perhaps one clock was wiped, or perhaps this is someone else. So nothing
    // is deleted, sent or shown until its owner says which.
    for (size_t n = items_.size(); n--;) if (!items_[n].whole()) drop(p, items_[n].id);
    for (Item &i : items_) { i.old = true; i.shared = 0; }
    for (Gone &g : gone_) g.tell = false;
    plan_ = heard_ = here_ = {};
    tell_plan_ = false;
    wanted_.clear();
    save(p);
}
int ItCameBack::from_before() const {
    return (int)std::count_if(items_.begin(), items_.end(), [](const Item &i) { return i.old && !i.doomed; });
}
void ItCameBack::same_person(Platform &p) {
    for (Item &i : items_) if (!i.doomed) i.old = false;
    save(p);
}
void ItCameBack::someone_new(Platform &p) {
    for (Item &i : items_) if (i.old) i.doomed = true;
    save(p);
}

// ---- Choosing ----

// The mailbox names are worked out from the pairing code, so both clocks can
// start from the same one.
uint64_t ItCameBack::seed(Brain &b) {
    const Pairing &pair = b.pal.link.pairing();
    return pair.ready() ? hash((pair.first() ? pair.my_box() : pair.their_box()) + ":back") : 0;
}
bool ItCameBack::nothing_this_week(uint64_t seed, int32_t week) { return mix(seed + (uint64_t)week * 2) % 4 == 0; }
// One to six days in, so there is always a day for the clocks to agree, and
// the gap from one to the next is anything from 2 to 12 days.
int64_t ItCameBack::due(uint64_t seed, int32_t week) {
    return week * WEEK_S + (int64_t)(1 + mix(seed + (uint64_t)week * 2 + 1) % 6) * DAY_S + DAY_S / 2;
}

// Each gets a score for the week, and the highest wins. If one box has a few
// more things than the other, they still nearly always agree.
uint64_t ItCameBack::pick(uint64_t seed, int32_t week) const {
    uint64_t best = 0, id = 0;
    for (const Item &i : items_) {
        if (!ready(i) || !i.kept || i.kept + OLD_ENOUGH_S > week * WEEK_S) continue;
        if (i.last && i.last <= week + 1 && week - i.last < REST_WEEKS) continue;  // later than next week: the clock was wrong
        const int64_t days = (due(seed, week) - (i.sent ? i.sent : i.kept)) / DAY_S;
        const bool a_year = days >= 362 && (days % 365 <= 3 || days % 365 >= 362);
        const uint64_t score = mix(i.id ^ mix(seed + (uint64_t)week)) >> 1 | (uint64_t)a_year << 63;
        if (score >= best) { best = score; id = i.id; }
    }
    return id;
}

void ItCameBack::plan(Platform &p, Brain &b, int64_t utc) {
    const uint64_t s = seed(b);
    const int32_t week = (int32_t)(utc / WEEK_S);
    bool changed = false;
    auto arrive = [&] {
        if (!plan_.id || here_.week == plan_.week || utc < due(s, plan_.week) || utc >= due(s, plan_.week) + STAYS_S) return;
        const Item *i = find(plan_.id);
        if (i && !body(p, *i).empty()) {
            here_ = plan_;
            opened_ = false;
        } else {
            drop(p, plan_.id);  // damaged, so there is nothing to show
        }
        changed = true;
    };
    arrive();  // last week's first, if the clock was off when it was due
    if (plan_.week != week) {
        plan_ = {week, nothing_this_week(s, week) ? 0 : pick(s, week)};
        const Item *theirs = heard_.week == week ? find(heard_.id) : nullptr;
        if (theirs && ready(*theirs) && !only_here(plan_.id)) plan_.id = theirs->id;
        if (Item *i = change(plan_.id)) i->last = week;
        tell_plan_ = plan_.id && !only_here(plan_.id);
        changed = true;
        arrive();
    }
    if (here_.id && (utc >= due(s, here_.week) + STAYS_S || utc < here_.week * WEEK_S)) {
        here_.id = 0;
        changed = true;
    }
    if (changed) save(p);
}

const ItCameBack::Item *ItCameBack::star(Brain &b) const {
    return paused_ || opened_ || b.quiet() || b.features.off() ? nullptr : find(here_.id);
}
void ItCameBack::opened(Platform &p) {
    opened_ = true;
    save(p);
}
std::string ItCameBack::news(Brain &b) { return from_before() ? "A QUESTION" : star(b) ? "ONE IS BACK" : ""; }

// ---- Between the clocks ----
//
//   C id part parts kind mine sent kept last bytes, then the piece itself
//   P week id   what this clock chose for that week
//   G id both   let go of, here (0) or on both clocks (1)
//   W id        send that one again: it isn't here

void ItCameBack::talk(Platform &p, Brain &b) {
    // One at a time, and only when nothing else is waiting. So a year of kept
    // things being sent again never holds up a note.
    if (!b.pal.link.pairing().ready() || !b.pal.link.outbox().empty()) return;
    auto say = [&](const std::string &text) { return b.features.send(p, b, *this, text) == Sent::Ok; };
    for (Gone &g : gone_) {
        if (!g.tell) continue;
        if (say("G " + hex(g.id) + (g.both ? " 1" : " 0"))) { g.tell = false; save(p); }
        return;
    }
    if (!wanted_.empty()) {
        if (say("W " + hex(wanted_.back()))) wanted_.pop_back();
        return;
    }
    for (Item &i : items_) {
        if (!ready(i) || i.unwanted || i.shared >= i.parts || !i.kept) continue;
        // Not while it is still in the inbox, so a mistaken tap can be undone.
        bool unread = false;
        for (const Message &m : b.pal.link.inbox()) unread |= hash(b.pal.link.pairing().my_box() + ":" + std::to_string(m.number)) == i.id;
        if (unread) continue;
        const std::string data = Features::load(p, *this, piece_name(i.id, i.shared));
        if (data.empty()) { drop(p, i.id); save(p); return; }  // damaged
        std::ostringstream s;
        s << "C " << hex(i.id) << ' ' << (int)i.shared << ' ' << (int)i.parts << ' ' << (int)i.kind << ' ' << !i.mine << ' ' << i.sent
          << ' ' << i.kept << ' ' << i.last << ' ' << i.bytes << '\n' << data;
        if (say(s.str())) { i.shared++; save(p); }
        return;
    }
    // After the copies, so it is never about something they don't have yet.
    if (tell_plan_ && (!plan_.id || say("P " + std::to_string(plan_.week) + " " + hex(plan_.id)))) { tell_plan_ = false; save(p); }
}

void ItCameBack::hear(Platform &p, Brain &b, const std::string &payload, int64_t) {
    const size_t end = std::min(payload.find('\n'), payload.size());
    std::istringstream in(payload.substr(0, end));
    std::string what, id;
    in >> what;
    if (what == "C") return hear_copy(p, b, in, end < payload.size() ? payload.substr(end + 1) : "");
    if (what == "P") {
        int32_t week;
        if (in >> week >> id) hear_choice(p, b, week, unhex(id));
        return;
    }
    if (what != "G" && what != "W") return;  // from newer firmware
    int both = 0;
    in >> id >> both;
    Item *i = change(unhex(id));
    if (!i) return;
    if (what == "W") {
        if (i->old) return;
        i->shared = 0;
        i->unwanted = false;
    } else if (!i->whole()) {
        drop(p, i->id);
    } else {
        i->unwanted = true;
        if (both) {
            // Theirs to put to sleep, but not theirs to delete.
            i->asleep = true;
            for (Choice *c : {&plan_, &heard_, &here_}) if (c->id == i->id) c->id = 0;
        }
    }
    save(p);
}

void ItCameBack::hear_copy(Platform &p, Brain &b, std::istringstream &in, const std::string &data) {
    std::string id;
    int part, parts, kind;
    Item n;
    if (!(in >> id >> part >> parts >> kind >> n.mine >> n.sent >> n.kept >> n.last >> n.bytes)) return;
    n.id = unhex(id);
    n.kind = (Kind)kind;
    if (!n.id || !can_be_kept(n.kind) || parts < 1 || parts > (int)MAX_PARTS || part < 0 || part >= parts || !n.bytes) return;
    if (((size_t)n.bytes + PIECE - 1) / PIECE != (size_t)parts) return;
    if (data.size() != (part + 1 < parts ? PIECE : n.bytes - (parts - 1) * PIECE)) return;
    for (Gone &g : gone_) {
        if (g.id != n.id) continue;
        if (!g.tell && part == 0) { g.tell = true; save(p); }  // they may not know
        return;
    }
    Item *i = change(n.id);
    if (i && i->whole()) {
        // Both had it all along, which also settles who this is.
        if (i->doomed || part) return;
        i->old = i->unwanted = false;
        i->shared = i->parts;
        save(p);
        return;
    }
    if (part == 0) {
        if (!i) {
            const size_t voices = (size_t)std::count_if(items_.begin(), items_.end(), [](const Item &x) { return x.kind == Kind::Voice; });
            if (items_.size() >= MAX_KEPT + SPARE || (n.kind == Kind::Voice && voices >= MAX_VOICES + SPARE_VOICES)) return;  // still safe on theirs
            const int64_t utc = b.utc();
            if (utc && n.kept > utc + DAY_S) n.kept = utc;
            if (utc && n.last > utc / WEEK_S + 1) n.last = 0;
            n.parts = (uint8_t)parts;
            n.shared = n.parts;
            items_.push_back(n);
            i = &items_.back();
        }
        i->have = 0;
    }
    if (!i || part < i->have) return;  // a repeat
    if (part > i->have || !Features::save(p, *this, piece_name(n.id, part), data)) drop(p, n.id);  // asked for again when it is next chosen
    else i->have++;
    save(p);
}

void ItCameBack::hear_choice(Platform &p, Brain &b, int32_t week, uint64_t id) {
    for (const Gone &g : gone_) if (g.id == id) return;
    const int32_t current = b.utc() ? (int32_t)(b.utc() / WEEK_S) : plan_.week;
    if (!id || week < 1 || (current && week > current + 1)) return;  // their clock is wrong
    Item *i = change(id);
    if (!i || !i->whole()) {
        if (i) { drop(p, id); save(p); }
        if (items_.size() < MAX_KEPT + SPARE && wanted_.size() < 4 && !std::count(wanted_.begin(), wanted_.end(), id)) wanted_.push_back(id);
        return;
    }
    if (!ready(*i)) return;
    if (i->last > week + 1 || i->last < week) i->last = week;
    // If they differ, the clock that made the pairing code decides. Never
    // swap one that has already arrived, or one that is only kept here: it
    // would lose every time, and never come back.
    if (only_here(plan_.id) && week == plan_.week) return (void)save(p);
    if (!b.pal.link.pairing().first() || !plan_.id) {
        if (week == plan_.week && here_.week != week) plan_.id = id;
        else if (week > plan_.week) heard_ = {week, id};
    }
    save(p);
}

// ---- Every so often ----

void ItCameBack::tick(Platform &p, Brain &b, int64_t now) {
    if (now < look_at_) return;
    look_at_ = now + 1000;
    if (dirty_ && now >= retry_at_) { retry_at_ = now + 30000; save(p); }
    const auto doomed = std::find_if(items_.begin(), items_.end(), [](const Item &i) { return i.doomed; });
    if (doomed != items_.end()) {
        drop(p, doomed->id);
        if (std::none_of(items_.begin(), items_.end(), [](const Item &i) { return i.doomed; })) save(p);
        return;
    }
    const int64_t utc = b.utc();
    if (utc && !items_.empty()) {  // an unused box never writes anything
        bool changed = false;
        for (Item &i : items_) {
            const bool ahead = i.kept > utc + DAY_S && b.clock.source() == ClockKeeper::Source::Internet;
            if (i.kept && !ahead) continue;
            i.kept = utc;  // kept before the time was known, or while it was wrong
            changed = true;
        }
        if (changed) save(p);
        plan(p, b, utc);
    }
    talk(p, b);
}

// ---- Words ----

static bool date_of(const ItCameBack::Item &i, struct tm &t) {
    const time_t at = (time_t)(i.sent ? i.sent : i.kept);
    return at && localtime_r(&at, &t);
}
std::string ItCameBack::when(const Item &i, int64_t utc) {
    static const char *const days[] = {"SUNDAY", "MONDAY", "TUESDAY", "WEDNESDAY", "THURSDAY", "FRIDAY", "SATURDAY"};
    static const char *const months[] = {"JANUARY", "FEBRUARY", "MARCH", "APRIL", "MAY", "JUNE", "JULY", "AUGUST", "SEPTEMBER",
                                         "OCTOBER", "NOVEMBER", "DECEMBER"};
    struct tm t;
    if (!date_of(i, t)) return "A WHILE AGO";
    const int64_t age = utc ? (utc - (i.sent ? i.sent : i.kept)) / DAY_S : 0;
    if (age >= 362 && age <= 368) return "A YEAR AGO THIS WEEK";
    return std::string("A ") + days[t.tm_wday] + " IN " + months[t.tm_mon];
}
std::string ItCameBack::year(const Item &i, int64_t utc) {
    struct tm t;
    const int64_t age = (utc - (i.sent ? i.sent : i.kept)) / DAY_S;
    return utc && age > 300 && (age < 362 || age > 368) && date_of(i, t) ? std::to_string(t.tm_year + 1900) : "";
}
std::string ItCameBack::short_date(const Item &i) {
    static const char *const months[] = {"JAN", "FEB", "MAR", "APR", "MAY", "JUN", "JUL", "AUG", "SEP", "OCT", "NOV", "DEC"};
    struct tm t;
    return date_of(i, t) ? std::string(months[t.tm_mon]) + " " + std::to_string(t.tm_mday) : "";
}

// ---- For scripts and tests ----

static std::string sample_doodle() {  // a sun over two hills
    Doodle d;
    auto curve = [&](int colour, float cx, float cy, float rx, float ry, float from, float to) {
        for (int n = 0; n <= 40; n++) {
            const float a = from + (to - from) * n / 40;
            const int x = (int)(cx + rx * cosf(a)), y = (int)(cy + ry * sinf(a));
            if (n) d.extend(x, y);
            else d.start(colour, x, y);
        }
    };
    curve(2, 330, 80, 38, 38, 0, 6.29f);
    for (int n = 0; n < 8; n++) {
        const float a = n * 0.785f;
        d.start(2, (int)(330 + 52 * cosf(a)), (int)(80 + 52 * sinf(a)));
        d.extend((int)(330 + 70 * cosf(a)), (int)(80 + 70 * sinf(a)));
    }
    curve(4, 130, 250, 150, 110, 3.14f, 6.28f);
    curve(4, 350, 260, 140, 70, 3.14f, 6.28f);
    curve(1, 130, 118, 10, 10, 1.57f, 5.5f);
    curve(0, 210, 60, 30, 12, 3.14f, 6.28f);
    return d.encode();
}
static std::string sample_voice(int ms) {
    Voice v((size_t)VOICE_RATE * ms / 1000);
    for (size_t i = 0; i < v.size(); i++) {
        const float t = (float)i / VOICE_RATE;
        v[i] = (int16_t)(9000 * sinf(t * 1200 + 3 * sinf(t * 9)) * fabsf(sinf(t * 5)));
    }
    return voice_pack(v);
}

std::string ItCameBack::debug(Platform &p, Brain &b, const std::string &cmd) {
    std::istringstream in(cmd);
    std::string what, kind, text;
    in >> what;
    if (what == "add") {  // add DAYS_AGO note|doodle|voice words
        int days = 0;
        in >> days >> kind;
        std::getline(in >> std::ws, text);
        const Kind k = kind == "doodle" ? Kind::Doodle : kind == "voice" ? Kind::Voice : Kind::Note;
        const std::string data = k == Kind::Doodle ? sample_doodle() : k == Kind::Voice ? sample_voice(4000) : text.empty() ? "SEE YOU SOON" : text;
        const int64_t at = b.utc() - days * DAY_S;
        if (keep(p, hash(cmd + std::to_string(items_.size())), k, data, at, at) != Result::Kept) return "not kept";
        items_.back().mine = items_.size() % 2;
        save(p);
    } else if (what == "star") {  // the newest of these comes back now, or the Nth
        size_t n = 0;
        in >> n;
        const std::vector<uint64_t> all = box();
        if (n >= all.size() || !b.utc()) return "nothing to bring back";
        here_ = plan_ = {(int32_t)(b.utc() / WEEK_S), all[n]};
        opened_ = false;
        save(p);
    } else if (what == "keep") {
        const Result r = keep(p, b);
        return r == Result::Kept ? "kept" : r == Result::Full ? "full" : r == Result::NotSaved ? "not saved" : "nothing to keep";
    } else if (what == "before") {
        forget(p, b);
    }
    return "kept=" + std::to_string(box().size()) + " before=" + std::to_string(from_before()) + " planned=" + (plan_.id ? "yes" : "no") +
           " star=" + (star(b) ? "yes" : "no");
}
