#include "meet_middle.h"
#include <algorithm>
#include <sstream>
#include "brain.h"
#include "dates.h"

// ---- One game ----

static std::string pack(const std::vector<std::string> &words) {
    if (words.empty()) return "-";
    std::string s;
    for (auto &w : words) {
        if (!s.empty()) s += ',';
        for (char c : w) s += c == ' ' ? '_' : c;
    }
    return s;
}

static bool unpack(const std::string &s, std::vector<std::string> &out) {
    out.clear();
    if (s == "-") return true;
    std::istringstream in(s);
    for (std::string w; std::getline(in, w, ',');) {
        std::replace(w.begin(), w.end(), '_', ' ');
        if (w.empty() || tidy_word(w, MeetMiddle::LONGEST) != w || out.size() == WordGame::MAX_ROUNDS) return false;
        out.push_back(w);
    }
    return !out.empty();
}

std::string WordGame::text() const {
    std::ostringstream s;
    s << n << ' ' << met << ' ' << resting << ' ' << pack(me) << ' ' << pack(them);
    return s.str();
}

bool WordGame::read(std::istream &in) {
    WordGame g;
    std::string mine, theirs;
    if (!(in >> g.n >> g.met >> g.resting >> mine >> theirs) || g.n > 1000000 || g.met < 0) return false;
    if (!unpack(mine, g.me) || !unpack(theirs, g.them)) return false;
    if (std::max(g.me.size(), g.them.size()) > g.opened() + 1 || g.met > (int)g.opened()) return false;
    if (!g.n && (g.met || g.resting || g.me.size() + g.them.size())) return false;
    g.settle();
    *this = g;
    return true;
}

// Meeting always wins over putting it down: a word that was already on its way
// may turn out to have been the right one.
void WordGame::settle() {
    for (size_t i = 0; i < opened(); i++) {
        if (met && (int)i + 1 >= met) break;
        if (same_word(me[i], them[i]) != Same::No) met = (int)i + 1;
    }
    if (!met) return;
    resting = false;
    me.resize((size_t)met);
    them.resize((size_t)met);
}

void WordGame::join(const WordGame &o) {
    // What the other clock was told first stands. The two only differ if this
    // one lost its storage and was asked for the same word again.
    for (size_t i = 0; i < std::min(me.size(), o.me.size()); i++) me[i] = o.me[i];
    for (size_t i = me.size(); i < o.me.size(); i++) me.push_back(o.me[i]);
    for (size_t i = them.size(); i < o.them.size(); i++) them.push_back(o.them[i]);
    if (o.met && (!met || o.met < met)) met = o.met;
    resting = resting || o.resting;
    settle();
}

// The shorter spelling, so both clocks hang up the same word.
std::string Meeting::word() const {
    if (me.empty() || them.empty()) return "";
    const std::string &a = me.back(), &b = them.back();
    return a.size() != b.size() ? (a.size() < b.size() ? a : b) : std::min(a, b);
}

// ---- Saving ----

bool MeetMiddle::save_games(Platform &p) {
    version_++;
    const bool ok = Features::save(p, *this, "game", "1 " + std::to_string(unsent_) + " " + std::to_string(shown_) + " " + cur_.text() + " " + last_.text());
    unsaved_ = !ok;
    return ok;
}

bool MeetMiddle::save_solo(Platform &p) {
    version_++;
    return Features::save(p, *this, "solo", "1 " + std::to_string(solo_shown_) + " " + solo_.text());
}

bool MeetMiddle::save_album(Platform &p) {
    version_++;
    if (album_.empty()) { Features::remove(p, *this, "sky"); return true; }
    std::ostringstream s;
    s << "1";
    for (const Meeting &m : album_) s << '\n' << m.n << ' ' << m.kirby << ' ' << m.seen << ' ' << m.skipped << ' ' << m.day << ' ' << pack(m.me) << ' ' << pack(m.them);
    return Features::save(p, *this, "sky", s.str());
}

