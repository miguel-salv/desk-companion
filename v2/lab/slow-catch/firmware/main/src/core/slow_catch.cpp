#include "slow_catch.h"
#include <algorithm>
#include <sstream>
#include "brain.h"

// Saved and sent as numbers with spaces between. Later versions may only add
// more at the end, so an older clock can still follow the comet.
static constexpr int MOST = 1000000000;

static std::string text(const Throw &t) {
    std::ostringstream s;
    s << t.n << ' ' << t.x << ' ' << t.y << ' ' << t.vx << ' ' << t.vy << ' ' << t.bend << ' ' << t.colour << ' ' << t.sky;
    return s.str();
}

static bool read(std::istream &s, Throw &t) {
    if (!(s >> t.n >> t.x >> t.y >> t.vx >> t.vy >> t.bend >> t.colour >> t.sky)) return false;
    t.x = std::clamp(t.x, 0, 480);
    t.y = std::clamp(t.y, 0, 320);
    t.vx = std::clamp(t.vx, -800, 800);
    t.vy = std::clamp(t.vy, -800, 800);
    t.bend = std::clamp(t.bend, -200, 200);
    if (t.colour < 0 || t.colour >= COMET_COLOURS) t.colour = 0;
    if (t.sky < 0 || t.sky >= THROUGHS) t.sky = 0;
    return t.n >= 0 && t.n <= MOST;
}

// Tells one pairing from another, without keeping anything secret.
static uint32_t mark(const std::string &box) {
    uint32_t h = 2166136261u;
    for (char c : box) h = (h ^ (uint8_t)c) * 16777619u;
    return h;
}

void SlowCatch::begin(Platform &p, Brain &b) {
    *this = SlowCatch();
    const Pairing &pairing = b.pal.link.pairing();
    linked_ = pairing.ready();
    if (!linked_) return;
    first_ = pairing.first();
    pair_ = mark(pairing.my_box());
    asked_at_ = p.nowMs();

    std::istringstream s(Features::load(p, *this, "state"));
    int version = 0, n = -1, seen = 1, sent = 1, count = 0;
    uint32_t pair = 0;
    if (!(s >> version >> pair >> n >> seen >> sent >> count) || n < -1 || n > MOST) { tell_ = true; return; }  // nothing saved, so ask
    if (pair != pair_) { n_ = 0; unsaved_ = true; return; }  // the power went while pairing afresh
    n_ = n;
    seen_ = seen != 0;
    sent_ = sent != 0;
    Throw t;
    for (int i = 0; i < count && throws_.size() < KEEP && read(s, t); i++) throws_.push_back(t);
    tell_ = !here();  // in case a throw was lost while this clock was off
}

bool SlowCatch::save(Platform &p) {
    std::ostringstream s;
    s << "1 " << pair_ << ' ' << n_ << ' ' << seen_ << ' ' << sent_ << ' ' << throws_.size();
    for (const Throw &t : throws_) s << '\n' << text(t);
    unsaved_ = !Features::save(p, *this, "state", s.str());
    save_at_ = p.nowMs() + 10000;
    return !unsaved_;
}

std::string SlowCatch::payload() const {
    Throw t;
    if (!throws_.empty() && throws_.back().n == n_) t = throws_.back();
    t.n = n_;
    return "1 " + text(t) + (sent_ ? " ?" : "");  // only checking, not throwing. Makes no difference to them
}

void SlowCatch::tick(Platform &p, Brain &b, int64_t now) {
    if (!linked_) return;
    if (unsaved_ && now >= save_at_) save(p);
    // Once a night, whoever hasn't got it checks that it isn't lost between us.
    if (!here() && now - asked_at_ >= (n_ < 0 ? UNKNOWN_MS : ASK_MS) && (n_ < 0 || b.quiet())) tell_ = true;
    // A throw is queued at once. Only checking can wait until someone may answer.
    if (!tell_ || now < retry_at_ || (sent_ && !b.pal.link.connected())) return;
    retry_at_ = now + RETRY_MS;
    const std::string say = payload(), whole = std::string(tag()) + "\n" + say;
    for (const Message &m : b.pal.link.outbox()) if (m.kind == Kind::App && m.body == whole) { tell_ = false; return; }  // already going
    if (b.features.send(p, b, *this, say) != Sent::Ok) return;
    tell_ = false;
    asked_at_ = now;
    if (!sent_) { sent_ = true; save(p); }
}

void SlowCatch::hear(Platform &p, Brain &, const std::string &body, int64_t) {
    if (!linked_) return;
    std::istringstream s(body);
    int version = 0, n = 0;
    if (!(s >> version >> n) || version < 1 || n > MOST) return;
    if (n < 0) {  // they have lost track. If we have too, start again from the beginning
        if (n_ < 0) { n_ = 0; seen_ = true; save(p); }
        tell_ = true;
        return;
    }
    if (n < n_) { tell_ = true; return; }  // they missed something
    if (n == n_) return;
    s.clear();
    s.str(body);
    Throw t;
    s >> version;
    const bool whole = read(s, t);
    n_ = n;
    sent_ = true;
    if (whole && n > 0 && (t.vx || t.vy)) {
        throws_.push_back(t);
        if (throws_.size() > KEEP) throws_.erase(throws_.begin());
    }
    seen_ = !here() || n == 0 || throws_.empty() || throws_.back().n != n;  // nothing to show, so it is just here
    save(p);  // if this fails, a restart asks for it again
}

