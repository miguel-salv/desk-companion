#include "odd_star.h"
#include <algorithm>
#include <cstdlib>
#include <sstream>
#include "brain.h"
#include "dates.h"

// Where there is empty sky on each page: clear of digits, words, buttons, clouds
// and Kirby. Check it with "oddcheck" in the simulator after moving anything.
const OddZone ODD_ZONES[] = {
    {0, 20, 44, 78, 122}, {0, 20, 144, 100, 196}, {0, 366, 144, 462, 196}, {0, 402, 104, 462, 144},
    {1, 20, 64, 118, 112}, {1, 372, 44, 460, 112}, {1, 392, 160, 460, 228}, {1, 20, 164, 76, 232},
    {2, 24, 45, 456, 45},
    {3, 20, 44, 132, 150}, {3, 350, 44, 460, 176}, {3, 20, 164, 84, 236},
    {4, 20, 44, 76, 130}, {4, 398, 44, 460, 130},
    {5, 24, 200, 456, 276},
    {6, 352, 196, 456, 230}, {6, 26, 46, 30, 232}, {6, 448, 46, 456, 190}, {6, 26, 264, 46, 292}, {6, 434, 264, 454, 292},
    {7, 24, 24, 330, 24}, {7, 290, 60, 292, 290},
    {8, 24, 40, 84, 232}, {8, 396, 48, 456, 232},
    {9, 350, 258, 462, 258},
    {10, 24, 44, 456, 44},
    {11, 24, 24, 456, 296},
};
const int ODD_ZONE_COUNT = sizeof ODD_ZONES / sizeof *ODD_ZONES;

bool odd_nearest(int page, int &x, int &y) {
    int best = -1, bx = 0, by = 0;
    x = std::clamp(x, 0, 479);
    y = std::clamp(y, 0, 319);
    for (int i = 0; i < ODD_ZONE_COUNT; i++) {
        const OddZone &z = ODD_ZONES[i];
        if (z.page != page) continue;
        const int cx = std::clamp(x, (int)z.x1, (int)z.x2), cy = std::clamp(y, (int)z.y1, (int)z.y2);
        const int far = (cx - x) * (cx - x) + (cy - y) * (cy - y);
        if (best < 0 || far < best) { best = far; bx = cx; by = cy; }
    }
    if (best < 0) return false;
    x = bx;
    y = by;
    return true;
}

static uint32_t mix(uint32_t a, uint32_t b) {
    uint32_t h = a * 2654435761u ^ (b + 0x9E3779B9u);
    h ^= h >> 16; h *= 0x85EBCA6Bu; h ^= h >> 13; h *= 0xC2B2AE35u;
    return h ^ h >> 16;
}
static uint32_t print_of(const OddStar &s) {
    uint32_t h = mix(s.id, (uint32_t)s.utc);
    for (unsigned char c : s.words) h = mix(h, c);
    return mix(h, (uint32_t)(s.page * 1000000 + s.y * 1000 + s.x) + s.from * 7u);
}

std::string OddStars::clean(const std::string &words, size_t most) {
    std::string s;
    for (char c : words) if (s.size() < most) s += c >= 32 && c <= 126 ? c : '?';
    const size_t a = s.find_first_not_of(' '), b = s.find_last_not_of(' ');
    return a == std::string::npos ? "" : s.substr(a, b - a + 1);
}

// ---- Saving. One file, one line for each thing, words last ----

static std::string star_line(char what, const OddStar &s) {
    return std::string(1, what) + " " + std::to_string((int)s.from) + " " + std::to_string(s.page) + " " + std::to_string(s.x) + " " + std::to_string(s.y) + " " +
           std::to_string(s.trick) + " " + std::to_string(s.days) + " " + std::to_string(s.due) + " " + std::to_string(s.utc) + " " + std::to_string(s.id) + " " + s.words + "\n";
}
static std::string rest_of(std::istringstream &in) {
    std::string s;
    std::getline(in >> std::ws, s);
    return s;
}
// Whatever arrives or is read back, a star ends up somewhere it can be tapped.
static bool settle(OddStar &s) {
    if (s.from > OddStar::Answer) return false;
    if (s.page < 0 || s.page >= ODD_PAGES || !odd_nearest(s.page, s.x, s.y)) {
        s.page = 0; s.x = OddStars::HOME_X; s.y = OddStars::HOME_Y;
    }
    s.trick = std::abs(s.trick % ODD_TRICKS);
    s.words = OddStars::clean(s.words);
    return true;
}
static bool star_from(std::istringstream &in, OddStar &s) {
    int from;
    if (!(in >> from >> s.page >> s.x >> s.y >> s.trick >> s.days >> s.due >> s.utc >> s.id) || from < 0 || from > OddStar::Answer) return false;
    s.from = (OddStar::From)from;
    s.words = rest_of(in);
    return settle(s);
}

