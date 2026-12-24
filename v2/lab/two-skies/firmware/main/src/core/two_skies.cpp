#include "two_skies.h"
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <ctime>
#include <sstream>
#include "brain.h"

static constexpr int64_t HEARD_EVERY_S = 6 * 3600;  // how often "last heard" is saved
static constexpr int64_t QUIET_S = 2 * 3600;        // after this, say how long ago it was

static int local_offset_min(int64_t utc) {
    const time_t t = (time_t)utc;
    struct tm here, there;
    localtime_r(&t, &here);
    gmtime_r(&t, &there);
    here.tm_isdst = there.tm_isdst = 0;
    return (int)((mktime(&here) - mktime(&there)) / 60);
}
static int whole(int tenths) { return (int)lroundf(tenths / 10.0f); }

// ---- Remembering ----

void TwoSkies::begin(Platform &p, Brain &) {
    *this = TwoSkies();
    std::istringstream s(Features::load(p, *this, "state"));
    int version = 0, share, known, lat, lon, state, their_lat, their_lon, offset;
    int64_t heard;
    std::string sent, city;
    if (!(s >> version >> share >> known >> lat >> lon >> state >> their_lat >> their_lon >> offset >> heard) || version != 1) return;
    s.ignore(1);
    std::getline(s, sent);
    std::getline(s, city);
    share_ = share != 0;
    if (std::abs(lat) <= 900 && std::abs(lon) <= 1800) mine_ = {known != 0, lat, lon};
    if (std::abs(their_lat) <= 90 && std::abs(their_lon) <= 180) {
        theirs_ = state == 1 ? Theirs::Place : state == 2 ? Theirs::Private : Theirs::Unknown;
        their_lat_ = their_lat;
        their_lon_ = their_lon;
    }
    their_offset_ = std::clamp(offset, -14 * 60, 14 * 60);
    heard_ = heard_saved_ = heard;
    sent_ = sent;
    city_ = city;
    ask_ = theirs_ == Theirs::Unknown;
}

void TwoSkies::save(Platform &p, int64_t now) {
    std::ostringstream s;
    s << 1 << ' ' << share_ << ' ' << mine_.known << ' ' << mine_.lat10 << ' ' << mine_.lon10 << ' '
      << (theirs_ == Theirs::Place ? 1 : theirs_ == Theirs::Private ? 2 : 0) << ' ' << their_lat_ << ' ' << their_lon_ << ' '
      << their_offset_ << ' ' << heard_ << '\n' << sent_ << '\n' << city_ << '\n';
    dirty_ = !Features::save(p, *this, "state", s.str());
    save_at_ = now + 60000;  // if it failed
    if (!dirty_) heard_saved_ = heard_;
}

void TwoSkies::forget(Platform &p, Brain &b) {
    // A different clock now. Where this one is, and whether to share it, stay.
    theirs_ = Theirs::Unknown;
    their_lat_ = their_lon_ = their_offset_ = 0;
    heard_ = 0;
    sent_.clear();
    ask_ = true;
    answer_ = dirty_ = false;
    if (mine_.known || !share_) save(p, b.now());
    else Features::remove(p, *this, "state");
}

void TwoSkies::share(Platform &p, Brain &b, bool yes) {
    if (share_ == yes) return;
    share_ = yes;
    b.pal.share_city = yes;
    save(p, b.now());
}

// ---- Between the clocks ----

// The weather service says where the city is. No other request is made for it.
void TwoSkies::find_place(Brain &b) {
    if (mine_.known && city_ != b.settings().city) {
        mine_ = {};
        dirty_ = true;
    }
    if (seen_weather_ == b.weather.version()) return;
    seen_weather_ = b.weather.version();
    const WeatherNow &w = b.weather.current();
    if (!b.weather.has_now() || !w.has_place) return;
    const Place now = {true, (int)lroundf(w.lat * 10), (int)lroundf(w.lon * 10)};
    if (mine_.known && now.lat10 == mine_.lat10 && now.lon10 == mine_.lon10 && city_ == b.settings().city) return;
    mine_ = now;
    city_ = b.settings().city;
    dirty_ = true;
}

std::string TwoSkies::message() const {
    if (!share_) return "2 0 0";
    if (!mine_.known) return "";
    return "1 " + std::to_string(whole(mine_.lat10)) + " " + std::to_string(whole(mine_.lon10));
}