void MeetMiddle::begin(Platform &p, Brain &b) {
    int version;
    {
        const std::string saved = Features::load(p, *this, "game");
        std::istringstream s(saved);
        WordGame cur, last;
        bool unsent;
        size_t shown;
        if (s >> version >> unsent >> shown && cur.read(s) && last.read(s)) { cur_ = cur; last_ = last; unsent_ = unsent; shown_ = shown; }
        else if (!saved.empty()) unsent_ = true;  // spoilt: the other clock will answer with all of it
    }
    {
        std::istringstream s(Features::load(p, *this, "solo"));
        WordGame g;
        size_t shown;
        if (s >> version >> shown && g.read(s)) { solo_ = g; solo_shown_ = shown; }
    }
    std::istringstream s(Features::load(p, *this, "sky"));
    std::string line, mine, theirs;
    std::getline(s, line);
    while (std::getline(s, line)) {
        std::istringstream in(line);
        Meeting m;
        if (in >> m.n >> m.kirby >> m.seen >> m.skipped >> m.day >> mine >> theirs && unpack(mine, m.me) && unpack(theirs, m.them)) album_.push_back(m);
    }
    // The power may have gone between saving a game and hanging it up.
    bool hung = hang(b, last_, false);
    hung |= hang(b, cur_, false);
    hung |= hang(b, solo_, true);
    if (hung) save_album(p);
    if (cur_.n) unsent_ = true;  // a power cut on either side may have lost a message
    if (solo_.n && !solo_.over() && solo_.them.size() == solo_.me.size()) { kirby_writes(p); save_solo(p); }
}

void MeetMiddle::forget(Platform &p, Brain &) {
    // What was shared goes. What this person did with Kirby stays.
    album_.erase(std::remove_if(album_.begin(), album_.end(), [](const Meeting &m) { return !m.kirby; }), album_.end());
    cur_ = last_ = WordGame();
    shown_ = 0;
    unsent_ = unsaved_ = false;
    answer_at_ = -1;
    draft.clear();
    Features::remove(p, *this, "game");
    save_album(p);
}

// ---- The other clock ----

std::string MeetMiddle::message() const { return "1 " + cur_.text() + " " + last_.text(); }

void MeetMiddle::tick(Platform &p, Brain &b, int64_t now) {
    if (unsaved_ && now >= save_at_) { save_at_ = now + 60000; save_games(p); }
    if (cur_.waiting() && !unsent_ && now - sent_at_ >= REMIND_MS) unsent_ = true;  // once a day, in case it was lost
    if (answer_at_ >= 0 && now >= answer_at_) { unsent_ = true; answer_at_ = -1; }
    if (!unsent_ || now < retry_at_) return;
    retry_at_ = now + RETRY_MS;
    if (b.features.send(p, b, *this, message()) != Sent::Ok) return;
    unsent_ = false;
    sent_at_ = now;
    save_games(p);
}

void MeetMiddle::hear(Platform &p, Brain &b, const std::string &payload, int64_t) {
    std::istringstream s(payload);
    int version;
    WordGame cur, last;
    if (!(s >> version) || version < 1 || !cur.read(s)) return;
    if (!last.read(s)) last = WordGame();
    cur = cur.swapped();
    last = last.swapped();

    const WordGame was_cur = cur_, was_last = last_;
    bool hung = false;
    auto to_do = [this] { return cur_.opened() > shown_ || (!cur_.over() && cur_.them.size() > cur_.me.size()); };
    const bool had_to_do = to_do();
    for (const WordGame *g : {&last, &cur}) {
        if (!g->n) continue;
        if (g->n == cur_.n) cur_.join(*g);
        else if (g->n == last_.n) last_.join(*g);
        else if (g->n > cur_.n) {
            // They can only have begun a new one once this one was over.
            if (cur_.n) last_ = cur_;
            cur_ = *g;
            shown_ = 0;
        } else if (g->n > last_.n) last_ = *g;  // this clock had lost it
        hung |= hang(b, last_, false);
        hung |= hang(b, cur_, false);
    }
    const bool changed = !(cur_ == was_cur) || !(last_ == was_last);
    // If they are behind, tell them, unless what was already on its way does.
    const bool behind = !(cur == cur_) || (last_.n && !(last == last_));
    answer_at_ = !behind ? -1 : answer_at_ >= 0 ? answer_at_ : b.now() + ANSWER_MS;
    if (hung) save_album(p);
    if (!changed) return;
    save_games(p);  // if this fails, tick() tries again
    if ((to_do() && !had_to_do) || cur_.opened() > was_cur.opened() || hung) {
        arrivals_++;
        if (!b.quiet()) b.light_up();
    }
}

