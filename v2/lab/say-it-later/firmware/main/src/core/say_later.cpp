#include "say_later.h"
#include <algorithm>
#include <ctime>
#include <sstream>
#include "brain.h"
#include "dates.h"
#include "voice.h"

using Item = SayLater::Item;
static constexpr int NIGHT_OWN_MIN = 30;  // your own may speak at night, if it is about this late at most
static constexpr size_t REMEMBER = 24, IN_FLIGHT = 3;
static constexpr int64_t ANSWER_MS = 5 * 60 * 1000;

static bool night_at(int32_t when) { return DisplayPolicy::night(when / 60 % 24); }
static std::string clean(std::string s) {
    s = s.substr(0, SayLater::WORDS_MAX);
    for (char &c : s) if (c < 32 || c > 126) c = '?';
    return s;
}

// ---- Times ----

int32_t SayLater::wall(Brain &b) {
    struct tm t;
    return b.local_time(t) ? day_number(t) * DAY_MIN + t.tm_hour * 60 + t.tm_min : -1;
}
int32_t SayLater::their_wall(Brain &b) const {
    const int64_t utc = b.utc();
    return !utc ? -1 : offset_known_ ? (int32_t)(utc / 60 + their_offset_) : wall(b);
}

std::string SayLater::time_text(int32_t when) {
    const int h = when / 60 % 24;
    char s[12];
    snprintf(s, sizeof s, "%d:%02d %s", h % 12 ? h % 12 : 12, (int)(when % 60), h >= 12 ? "PM" : "AM");
    return s;
}
std::string SayLater::day_text(int32_t when, int32_t now) {
    static const char *const week[] = {"SUN", "MON", "TUE", "WED", "THU", "FRI", "SAT"};
    static const char *const months[] = {"JAN", "FEB", "MAR", "APR", "MAY", "JUN", "JUL", "AUG", "SEP", "OCT", "NOV", "DEC"};
    const int day = when / DAY_MIN, today = now / DAY_MIN;
    if (now >= 0 && day == today) return "TODAY";
    if (now >= 0 && day == today + 1) return "TOMORROW";
    if (now >= 0 && day == today - 1) return "YESTERDAY";
    const time_t t = (time_t)day * 86400;
    struct tm d;
    gmtime_r(&t, &d);
    return std::string(week[weekday_of(day)]) + " " + months[d.tm_mon] + " " + std::to_string(d.tm_mday);
}

// At most 29 letters fit across the screen.
std::string SayLater::hint(Brain &b, int32_t when, bool for_them) const {
    const int32_t now = for_them ? their_wall(b) : wall(b), left = when - now;
    std::string day = day_text(when, now);
    if (for_them) {
        if (night_at(when)) return "NIGHT THERE: OPENS AFTER 7 AM";
        if (!offset_known_) return day + ", BY THEIR CLOCK";
        const int32_t apart = now - wall(b);
        if (abs(apart) < 5) return day + ", FOR THEM";
        if (day.size() > 8) day = day.substr(4);  // the weekday is in the row below
        return day + " THERE, " + time_text(when - apart) + " HERE";
    }
    if (night_at(when)) return "IT WILL SPEAK, EVEN AT NIGHT";
    if (left < 60) return day + ", IN " + std::to_string(left) + " MIN";
    if (left < 2 * DAY_MIN) return day + ", IN " + std::to_string(left / 60) + " HR" + (left % 60 ? " " + std::to_string(left % 60) + " MIN" : "");
    return day + ", IN " + std::to_string(when / DAY_MIN - now / DAY_MIN) + " DAYS";
}

// ---- What is kept ----

const Item *SayLater::find(uint32_t id, Way way) const {
    for (const Item &i : items_) if (i.id == id && i.way == way) return &i;
    return nullptr;
}
Item *SayLater::get(uint32_t id, Way way) { return const_cast<Item *>(find(id, way)); }

std::string SayLater::piece(const Item &i, int n) {
    return std::string(i.way == Way::Theirs ? "t" : "m") + std::to_string(i.id) + "-" + std::to_string(n);
}
void SayLater::throw_away(const Item &i) {
    if (i.parts) rubbish_.push_back({piece(i, 0), i.parts});
}
// The list forgets it first, and remembers what is left to tidy. So a power cut
// can leave neither a silent entry nor a stray sound.
bool SayLater::remove(Platform &p, uint32_t id, Way way) {
    for (auto i = items_.begin(); i != items_.end(); ++i) {
        if (i->id != id || i->way != way) continue;
        throw_away(*i);
        items_.erase(i);
        return save(p);
    }
    return false;
}