std::string OddStars::pack() const {
    std::string out = "D " + std::to_string(day_) + " " + std::to_string(found_) + " " + std::to_string(line_) + " " +
                      std::to_string(hid_day_) + " " + std::to_string(hid_) + " " + std::to_string(next_id_) + "\n";
    for (const OddStar &s : sky_) out += star_line('S', s);
    for (const OddStar &s : outgoing_) out += star_line('O', s);
    for (const OddKept &k : kept_) out += "K " + std::to_string((int)k.from) + " " + std::to_string(k.utc) + " " + k.words + "\n";
    for (const Place &m : places_) out += "M " + std::to_string(m.page) + " " + std::to_string(m.x) + " " + std::to_string(m.y) + "\n";
    if (!heard_.empty()) {
        out += "R";
        for (uint32_t h : heard_) out += " " + std::to_string(h);
        out += "\n";
    }
    return out;
}

void OddStars::unpack(const std::string &text) {
    std::istringstream lines(text);
    for (std::string line; std::getline(lines, line);) {
        std::istringstream in(line);
        char what = 0;
        in >> what;
        if (what == 'D') {
            in >> day_ >> found_ >> line_ >> hid_day_ >> hid_ >> next_id_;
        } else if (what == 'S' || what == 'O') {
            OddStar s;
            if (!star_from(in, s)) continue;
            s.key = next_key_++;
            (what == 'S' ? sky_ : outgoing_).push_back(s);
        } else if (what == 'K') {
            int from;
            OddKept k;
            if (!(in >> from >> k.utc) || from < 0 || from > OddStar::Answer) continue;
            k.from = (OddStar::From)from;
            k.words = clean(rest_of(in), LINE);
            kept_.push_back(k);
        } else if (what == 'M') {
            Place m;
            if (in >> m.page >> m.x >> m.y) places_.push_back(m);
        } else if (what == 'R') {
            for (uint32_t h; in >> h;) heard_.push_back(h);
        }
    }
}

bool OddStars::save(Platform &p) {
    unsaved_ = !Features::save(p, *this, "state", pack());
    save_at_ = now_ + 30000;  // if it failed, when to try again
    return !unsaved_;
}

void OddStars::begin(Platform &p, Brain &) {
    *this = OddStars();
    now_ = p.nowMs();
    unpack(Features::load(p, *this, "state"));
}

void OddStars::forget(Platform &p, Brain &) {
    const auto theirs = [](OddStar::From f) { return f == OddStar::Them || f == OddStar::Answer; };
    sky_.erase(std::remove_if(sky_.begin(), sky_.end(), [&](const OddStar &s) { return theirs(s.from); }), sky_.end());
    kept_.erase(std::remove_if(kept_.begin(), kept_.end(), [&](const OddKept &k) { return theirs(k.from); }), kept_.end());
    outgoing_.clear();
    heard_.clear();
    places_.clear();
    if (sky_.empty() && kept_.empty() && !found_) Features::remove(p, *this, "state");
    else save(p);
}

// ---- Days ----

// Days are counted as they pass, not worked out from dates, so a clock that was
// once a year ahead can't freeze a star for a year.
void OddStars::new_day(Platform &p, int day) {
    if (day == day_ || day == day_ - 1) return;  // yesterday again: a flight west, or a small correction
    const bool first = day_ < 0;
    day_ = day;
    found_ = false;
    if (!first) for (OddStar &s : sky_) {
        if (s.due > 0) s.due--;
        else if (s.days < 99) s.days++;
    }
    if (!sky_.empty()) save(p);  // otherwise the date alone says it all
}