// ---- Playing ----

MeetMiddle::Turn MeetMiddle::turn(bool kirby) const {
    const WordGame &g = game(kirby);
    if (!g.n || g.over()) return {g.n + 1, 1};
    return {g.n, g.me.size() + 1};
}

bool MeetMiddle::can_write(bool kirby) const {
    const WordGame &g = game(kirby);
    return !unopened(kirby) && (!g.n || g.over() || (!g.waiting() && g.me.size() < WordGame::MAX_ROUNDS));
}

bool MeetMiddle::their_word_is_in(bool kirby) const {
    const WordGame &g = game(kirby);
    return kirby || (!g.over() && g.them.size() > g.me.size());
}

bool MeetMiddle::on_its_way(Brain &b) const {
    if (unsent_) return true;
    for (const Message &m : b.pal.link.outbox()) if (m.kind == Kind::App && !m.body.rfind("middle\n", 0)) return true;
    return false;
}

// Words that both have already seen. Never the one still hidden.
static std::vector<std::string> on_show(const WordGame &g) {
    std::vector<std::string> all;
    if (g.over()) return all;
    for (size_t i = 0; i < g.opened(); i++) { all.push_back(g.me[i]); all.push_back(g.them[i]); }
    return all;
}

MeetMiddle::Lock MeetMiddle::lock(Platform &p, Brain &b, bool kirby, Turn t, const std::string &typed) {
    const std::string word = tidy_word(typed, LONGEST);
    if (word.empty()) return Lock::Empty;
    if (!(t == turn(kirby)) || !can_write(kirby)) return Lock::Changed;
    WordGame &g = kirby ? solo_ : cur_;
    // Otherwise the quickest way to meet is to copy, and two people would only swap places.
    for (auto &w : on_show(g)) if (same_word(w, word) != Same::No) return Lock::Used;

    const WordGame was = g, was_last = last_;
    const size_t was_shown = kirby ? solo_shown_ : shown_;
    const bool was_unsent = unsent_;
    if (!g.n || g.over()) {
        if (!kirby) last_ = g;
        g = WordGame();
        g.n = t.n;
        (kirby ? solo_shown_ : shown_) = 0;
    }
    if (kirby && g.them.size() == g.me.size()) kirby_writes(p);
    g.me.push_back(word);
    g.settle();
    if (!kirby) unsent_ = true;
    // Saved before anything is shown or sent, so a power cut can't take it back.
    if (!(kirby ? save_solo(p) : save_games(p))) {
        g = was;
        last_ = was_last;
        (kirby ? solo_shown_ : shown_) = was_shown;
        unsent_ = was_unsent;
        return Lock::NotSaved;
    }
    retry_at_ = 0;
    draft.clear();
    if (hang(b, g, kirby)) save_album(p);
    return Lock::Ok;
}

// Kirby picks from the words before, and always before the person writes.
void MeetMiddle::kirby_writes(Platform &p) {
    const size_t n = solo_.opened();
    if (n >= WordGame::MAX_ROUNDS) return;
    uint32_t r = 0;
    p.randomBytes((uint8_t *)&r, sizeof r);
    std::vector<std::string> few;
    if (!n) few = words_between("", "", {}, r, 1);
    else few = words_between(solo_.me[n - 1], solo_.them[n - 1], on_show(solo_), word_hash(solo_.me[n - 1], solo_.n), n > 3 ? 3 : 4);
    solo_.them.push_back(few[r % few.size()]);
}