bool SayLater::full() const {
    size_t n = 0;
    for (const Item &i : items_) n += i.way != Way::Theirs;
    return n >= MAX_KEPT;
}

std::vector<Item> SayLater::in_order(Brain &b) const {
    std::vector<Item> all = items_;
    std::sort(all.begin(), all.end(), [&](const Item &x, const Item &y) {
        const bool dx = due(b, x), dy = due(b, y);
        if (dx != dy) return dx;
        return x.when != y.when ? x.when < y.when : x.id < y.id;
    });
    return all;
}

std::string SayLater::voice(Platform &p, const Item &i) const {
    std::string all;
    for (int n = 0; n < i.parts; n++) {
        const std::string part = Features::load(p, *this, piece(i, n));
        if (part.empty()) return "";
        all += part;
    }
    return all;
}

bool SayLater::save(Platform &p) {
    std::ostringstream s;
    s << "1 " << next_id_ << ' ' << aloud_ << ' ' << offset_known_ << ' ' << their_offset_ << '\n';
    for (const Item &i : items_)
        s << "I " << (int)i.way << ' ' << i.id << ' ' << i.when << ' ' << i.parts << ' ' << i.ms << ' ' << i.calls << ' ' << i.opened << ' '
          << i.have << ' ' << i.sent << ' ' << (int)i.post << ' ' << i.words << '\n';
    for (const Rubbish &r : rubbish_) s << "R " << r.parts << ' ' << r.name << '\n';
    for (const std::string &l : to_say_) s << "S " << l << '\n';
    for (uint32_t id : finished_) s << "F " << id << '\n';
    return Features::save(p, *this, "list", s.str());
}

void SayLater::begin(Platform &p, Brain &) {
    *this = SayLater();
    called_at_ = ready_at_ = p.nowMs();
    std::istringstream all(Features::load(p, *this, "list"));
    std::string line;
    std::getline(all, line);
    std::istringstream first(line);
    int version = 0;
    if (!(first >> version >> next_id_ >> aloud_ >> offset_known_ >> their_offset_) || version != 1) {
        *this = SayLater();
        called_at_ = ready_at_ = p.nowMs();
        // Not from 1, in case the other clock remembers an earlier list.
        uint8_t r[4];
        p.randomBytes(r, sizeof r);
        next_id_ = 1 + ((uint32_t)r[0] << 16 | (uint32_t)r[1] << 8 | r[2]) % 9000000;
        return;
    }
    while (std::getline(all, line)) {
        std::istringstream s(line.substr(std::min<size_t>(2, line.size())));
        if (line[0] == 'I') {
            Item i;
            int way, post;
            if (!(s >> way >> i.id >> i.when >> i.parts >> i.ms >> i.calls >> i.opened >> i.have >> i.sent >> post)) continue;
            if (way < 0 || way > 2 || post < 0 || post > 3 || i.when < 0 || i.parts < 0 || i.parts > PARTS_MAX || items_.size() >= MAX_KEPT + MAX_PARCELS) continue;
            i.way = (Way)way;
            i.post = (Post)post;
            s.get();
            std::getline(s, i.words);
            i.words = clean(i.words);
            items_.push_back(i);
        } else if (line[0] == 'R') {
            Rubbish r;
            if (s >> r.parts >> r.name && r.parts > 0 && r.parts <= PARTS_MAX) rubbish_.push_back(r);
        } else if (line[0] == 'S' && line.size() > 2) {
            to_say_.push_back(line.substr(2));
        } else if (line[0] == 'F') {
            uint32_t id;
            if (s >> id) finished_.push_back(id);
        }
    }
}

void SayLater::forget(Platform &p, Brain &) {
    const bool shared = !items_.empty() || !to_say_.empty() || !finished_.empty();
    for (size_t i = 0; i < items_.size();) {
        if (items_[i].way == Way::Mine) { i++; continue; }
        throw_away(items_[i]);
        items_.erase(items_.begin() + (long)i);
    }
    if (saving_ && new_.way == Way::Sent) {
        throw_away(new_);
        saving_ = false;
        problem_ = "THE CLOCKS WERE PAIRED AFRESH";
    }
    to_say_.clear();
    finished_.clear();
    offset_known_ = false;
    notice.clear();
    if (shared) save(p);
}

// ---- Keeping something new ----