bool TwoSkies::waiting(Brain &b) const {
    for (const Message &m : b.pal.link.outbox())
        if (m.kind == Kind::App && m.body.rfind("skies\n", 0) == 0) return true;
    return false;
}

void TwoSkies::tick(Platform &p, Brain &b, int64_t now) {
    b.pal.share_city = share_;
    b.pal.background = "skies\n";
    find_place(b);

    const TheirStatus &s = b.pal.theirs();
    if (s.at_utc > heard_) {
        heard_ = s.at_utc;
        if (theirs_ == Theirs::Place && (their_offset_ != s.utc_offset_min || heard_ - heard_saved_ >= HEARD_EVERY_S)) dirty_ = true;
        their_offset_ = s.utc_offset_min;
    }

    // At most one of ours waits, however often things change while they're off.
    if (b.pal.link.pairing().ready() && now >= send_at_) {
        const std::string m = message();
        if (!m.empty() && (m != sent_ || ask_ || answer_) && b.utc() && !waiting(b)) {
            const int offset = local_offset_min(b.utc());
            send_at_ = now + 5000;
            if (b.features.send(p, b, *this, "1 " + std::to_string((int)ask_) + " " + m + " " + std::to_string(offset)) == Sent::Ok) {
                sent_ = m;
                ask_ = answer_ = false;
                dirty_ = true;
            } else {
                send_at_ = now + 60000;
            }
        }
    }
    if (dirty_ && now >= save_at_) save(p, now);
}

void TwoSkies::hear(Platform &p, Brain &b, const std::string &payload, int64_t sent_utc) {
    std::istringstream s(payload);
    int version, ask, state, lat, lon, offset;
    if (!(s >> version >> ask >> state >> lat >> lon >> offset) || version < 1) return;
    if (ask == 1) answer_ = true;
    if (state == 1 && std::abs(lat) <= 90 && std::abs(lon) <= 180) {
        theirs_ = Theirs::Place;
        their_lat_ = lat;
        their_lon_ = lon;
    } else if (state == 2) {
        theirs_ = Theirs::Private;
        their_lat_ = their_lon_ = 0;
        b.pal.forget_city();
    } else {
        return;
    }
    ask_ = false;
    if (sent_utc > heard_) {
        heard_ = sent_utc;
        their_offset_ = std::clamp(offset, -14 * 60, 14 * 60);
    }
    save(p, b.now());
}

// ---- The two skies ----

bool TwoSkies::here_known(Brain &b) const { return !b.features.off() && b.utc() && mine_.known; }
bool TwoSkies::there_known(Brain &b) const { return here_known(b) && theirs_ == Theirs::Place && b.pal.link.pairing().ready(); }

bool TwoSkies::same_sky() const {
    if (!mine_.known || theirs_ != Theirs::Place) return false;
    const float up = mine_.lat10 / 10.0f - their_lat_;
    float across = std::fabs(mine_.lon10 / 10.0f - their_lon_);
    if (across > 180) across = 360 - across;
    across *= cosf(their_lat_ * 0.01745f);
    return up * up + across * across <= 2.5f * 2.5f;  // about 280 km, or 10 minutes of sun
}

int TwoSkies::offset_min(Brain &, bool there, int64_t utc) const { return there ? their_offset_ : local_offset_min(utc); }
int64_t TwoSkies::heard_at(Brain &) const { return heard_; }

SkySide TwoSkies::side(Brain &b, bool there, int64_t utc) const {
    const SunAt at = there ? sun_at((float)their_lat_, (float)their_lon_, utc) : sun_at(mine_.lat10 / 10.0f, mine_.lon10 / 10.0f, utc);
    SkySide s;
    s.height = at.height;
    s.east = at.east;
    const int hour = (int)(((utc + offset_min(b, there, utc) * 60) % 86400 + 86400) % 86400 / 3600);
    s.lamp = at.height < -2 && hour >= 6 && hour < 23;
    return s;
}