bool MeetMiddle::can_count(bool kirby) const {
    const WordGame &g = game(kirby);
    const size_t n = g.opened();
    return n && !g.over() && g.me.size() == n && !unopened(kirby) && nearly_same(g.me[n - 1], g.them[n - 1]);
}

bool MeetMiddle::count_it(Platform &p, Brain &b, bool kirby) {
    if (!can_count(kirby)) return false;
    WordGame &g = kirby ? solo_ : cur_;
    const WordGame was = g;
    g.met = (int)g.opened();
    g.settle();
    if (!kirby) unsent_ = true;
    if (!(kirby ? save_solo(p) : save_games(p))) { g = was; return false; }
    retry_at_ = 0;
    if (hang(b, g, kirby)) save_album(p);
    return true;
}

bool MeetMiddle::can_rest(bool kirby) const {
    const WordGame &g = game(kirby);
    return g.opened() && !g.over() && !unopened(kirby);
}

bool MeetMiddle::rest(Platform &p, Brain &, bool kirby) {
    if (!can_rest(kirby)) return false;
    WordGame &g = kirby ? solo_ : cur_;
    g.resting = true;
    if (!kirby) unsent_ = true;
    if (!(kirby ? save_solo(p) : save_games(p))) { g.resting = false; return false; }
    retry_at_ = 0;
    return true;
}

std::vector<std::string> MeetMiddle::ideas(bool kirby) const {
    const WordGame &g = game(kirby);
    const Turn t = turn(kirby);
    if (g.over() || !g.opened()) return words_between("", "", {}, word_hash("first", t.n), 3);
    const std::string &a = g.me[g.opened() - 1], &b = g.them[g.opened() - 1];
    // Mixed the same way whichever clock it is, so both people see the same three.
    const uint32_t seed = kirby ? word_hash(a, t.n) : word_hash(std::min(a, b) + "+" + std::max(a, b), t.n);
    return words_between(a, b, on_show(g), seed, 3);
}

// ---- Meetings ----

bool MeetMiddle::hang(Brain &b, const WordGame &g, bool kirby) {
    if (!g.n || !g.met) return false;
    for (const Meeting &m : album_) if (m.n == g.n && m.kirby == kirby) return false;
    // Each kind has its own room, so games with Kirby never push out the shared ones.
    auto same_kind = [kirby](const Meeting &m) { return m.kirby == kirby; };
    const bool full = std::count_if(album_.begin(), album_.end(), same_kind) >= (long)(kirby ? KIRBYS : ALBUM);
    const auto oldest = std::find_if(album_.begin(), album_.end(), same_kind);
    if (full && g.n < oldest->n) return false;  // let go earlier, to make room
    if (full) album_.erase(oldest);

    Meeting m;
    m.n = g.n;
    m.kirby = kirby;
    m.me = g.me;
    m.them = g.them;
    if (m.me.size() > Meeting::KEEP) {
        m.skipped = true;
        const long cut = (long)(m.me.size() - Meeting::KEEP);
        for (auto *w : {&m.me, &m.them}) w->erase(w->begin() + 2, w->begin() + 2 + cut);
    }
    struct tm t;
    if (b.local_time(t)) m.day = day_number(t);
    album_.push_back(m);
    return true;
}

std::vector<Meeting> MeetMiddle::seen_meetings() const {
    std::vector<Meeting> all;
    for (const Meeting &m : album_) if (m.seen) all.push_back(m);
    return all;
}

const Meeting *MeetMiddle::new_meeting() const {
    for (const Meeting &m : album_) if (!m.seen) return &m;
    return nullptr;
}

void MeetMiddle::celebrated(Platform &p, uint32_t n, bool kirby) {
    for (Meeting &m : album_) if (m.n == n && m.kirby == kirby && !m.seen) { m.seen = true; save_album(p); }
}