void SayLater::keep(Brain &b, const std::string &packed, int ms, const std::string &words, int32_t when, bool for_them) {
    if (saving_) return;
    const int32_t now = for_them ? their_wall(b) : wall(b);
    problem_ = now < 0 ? "THE TIME ISN'T KNOWN YET" : when <= now ? "THAT TIME HAS JUST GONE"
             : full() ? "12 IS THE MOST. DELETE ONE" : for_them && !b.pal.link.pairing().ready() ? "PAIR THE TWO CLOCKS FIRST"
             : packed.empty() && words.empty() ? "THERE IS NOTHING TO KEEP" : packed.size() > PIECE * PARTS_MAX ? "THAT IS TOO LONG" : "";
    if (!problem_.empty()) return;
    new_ = Item();
    new_.id = next_id_;
    new_.way = for_them ? Way::Sent : Way::Mine;
    new_.when = when;
    new_.parts = (int)((packed.size() + PIECE - 1) / PIECE);
    new_.have = (1 << new_.parts) - 1;
    new_.ms = ms;
    new_.words = clean(words);
    new_sound_ = packed;
    new_part_ = 0;
    saving_ = true;
}

// The sound goes first and the list last, so it is either all kept or not at all.
void SayLater::save_new(Platform &p, Brain &) {
    bool ok = true;
    if (new_part_ < new_.parts) {
        ok = Features::save(p, *this, piece(new_, new_part_), new_sound_.substr((size_t)new_part_ * PIECE, PIECE));
        if (ok) { new_part_++; return; }
    } else {
        next_id_++;
        items_.push_back(new_);
        if (!(ok = save(p))) {
            items_.pop_back();
            next_id_--;
        }
    }
    saving_ = false;
    new_sound_ = std::string();
    if (ok) return;
    throw_away(new_);
    problem_ = "THERE IS NO ROOM TO SAVE IT";
}

bool SayLater::move(Platform &p, Brain &b, const Item &which, int32_t when) {
    Item *i = get(which.id, which.way);
    const int32_t now = which.way == Way::Sent ? their_wall(b) : wall(b);
    problem_ = !i ? "THAT ONE HAS GONE" : now < 0 ? "THE TIME ISN'T KNOWN YET" : when <= now ? "THAT TIME HAS JUST GONE" : "";
    if (!problem_.empty()) return false;
    if (i->post == Post::TakingBack) { problem_ = "IT IS BEING TAKEN BACK"; return false; }
    const Item was = *i;
    i->when = when;
    i->calls = 0;
    if (i->post == Post::NoRoom) { i->post = Post::Sending; i->sent = 0; }
    const std::vector<std::string> lines = to_say_;
    if (i->way == Way::Sent && i->sent) {
        unsay(i->id);
        to_say_.push_back("M " + std::to_string(i->id) + " " + std::to_string(when));
    }
    if (save(p)) return true;
    *i = was;
    to_say_ = lines;
    problem_ = "THERE IS NO ROOM TO SAVE IT";
    return false;
}

void SayLater::drop(Platform &p, Brain &, const Item &which) {
    Item *i = get(which.id, which.way);
    if (!i || (i->way == Way::Theirs && !i->opened)) return;
    if (i->way == Way::Theirs) return got_it(p, which);
    // One that hasn't set off, or was refused, is only here.
    if (i->way == Way::Mine || !i->sent || i->post == Post::NoRoom) { remove(p, i->id, i->way); return; }
    if (i->post == Post::TakingBack) return;
    i->post = Post::TakingBack;
    unsay(i->id);
    say(p, "X " + std::to_string(i->id));
}

void SayLater::try_again(Platform &p, const Item &which) {
    Item *i = get(which.id, which.way);
    if (!i || i->post != Post::NoRoom) return;
    i->post = Post::Sending;
    i->sent = 0;
    save(p);
}

// ---- Its time comes ----

bool SayLater::due(Brain &b, const Item &i) const {
    if (i.way == Way::Sent) return false;
    if (i.calls) return true;  // the clock may go back an hour, but it has already called
    const int32_t now = wall(b);
    if (now < i.when) return false;
    // A parcel that isn't all here waits, but not for ever.
    return i.way == Way::Mine || i.whole() || now - i.when > DAY_MIN;
}

std::vector<Item> SayLater::to_hear(Brain &b) const {
    std::vector<Item> all;
    for (const Item &i : in_order(b)) if (due(b, i)) all.push_back(i);
    return all;
}