bool OddStars::in_sky(int page) const {
    for (const OddStar &s : sky_) if (!s.due && !s.asleep && (s.days >= HOME_DAYS ? 0 : s.page) == page) return true;
    return false;
}

// So that two linked clocks don't have the same days.
static uint32_t salt(Brain &b) {
    uint32_t h = 1;
    if (b.pal.link.pairing().ready()) for (unsigned char c : b.pal.link.pairing().my_box()) h = mix(h, c);
    return h;
}

// The clock's own star is worked out from the day, so a restart doesn't move it
// and there is nothing to save until it is found.
bool OddStars::todays(Brain &b, OddStar &out) const {
    if (day_ < 0 || found_ || b.hour() < 0) return false;
    const uint32_t salt_ = salt(b);
    static const uint8_t pages[] = {0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 2, 3, 4, 4, 5, 6, 7, 8, 9, 10, 11};
    uint32_t h = mix((uint32_t)day_, salt_);
    out = OddStar();
    out.page = pages[h % sizeof pages];
    // Every trick once in 16 days. Some days it knows two.
    const uint32_t step = (salt_ >> 4 & 7) * 2 + 1;
    out.trick = (int)(((uint32_t)day_ * step + (salt_ >> 9)) % ODD_TRICKS);
    if (h >> 8 & 1) out.also = (out.trick + 1 + (h >> 12) % (ODD_TRICKS - 1)) % ODD_TRICKS;
    if (b.hour() >= EVENING && out.page) { out.page = 0; h = mix(h, 17); }
    int zones[8], n = 0;
    for (int i = 0; i < ODD_ZONE_COUNT; i++) if (ODD_ZONES[i].page == out.page && n < 8) zones[n++] = i;
    const OddZone &z = ODD_ZONES[zones[(h >> 5) % n]];
    out.x = z.x1 + (int)(mix(h, 1) % (z.x2 - z.x1 + 1));
    out.y = z.y1 + (int)(mix(h, 2) % (z.y2 - z.y1 + 1));
    return true;
}

bool OddStars::on(Brain &b, int page, OddStar &out) const {
    if (page < 0 || page >= ODD_PAGES || now_ < gap_until_[page]) return false;
    for (const OddStar &s : sky_) {
        if (s.due || s.asleep) continue;
        const bool home = s.days >= HOME_DAYS && s.page != 0;  // nobody goes where it was hidden, so it came closer
        if ((home ? 0 : s.page) != page) continue;
        out = s;
        if (home) { out.x = HOME_X; out.y = HOME_Y; }
        return true;
    }
    return todays(b, out) && out.page == page;
}

// More can fill up with tiles. The empty sky above it always has room.
void OddStars::nowhere(unsigned key) {
    for (OddStar &s : sky_) {
        if (!key || s.key != key || s.page == 0) continue;
        s.page = s.page == 5 ? 11 : 0;
        settle(s);
    }
}

void OddStars::keep(OddKept k) {
    kept_.push_back(std::move(k));
    if (kept_.size() <= MAX_KEPT) return;
    // The clock's own lines go first, so that people's words stay longest.
    auto at = std::find_if(kept_.begin(), kept_.end() - 1, [](const OddKept &o) { return o.from == OddStar::Clock; });
    kept_.erase(at == kept_.end() - 1 ? kept_.begin() : at);
}

OddStars::Found OddStars::find(Platform &p, Brain &b, unsigned key) {
    Found f;
    if (key == 0) {
        if (!todays(b, f.star)) return f;
        found_ = true;
        f.star.words = odd_moon_line(b.utc());
        f.star.utc = b.utc();
        const bool paired = b.pal.link.pairing().ready();
        if (!line_) line_ = 1 + (salt(b) >> 8) % 1000;
        while (f.star.words.empty()) {
            const char *line = odd_line((int)(line_++ * 29 % odd_line_count()));
            if (*line == '&' && !paired) continue;
            f.star.words = line + (*line == '&');
        }
    } else {
        auto at = std::find_if(sky_.begin(), sky_.end(), [&](const OddStar &s) { return s.key == key; });
        if (at == sky_.end()) return f;
        f.star = *at;
        sky_.erase(at);
        if (f.star.from == OddStar::Them)
            for (const Place &m : places_)
                f.same_place |= m.page == f.star.page && std::abs(m.x - f.star.x) <= 40 && std::abs(m.y - f.star.y) <= 40;
    }
    f.ok = true;
    const bool home = f.star.days >= HOME_DAYS;
    gap_until_[home ? 0 : f.star.page] = now_ + GAP_MS;
    keep({f.star.from, f.star.utc, f.star.words});
    save(p);
    return f;
}