void SlowCatch::forget(Platform &p, Brain &b) {
    Features::remove(p, *this, "state");
    begin(p, b);
    tell_ = false;  // both start from nothing, so there is nothing to ask
    n_ = 0;
    unsaved_ = linked_;
    save_at_ = p.nowMs() + SETTLE_MS;  // pairing has just written plenty. Until then, a restart asks
}

bool SlowCatch::throw_it(Platform &p, Throw t) {
    if (!linked_ || !here() || arriving() || !Flight::leaves(t)) return false;
    const std::vector<Throw> before = throws_;
    t.n = ++n_;
    throws_.push_back(t);
    if (throws_.size() > KEEP) throws_.erase(throws_.begin());
    sent_ = false;
    // Saved before anything moves. From here on it is theirs, whatever happens.
    if (!save(p)) {
        n_--;
        sent_ = true;
        throws_ = before;
        return false;
    }
    tell_ = true;
    retry_at_ = 0;
    return true;
}

void SlowCatch::landed(Platform &p) {
    if (seen_) return;
    seen_ = true;
    save(p);
}

static bool ours(const Message &m) { return m.kind == Kind::App && m.body.rfind("catch\n", 0) == 0; }

bool SlowCatch::on_its_way(Brain &b) const {
    if (!linked_ || n_ < 1 || here()) return false;
    if (!sent_) return true;
    for (const Message &m : b.pal.link.outbox()) if (ours(m) && m.body.back() != '?') return true;
    return false;
}

bool SlowCatch::only_ours_waiting(Brain &b) const {
    for (const Message &m : b.pal.link.outbox()) if (!ours(m)) return false;
    return !b.pal.link.outbox().empty();
}

Through SlowCatch::through(Brain &b) {
    if (b.weather.has_now() && !b.weather.stale(b.now())) {
        const Sky s = b.weather.current().sky;
        if (s == Sky::Rain) return Through::Rain;
        if (s == Sky::Snow) return Through::Snow;
        if (s == Sky::Wind) return Through::Wind;
    }
    return DisplayPolicy::night(b.hour()) ? Through::Night : Through::Nothing;
}

std::string SlowCatch::news(Brain &b) {
    if (!linked_) return "";
    if (!known()) return "ASKING";
    if (arriving()) return "IT IS HERE";
    return here() ? "YOUR THROW" : on_its_way(b) ? "ON ITS WAY" : "WITH THEM";
}

std::string SlowCatch::debug(Platform &p, Brain &b, const std::string &cmd) {
    std::istringstream s(cmd);
    std::string word, said;
    s >> word;
    if (word == "throw") {  // throw vx vy bend colour
        Throw t;
        t.x = Flight::HOOK_X; t.y = Flight::HOOK_Y; t.vx = -420; t.vy = -120;
        s >> t.vx >> t.vy >> t.bend >> t.colour;
        t.sky = (int)through(b);
        said = throw_it(p, t) ? "thrown " : "refused ";
    } else if (word == "land") {
        landed(p);
    } else if (word == "arrive") {  // arrive vx vy bend colour sky: as if the other clock had just thrown it
        Throw t;
        t.n = n_ + 1; t.x = Flight::HOOK_X; t.y = Flight::HOOK_Y; t.vx = -420; t.vy = -120;
        s >> t.vx >> t.vy >> t.bend >> t.colour >> t.sky;
        if (here()) said = "refused ";
        else hear(p, b, "1 " + text(t), 0);
    } else if (word == "log") {  // log n: as if there had been n quite different throws
        int count = 0;
        s >> count;
        throws_.clear();
        for (int i = std::max(1, count - (int)KEEP + 1); i <= count; i++) {
            static const int16_t way[][3] = {{-520, -160, 60}, {-300, -60, 0}, {330, -260, -90}, {-430, -250, -120}, {560, -40, 0}, {-240, -330, 40}, {-620, -90, -60}};
            Throw t;
            t.n = i; t.x = 380 - i * 7; t.y = 170 + i * 5;
            t.vx = way[i % 7][0]; t.vy = way[i % 7][1]; t.bend = way[i % 7][2];
            t.colour = i % COMET_COLOURS; t.sky = i % THROUGHS;
            throws_.push_back(t);
        }
        n_ = count;
        seen_ = sent_ = true;
    } else if (word == "pretend") {  // pretend n colour sky: as if there had been n throws
        Throw t;
        t.x = Flight::HOOK_X; t.y = Flight::HOOK_Y; t.vx = -420; t.vy = -120;
        s >> t.n >> t.colour >> t.sky;
        n_ = t.n;
        throws_.assign(1, t);
        seen_ = true;
    }
    return said + "n=" + std::to_string(n_) + " linked=" + std::to_string(linked_) + " here=" + std::to_string(here()) +
           " arriving=" + std::to_string(arriving()) + " going=" + std::to_string(on_its_way(b));
}