void SayLater::call_out(Platform &p, Brain &b, int64_t now) {
    const bool ringing = b.ringing() != Ringing::No;
    // Cut short by the alarm or timer: that one didn't count.
    if (calling_ && ringing && now - called_at_ < 20000) {
        if (Item *i = get(call_.id, call_.way)) { i->calls = std::max(1, i->calls) - 1; save(p); }
        called_at_ = -APART_MS;
    }
    if (ringing || now - called_at_ >= 20000) calling_ = false;

    if (ringing || hold_ || saving_ || b.feature_busy() || b.pal.composing || b.game.state == StarCatch::State::Playing || b.setup.in_use(now)) {
        ready_at_ = now + BREATH_MS;
        return;
    }
    const int32_t wall_now = wall(b);
    if (wall_now < 0 || now < ready_at_ || now - called_at_ < APART_MS) return;

    for (Item &i : items_) {
        const int late = wall_now - i.when;
        if (i.calls >= 2 || !due(b, i)) continue;
        if (i.calls == 1 && now - called_at_ < AGAIN_MS) continue;
        // At night, only what someone here asked to hear at night.
        if (b.quiet() && !(i.own() && night_at(i.when) && late <= NIGHT_OWN_MIN)) continue;
        const bool old = late > LATE_MIN;
        i.calls = old ? 2 : i.calls + 1;
        // Several left from while the clock was off make one sound, not five.
        if (old) for (Item &j : items_) if (due(b, j) && wall_now - j.when > LATE_MIN) j.calls = 2;
        call_ = {call_.count + 1, i.id, i.way, aloud_, aloud_ && !old && i.own()};
        called_at_ = now;
        calling_ = true;
        save(p);
        b.light_up();
        return;
    }
}

void SayLater::open(Platform &p, const Item &which) {
    Item *i = get(which.id, which.way);
    if (!i || i->opened) return;
    i->opened = true;
    i->calls = 2;
    save(p);
}
void SayLater::not_now(Platform &p, const Item &which) {
    Item *i = get(which.id, which.way);
    if (!i || i->calls >= 2) return;
    i->calls = 2;
    save(p);
}
void SayLater::got_it(Platform &p, const Item &which) {
    if (which.way == Way::Theirs) {
        finished_.push_back(which.id);
        if (finished_.size() > REMEMBER) finished_.erase(finished_.begin());
    }
    calling_ = false;
    remove(p, which.id, which.way);
}
void SayLater::next_week(Platform &p, Brain &b, const Item &which) {
    int32_t when = which.when;
    do when += 7 * DAY_MIN; while (when <= wall(b));
    calling_ = false;
    move(p, b, which, when);
}

// ---- To the other clock ----
//
// "1V id part\n" and then sound, or "1\n" and then lines:
//   P id when parts ms words   a parcel. Its parts follow
//   M id when                  open it then instead
//   X id                       take it back
//   G id / N id                got all of it / no room for it
//   B id / L id                taken back / too late, its time had come
// All of these can be repeated without harm.

void SayLater::say(Platform &p, const std::string &line) {
    if (std::find(to_say_.begin(), to_say_.end(), line) == to_say_.end()) to_say_.push_back(line);
    save(p);
}
void SayLater::unsay(uint32_t id) {  // a newer wish replaces it
    const std::string move = "M " + std::to_string(id) + " ";
    to_say_.erase(std::remove_if(to_say_.begin(), to_say_.end(), [&](const std::string &l) { return l.rfind(move, 0) == 0; }), to_say_.end());
}