// ---- Between the clocks ----

void OddStars::arrive(OddStar s) {
    s.key = next_key_++;
    sky_.push_back(std::move(s));
    if (sky_.size() <= MAX_SKY) return;
    keep({sky_.front().from, sky_.front().utc, sky_.front().words});  // too many to hang up: the oldest goes on the shelf, still readable
    sky_.erase(sky_.begin());
}

OddStars::Hid OddStars::hide(Platform &p, Brain &b, int page, int x, int y, int trick, std::string words) {
    if (enough() || outgoing_.size() >= MAX_SKY) return Hid::Enough;
    const OddStars before = *this;
    OddStar s;
    s.page = page; s.x = x; s.y = y; s.trick = trick;
    s.words = std::move(words);
    s.utc = b.utc();
    s.id = next_id_++;
    settle(s);
    if (hid_day_ != day_) { hid_day_ = day_; hid_ = 0; }
    hid_++;
    if (b.pal.link.pairing().ready()) {
        s.from = OddStar::Them;  // as it will be over there
        outgoing_.push_back(s);
        places_.push_back({s.page, s.x, s.y});
        if (places_.size() > 6) places_.erase(places_.begin());
    } else {
        if (sky_.size() >= MAX_SKY) { *this = before; return Hid::Enough; }
        uint8_t dice = 0;
        p.randomBytes(&dice, 1);
        s.from = OddStar::Mine;
        s.due = 3 + dice % 10;
        arrive(s);
    }
    if (save(p)) return Hid::Ok;
    *this = before;
    return Hid::NotSaved;
}

bool OddStars::tell(Platform &p, const OddStar &found) {
    if (found.from != OddStar::Them) return false;
    const OddStars before = *this;
    OddStar s = found;
    s.from = OddStar::Answer;
    s.id = next_id_++;
    s.days = s.due = 0;
    outgoing_.push_back(s);
    if (save(p)) return true;
    *this = before;
    return false;
}

// "1" for the version, then a line for each star:
//   H or A (hidden, or answered), id, page, x, y, trick, when it was hidden, words
void OddStars::hear(Platform &p, Brain &b, const std::string &payload, int64_t) {
    std::istringstream lines(payload);
    bool changed = false;
    for (std::string line; std::getline(lines, line);) {
        std::istringstream in(line);
        std::string what;
        OddStar s;
        if (!(in >> what) || (what != "H" && what != "A")) continue;
        s.from = what == "H" ? OddStar::Them : OddStar::Answer;
        if (!(in >> s.id >> s.page >> s.x >> s.y >> s.trick >> s.utc)) continue;
        s.words = rest_of(in);
        settle(s);
        const uint32_t print = print_of(s);
        if (std::find(heard_.begin(), heard_.end(), print) != heard_.end()) continue;  // their power went before they noted it was sent
        heard_.push_back(print);
        if (heard_.size() > 24) heard_.erase(heard_.begin());
        s.asleep = DisplayPolicy::night(b.hour());  // it comes out in the morning
        arrive(s);
        changed = true;
    }
    if (changed) save(p);
}