void MeetMiddle::opened_it(Platform &p, bool kirby) {
    if (!unopened(kirby)) return;
    (kirby ? solo_shown_ : shown_) = game(kirby).opened();
    if (kirby && !solo_.over()) kirby_writes(p);
    kirby ? save_solo(p) : save_games(p);
}

std::string MeetMiddle::news(Brain &b) {
    if (new_meeting()) return "OPEN IT";  // no more than that, or it would give the best part away
    if (!b.pal.link.pairing().ready()) return "";
    if (unopened(false)) return "OPEN IT";
    if (!cur_.over() && cur_.them.size() > cur_.me.size()) return "A WORD IS IN";
    return "";
}

// Scripts: "lock WORD", "klock WORD" (with Kirby), "they WORD" (the other clock), "rest", "count", "ideas",
// "met" (pretend a few meetings). Never tells a word that is still hidden.
std::string MeetMiddle::debug(Platform &p, Brain &b, const std::string &cmd) {
    std::istringstream s(cmd);
    std::string what, rest_of;
    s >> what;
    std::getline(s >> std::ws, rest_of);
    std::string extra;
    if (what == "lock" || what == "klock") {
        const bool k = what == "klock";
        opened_it(p, k);
        static const char *const said[] = {"ok", "empty", "used", "changed", "not saved"};
        extra = said[(int)lock(p, b, k, turn(k), rest_of)];
    }
    if (what == "they") {  // as if the other clock had sent its next word
        WordGame g = cur_.swapped();
        if (!g.n || g.over()) { const uint32_t n = g.n + 1; g = WordGame(); g.n = n; }
        g.me.push_back(tidy_word(rest_of, LONGEST));
        hear(p, b, "1 " + g.text() + " " + (g.n == cur_.n ? last_ : cur_).swapped().text(), b.utc());
        extra = "ok";
    }
    if (what == "rest") extra = rest(p, b, rest_of == "kirby") ? "ok" : "no";
    if (what == "count") extra = count_it(p, b, rest_of == "kirby") ? "ok" : "no";
    if (what == "ideas") for (auto &w : ideas(rest_of == "kirby")) extra += w + " ";
    if (what == "met") {
        static const char *const some[][2] = {{"BEACH,PICNIC,SANDWICH", "TOAST,JAM,SANDWICH"}, {"OWL,PILLOW,FEATHER,NEST", "LADDER,ROOF,CHIMNEY,NEST"},
            {"RAIN,TEA", "SOFA,TEA"}, {"VIOLIN,WOOD,CABIN,FIREPLACE", "SNOW,BOOTS,SOCKS,FIREPLACE"}, {"LEMON,SUMMER,ICE CREAM", "TICKET,FAIR,ICE CREAM"},
            {"MAP,ISLAND,TREASURE", "BIRTHDAY,SURPRISE,TREASURE"}, {"MOTH,LAMP", "BOOK,LAMP"}};
        uint32_t n = 900000;
        struct tm t;
        const int today = b.local_time(t) ? day_number(t) : 0;
        for (auto &w : some) {
            Meeting m;
            m.n = n++;
            m.seen = true;
            m.day = today ? today - (int)(900010 - m.n) * 4 : 0;
            unpack(w[0], m.me);
            unpack(w[1], m.them);
            album_.push_back(m);
        }
        save_album(p);
    }
    auto show = [&](const WordGame &g, bool k) {
        std::string t = std::to_string(g.n) + (g.met ? " met" : g.resting ? " resting" : "") + " me=" + pack(g.me) + " them=";
        const std::vector<std::string> open(g.them.begin(), g.them.begin() + (long)g.opened());
        return t + pack(open) + (g.them.size() > g.opened() ? " (one hidden)" : "") + (unopened(k) ? " unopened" : "");
    };
    return extra + (extra.empty() ? "" : " | ") + show(cur_, false) + " | kirby " + show(solo_, true) + " | sky " + std::to_string(album_.size()) + (unsent_ ? " unsent" : "");
}