void SayLater::post(Platform &p, Brain &b, int64_t now) {
    if (now < retry_at_ || !b.pal.link.pairing().ready()) return;
    // Only a few at a time wait in the link, so there is room there for notes.
    size_t flying = 0;
    for (const Message &m : b.pal.link.outbox()) flying += m.kind == Kind::App && m.body.rfind("later\n", 0) == 0;
    if (flying >= IN_FLIGHT) return;
    auto send = [&](const std::string &payload) {
        if (b.features.send(p, b, *this, payload) == Sent::Ok) return true;
        retry_at_ = now + 5000;
        return false;
    };
    if (!to_say_.empty()) {
        std::string all = "1";
        size_t n = 0;
        while (n < to_say_.size() && all.size() + to_say_[n].size() < 4000) all += "\n" + to_say_[n++];
        if (!send(all)) return;
        to_say_.erase(to_say_.begin(), to_say_.begin() + (long)n);
        save(p);
        return;
    }
    bool waiting = false;
    for (Item &i : items_) {
        if (i.way != Way::Sent || i.post != Post::Sending) continue;
        const std::string id = std::to_string(i.id);
        if (i.sent == 0) {
            // Marked as gone first. If the power goes now it is sent again, but
            // it can never have gone without this clock knowing to take it back.
            i.sent = 1;
            if (save(p) && send("1\nP " + id + " " + std::to_string(i.when) + " " + std::to_string(i.parts) + " " + std::to_string(i.ms) + " " + i.words)) return;
            i.sent = 0;
            retry_at_ = now + 5000;
            return;
        }
        if (i.sent <= i.parts) {
            const int n = i.sent - 1;
            const std::string part = Features::load(p, *this, piece(i, n));
            if (part.empty()) {  // the storage lost it
                notice = "ONE OF YOURS COULDN'T BE SENT";
                i.post = Post::TakingBack;
                return say(p, "X " + id);
            }
            if (!send("1V " + id + " " + std::to_string(n) + "\n" + part)) return;
            if (++i.sent > i.parts) save(p);
            return;
        }
        waiting = true;
    }
    // They have every part but haven't said so. Something was lost when the
    // power went, so send it again. Less and less often, in case they can't.
    if (!waiting || flying) { unanswered_since_ = -1; return; }
    if (unanswered_since_ < 0) unanswered_since_ = now;
    if (now - unanswered_since_ < ANSWER_MS << std::min(resends_, 6)) return;
    unanswered_since_ = -1;
    resends_++;
    for (Item &i : items_) if (i.way == Way::Sent && i.post == Post::Sending) i.sent = 0;
}

void SayLater::hear(Platform &p, Brain &b, const std::string &payload, int64_t) {
    if (payload.rfind("1V ", 0) == 0) return hear_part(p, payload);
    if (payload.rfind("1\n", 0) != 0) return;  // from a newer version
    std::istringstream all(payload.substr(2));
    for (std::string line; std::getline(all, line);) hear_line(p, b, line);
}

void SayLater::arrived(Platform &p, Item &i) { if (i.whole()) say(p, "G " + std::to_string(i.id)); else save(p); }

void SayLater::hear_part(Platform &p, const std::string &payload) {
    const size_t end = payload.find('\n');
    if (end == std::string::npos) return;
    std::istringstream s(payload.substr(3, end - 3));
    uint32_t id;
    int n;
    if (!(s >> id >> n)) return;
    Item *i = get(id, Way::Theirs);
    if (!i || n < 0 || n >= i->parts || i->have >> n & 1 || end + 1 >= payload.size() || payload.size() - end - 1 > PIECE) return;
    if (!Features::save(p, *this, piece(*i, n), payload.substr(end + 1))) {
        remove(p, id, Way::Theirs);
        say(p, "N " + std::to_string(id));
        return;
    }
    i->have |= 1 << n;
    arrived(p, *i);
}

void SayLater::hear_line(Platform &p, Brain &b, const std::string &line) {
    std::istringstream s(line);
    char what = 0;
    uint32_t id = 0;
    if (!(s >> what >> id)) return;
    const std::string name = std::to_string(id);
    const bool finished = std::find(finished_.begin(), finished_.end(), id) != finished_.end();
    if (what == 'P') {
        Item i;
        if (!(s >> i.when >> i.parts >> i.ms) || i.when < 0 || i.parts < 0 || i.parts > PARTS_MAX) return;
        s.get();
        std::getline(s, i.words);
        i.words = clean(i.words);
        if (!i.parts && i.words.empty()) return;
        if (finished) return say(p, "G " + name);
        if (Item *known = get(id, Way::Theirs)) {
            if (!known->opened && !due(b, *known)) known->when = i.when;
            return arrived(p, *known);
        }
        size_t parcels = 0;
        for (const Item &j : items_) parcels += j.way == Way::Theirs;
        if (parcels >= MAX_PARCELS) return say(p, "N " + name);
        i.id = id;
        i.way = Way::Theirs;
        items_.push_back(i);
        if (save(p)) return i.whole() ? say(p, "G " + name) : (void)0;
        items_.pop_back();
        return say(p, "N " + name);
    }
    if (what == 'M' || what == 'X') {
        Item *i = get(id, Way::Theirs);
        int32_t when = 0;
        if (what == 'M' && (!(s >> when) || when < 0)) return;
        if (i ? i->opened || due(b, *i) : finished) return say(p, "L " + name);
        if (what == 'X') {
            remove(p, id, Way::Theirs);
            return say(p, "B " + name);
        }
        if (!i) return;
        i->when = when;
        save(p);
        return;
    }
    // Answers about one of ours.
    Item *i = get(id, Way::Sent);
    if (!i) return;
    if (what == 'G' && i->post == Post::Sending) {
        i->post = Post::There;
        resends_ = 0;
        throw_away(*i);  // they have the sound now
        i->parts = 0;
        save(p);
    } else if (what == 'N' && i->post == Post::Sending) {
        i->post = Post::NoRoom;
        notice = "NO ROOM THERE FOR ONE";
        save(p);
    } else if (what == 'B' || what == 'L') {
        notice = what == 'B' ? "TAKEN BACK, UNOPENED" : "TOO LATE. ITS TIME HAD COME";
        remove(p, id, Way::Sent);
    }
}