void OddStars::tick(Platform &p, Brain &b, int64_t now) {
    now_ = now;
    if (now >= check_at_ && !finger_) {
        check_at_ = now + 1000;
        struct tm t;
        if (b.local_time(t)) new_day(p, day_number(t));
        if (!DisplayPolicy::night(b.hour())) for (OddStar &s : sky_) s.asleep = false;
    }
    if (unsaved_ && now >= save_at_) save(p);
    if (outgoing_.empty() || now < send_at_) return;
    send_at_ = now + 3000;
    std::string out = "1\n";
    size_t n = 0;
    for (; n < outgoing_.size(); n++) {
        const OddStar &s = outgoing_[n];
        const std::string line = std::string(s.from == OddStar::Them ? "H " : "A ") + std::to_string(s.id) + " " + std::to_string(s.page) + " " + std::to_string(s.x) + " " +
                                 std::to_string(s.y) + " " + std::to_string(s.trick) + " " + std::to_string(s.utc) + " " + s.words + "\n";
        if (out.size() + line.size() > Features::MAX_PAYLOAD) break;
        out += line;
    }
    if (b.features.send(p, b, *this, out) != Sent::Ok) return;  // full, or not saved: keep them and try again
    outgoing_.erase(outgoing_.begin(), outgoing_.begin() + (long)n);
    save(p);
}

std::string OddStars::hint(Brain &b) const {
    static const char *const near[] = {"THE CLOCK", "THE WEATHER", "THE STOPWATCH", "STAR CATCHER", "THE FRIEND PAGE", "MORE",
                                       "THE ALARM", "THE FORECAST", "THE TIMER", "STAR LINES", "THE SETTINGS", ""};
    int page = -1;
    for (const OddStar &s : sky_) if (!s.due && !s.asleep) { page = s.days >= HOME_DAYS ? 0 : s.page; break; }
    OddStar own;
    if (page < 0 && todays(b, own)) page = own.page;
    if (page == 11) return "SOMETHING IS ODD IN THE\nEMPTY SKY ABOVE MORE.";
    if (page >= 0) return std::string("SOMETHING IS ODD NEAR\n") + near[page] + ".";
    if (b.hour() < 0) return "THE STARS NEED TO KNOW\nTHE TIME FIRST.";
    return "NOTHING ODD LEFT TODAY.\nANOTHER ONE TOMORROW.";
}

// For scripts:  put FROM PAGE X Y TRICK DAYS WORDS | hide PAGE X Y TRICK WORDS | day | shelf | list
std::string OddStars::debug(Platform &p, Brain &b, const std::string &cmd) {
    std::istringstream in(cmd);
    std::string what;
    in >> what;
    if (what == "put") {
        OddStar s;
        int from;
        if (!(in >> from >> s.page >> s.x >> s.y >> s.trick >> s.days)) return "?";
        s.from = (OddStar::From)(from & 3);
        s.words = rest_of(in);
        s.utc = b.utc() - s.days * 86400;
        settle(s);
        arrive(s);
        save(p);
    } else if (what == "hide") {
        int page, x, y, trick;
        if (!(in >> page >> x >> y >> trick)) return "?";
        const Hid r = hide(p, b, page, x, y, trick, rest_of(in));
        return r == Hid::Ok ? "hidden" : r == Hid::Enough ? "enough" : "not saved";
    } else if (what == "day") {
        new_day(p, day_ + 1);
    } else if (what == "shelf") {
        static const char *const theirs[] = {"GOOD LUCK TODAY", "LOOK UP", "THINKING OF YOU", "I SAVED YOU THE LAST ONE", "HI, YOU", "YOU FOUND ME"};
        for (int i = 0; i < 30; i++) keep({i % 5 == 2 ? OddStar::Them : i % 11 == 5 ? OddStar::Answer : OddStar::Clock, b.utc() - (30 - i) * 86400,
                                           i % 5 == 2 || i % 11 == 5 ? theirs[i % 6] : odd_line(i) + (*odd_line(i) == '&')});
        save(p);
    }
    OddStar own;
    std::string out = "day=" + std::to_string(day_) + " kept=" + std::to_string(kept_.size()) + " sending=" + std::to_string(outgoing_.size()) + " bytes=" + std::to_string(pack().size());
    if (todays(b, own)) out += " today=" + std::to_string(own.page) + ":" + std::to_string(own.x) + "," + std::to_string(own.y) + ":" + odd_trick_name(own.trick);
    for (const OddStar &s : sky_) out += " [" + std::to_string((int)s.from) + " " + std::to_string(s.page) + ":" + std::to_string(s.x) + "," + std::to_string(s.y) + " days=" + std::to_string(s.days) + " due=" + std::to_string(s.due) + " " + s.words + "]";
    return out;
}