SkyScene TwoSkies::scene(Brain &b, bool resting) const {
    SkyScene s;
    if (!here_known(b)) return s;
    const int64_t utc = b.utc();
    s.known = true;
    s.left = side(b, false, utc);
    s.left.home = true;
    if (b.weather.has_now() && !b.weather.stale(b.now())) s.left.weather = b.weather.current().sky;
    if (pretend_[0] >= 0) s.left.weather = (Sky)pretend_[0];
    if (there_known(b)) {
        s.together = same_sky();
        s.split = resting && !s.together;
        s.right = side(b, true, utc);
        s.right.home = true;
        const TheirStatus &t = b.pal.theirs();
        if (t.has_weather && utc - t.at_utc < QUIET_S) s.right.weather = t.sky;  // older than that is a guess
        if (pretend_[1] >= 0) s.right.weather = (Sky)pretend_[1];
        s.right.falling = s.right.weather == Sky::Rain || s.right.weather == Sky::Snow;
    }
    // Waking the clock at night shouldn't light the room, even under a midnight sun.
    if (b.quiet()) {
        s.left.sun = false;
        s.left.height = std::min(s.left.height, -8.0f);
    }
    return s;
}

SunDay TwoSkies::day(Brain &b, bool there, int ago) const {
    const int64_t offset = offset_min(b, there, b.utc()) * 60, local = b.utc() + offset;
    const int64_t midday = local - (local % 86400 + 86400) % 86400 + 43200 - offset - ago * 86400LL;
    return there ? sun_day((float)their_lat_, (float)their_lon_, midday) : sun_day(mine_.lat10 / 10.0f, mine_.lon10 / 10.0f, midday);
}

std::string TwoSkies::time_text(Brain &b, bool there, int64_t utc, int round_min) const {
    const int64_t local = utc + offset_min(b, there, utc) * 60, step = round_min * 60;
    const int minutes = (int)(((local + step / 2) / step * step % 86400 + 86400) % 86400 / 60);
    const int h = minutes / 60;
    char s[12];
    snprintf(s, sizeof s, "%d:%02d %s", h % 12 ? h % 12 : 12, minutes % 60, h >= 12 ? "PM" : "AM");
    return s;
}

std::string TwoSkies::their_time(Brain &b) const {
    if (!there_known(b) || same_sky()) return "";
    const int64_t local = b.utc() + their_offset_ * 60;
    const int minutes = (int)((local % 86400 + 86400) % 86400 / 60), h = minutes / 60;  // never rounded up
    char s[12];
    snprintf(s, sizeof s, "%d:%02d %s", h % 12 ? h % 12 : 12, minutes % 60, h >= 12 ? "PM" : "AM");
    return s;
}

std::string TwoSkies::line(Brain &b) const {
    if (!here_known(b)) return "";
    const int64_t utc = b.utc();
    if (there_known(b) && !same_sky()) {
        const int64_t age = utc - heard_at(b);
        if (heard_at(b) && age >= QUIET_S) return "HEARD " + ago(age);
        std::string city = b.pal.theirs().city;
        for (char &c : city) c = (char)toupper((unsigned char)c);
        return city.size() <= 14 ? city : "";
    }
    const SunDay today = day(b, false);
    if (today.kind == SunDay::Kind::AlwaysUp) return "SUN UP ALL DAY";
    if (today.kind == SunDay::Kind::AlwaysDown) return "NO SUN TODAY";
    if (utc < today.rise) return "SUNRISE " + time_text(b, false, today.rise);
    if (utc < today.set) return "SUNSET " + time_text(b, false, today.set);
    const SunDay next = day(b, false, -1);
    return next.kind == SunDay::Kind::Normal ? "SUNRISE " + time_text(b, false, next.rise) : "";
}

// me LAT LON | them LAT LON OFFSET | weather MINE THEIRS | share on
std::string TwoSkies::debug(Platform &p, Brain &b, const std::string &cmd) {
    std::istringstream s(cmd);
    std::string what, word;
    float lat = 0, lon = 0;
    s >> what;
    if (what == "me" && s >> lat >> lon) { mine_ = {true, (int)lroundf(lat * 10), (int)lroundf(lon * 10)}; city_ = b.settings().city; dirty_ = true; }
    if (what == "them" && s >> lat >> lon >> their_offset_) { theirs_ = Theirs::Place; their_lat_ = (int)lroundf(lat); their_lon_ = (int)lroundf(lon); }
    if (what == "weather") s >> pretend_[0] >> pretend_[1];
    if (what == "share" && s >> word) share(p, b, word == "on");
    const SunAt at = sun_at(mine_.lat10 / 10.0f, mine_.lon10 / 10.0f, b.utc());
    std::ostringstream out;
    out << "sharing=" << share_ << " here=" << mine_.known << " there=" << (int)theirs_ << " same=" << same_sky() << " sun=" << lroundf(at.height)
        << " time='" << their_time(b) << "' line='" << line(b) << "'";
    return out.str();
}