// ---- Every tick ----

void SayLater::tick(Platform &p, Brain &b, int64_t now) {
    if (!rubbish_.empty()) {  // forgotten in the list at the next save. Doing it twice is harmless
        Rubbish &r = rubbish_.back();
        Features::remove(p, *this, r.name.substr(0, r.name.rfind('-') + 1) + std::to_string(--r.parts));
        if (r.parts <= 0) rubbish_.pop_back();
        return;
    }
    if (saving_) return save_new(p, b);
    const TheirStatus &them = b.pal.theirs();
    if (them.at_utc && (!offset_known_ || them.utc_offset_min != their_offset_)) {
        offset_known_ = true;
        their_offset_ = them.utc_offset_min;
        if (!items_.empty()) save(p);  // otherwise the next save will do
    }
    post(p, b, now);
    // Nothing more to say about one that has reached them and whose time has come.
    const int32_t there = their_wall(b);
    for (const Item &i : items_) {
        if (i.way != Way::Sent || i.post != Post::There || there < i.when) continue;
        remove(p, i.id, Way::Sent);
        break;
    }
    call_out(p, b, now);
}

std::string SayLater::news(Brain &b) {  // asked for on every loop, so no copying
    const int32_t now = wall(b);
    const Item *next = nullptr;
    int n = 0;
    for (const Item &i : items_) {
        if (i.way == Way::Sent) continue;
        if (due(b, i)) n++;
        else if (!next || i.when < next->when) next = &i;
    }
    if (n) return std::to_string(n) + " TO HEAR";
    if (!next || now < 0) return "";
    const std::string day = day_text(next->when, now);
    return "NEXT " + (day == "TODAY" ? time_text(next->when) : day);
}

// "add 90 WORDS" and "send 90 WORDS" are that many minutes from now. "hum 90"
// and "humto 90" do the same with 10 seconds of made-up voice.
std::string SayLater::debug(Platform &p, Brain &b, const std::string &cmd) {
    std::istringstream s(cmd);
    std::string what, words;
    int minutes = 0;
    s >> what;
    if ((what == "add" || what == "send") && s >> minutes) {
        std::getline(s >> std::ws, words);
        keep(b, "", 0, words, (what == "send" ? their_wall(b) : wall(b)) + minutes, what == "send");
        if (saving_) save_new(p, b);
        return problem_.empty() ? "kept" : problem_;
    }
    if ((what == "hum" || what == "humto") && s >> minutes) {
        Voice v((size_t)VOICE_RATE * 10);
        for (int i = 0; i < (int)v.size(); i++) v[(size_t)i] = (int16_t)((i % 60 - 30) * (i / 90 % 40 - 20) * 30);
        keep(b, voice_pack(v), 10000, "", (what == "humto" ? their_wall(b) : wall(b)) + minutes, what == "humto");
        return problem_.empty() ? "keeping" : problem_;
    }
    if (what == "open" && !to_hear(b).empty()) open(p, to_hear(b).front());
    if (what == "got" && !to_hear(b).empty()) got_it(p, to_hear(b).front());
    if (what == "silent") set_aloud(p, false);
    std::string all = std::to_string(call_.count) + " calls";
    if (!notice.empty()) all += " '" + notice + "'";
    for (const Item &i : in_order(b))
        all += " [" + std::string(i.way == Way::Mine ? "mine " : i.way == Way::Theirs ? "theirs " : "sent ") + day_text(i.when, wall(b)) + " " + time_text(i.when) +
               (i.parts ? " voice" : "") + " '" + i.words + "' calls=" + std::to_string(i.calls) + (due(b, i) ? " DUE" : "") + (i.way == Way::Sent ? " post=" + std::to_string((int)i.post) : "") + "]";
    return all;
}
