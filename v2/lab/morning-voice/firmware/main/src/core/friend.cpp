#include "friend.h"
#include <ArduinoJson.h>
#include <algorithm>
#include <ctime>
#include <vector>

std::string ago(int64_t s) {
    if (s < 120) return "";
    if (s < 2 * 3600) return std::to_string(s / 60) + " MIN AGO";
    if (s < 48 * 3600) return std::to_string(s / 3600) + " HR AGO";
    return std::to_string(s / 86400) + " DAYS AGO";
}
static std::string with_age(const std::string &text, const Message &m, int64_t utc) {
    const std::string age = m.sent_utc && utc ? ago(utc - m.sent_utc) : "";
    return age.empty() ? text : text + "  " + age;
}

bool Friend::pair(Platform &p, const std::string &code, bool first) {
    const std::string before = link.pairing().my_box();
    if (!link.pair(p, code, first)) return false;
    if (link.pairing().my_box() == before) return true;
    theirs_ = {};
    match.forget(p);
    match_news_ = Match::News::None;
    reading_ = 0;
    toast_.clear();
    toast_until_ = away_until_ = visitor_until_ = -1;
    return true;
}

// ---- Sending ----

bool Friend::waiting_to_send(Kind kind) const {
    for (const Message &m : link.outbox()) if (m.kind == kind) return true;
    return false;
}

bool Friend::post(Platform &p, Kind kind, const std::string &body, int64_t utc) {
    return posted(link.send(p, kind, body, utc));
}

bool Friend::posted(Sent result) {
    if (result == Sent::Ok) {
        problem_.clear();
        return true;
    }
    problem_ = result == Sent::NotPaired ? "NOT PAIRED" : result == Sent::Full ? "TOO MANY WAITING"
             : result == Sent::TooLong ? "TOO BIG TO SEND" : "COULD NOT SAVE IT";
    problem_until_ = ms_ + 4000;
    return false;
}

bool Friend::say_hi(Platform &p, int64_t utc) {
    if (waiting_to_send(Kind::Hi) || ms_ - said_hi_at_ < HI_GAP_MS) return true;  // one is already on its way
    if (!post(p, Kind::Hi, "", utc)) return false;
    said_hi_at_ = ms_;
    return true;
}
bool Friend::send_note(Platform &p, const std::string &text, int64_t utc) {
    return post(p, Kind::Note, text.substr(0, NOTE_MAX), utc);
}
bool Friend::send_doodle(Platform &p, const std::string &data, int64_t utc) {
    return post(p, Kind::Doodle, data, utc);
}
bool Friend::send_voice(Platform &p, const std::string &packed, int64_t utc, bool morning) {
    const size_t each = Link::MAX_BODY - 2, parts = (packed.size() + each - 1) / each;
    std::vector<std::string> bodies;
    for (size_t i = 0; i < parts; i++) bodies.push_back(std::string{(char)i, (char)(parts | (morning ? 128 : 0))} + packed.substr(i * each, each));
    return parts && posted(link.send_all(p, Kind::Voice, bodies, utc));
}
bool Friend::send_kirby(Platform &p, int64_t utc, int64_t ms) {
    if (kirby_away() || waiting_to_send(Kind::Visit) || !post(p, Kind::Visit, "", utc)) return false;
    away_until_ = ms + AWAY_MS;
    return true;
}

// ---- Notes and doodles ----

// True for the start of something to read. A voice note only counts once every
// part is here.
bool Friend::to_read(size_t at) const {
    const Message &m = link.inbox()[at];
    if (m.kind != Kind::Voice) return m.kind == Kind::Note || m.kind == Kind::Doodle || m.kind == Kind::Lost;
    return !(m.morning() && hold_mornings) && whole_voice(at);
}

bool Friend::whole_voice(size_t at) const {
    const std::deque<Message> &in = link.inbox();
    const Message &m = in[at];
    if (m.kind != Kind::Voice || m.part() != 0 || at + m.parts() > in.size()) return false;
    for (int i = 0; i < m.parts(); i++)
        if (in[at + i].kind != Kind::Voice || in[at + i].number != m.number + i || in[at + i].part() != i || in[at + i].parts() != m.parts()) return false;
    return true;
}

// Parts that can never be completed, because one was lost (which is shown) or
// the power went while a voice note was being closed.
void Friend::drop_pieces(Platform &p) {
    const std::deque<Message> &in = link.inbox();
    for (size_t i = 0; i < in.size(); i++) {
        const Message &m = in[i];
        if (m.kind != Kind::Voice) continue;
        const bool follows = m.part() == 0 || (i && in[i - 1].kind == Kind::Voice && in[i - 1].number + 1 == m.number && in[i - 1].part() + 1 == m.part());
        const bool more = m.part() + 1 < m.parts();
        const bool broken_off = more && i + 1 < in.size() && in[i + 1].part() != m.part() + 1;
        if (follows && !broken_off) continue;
        link.done(p, m.number);
        return;  // one each tick is plenty
    }
}

int Friend::unread() const {
    int n = 0;
    for (size_t i = 0; i < link.inbox().size(); i++) n += to_read(i);
    return n;
}
const Message *Friend::reading() const {
    for (const Message &m : link.inbox()) if (reading_ && m.number == reading_) return &m;
    return nullptr;
}
std::string Friend::voice() const {
    const Message *first = reading();
    std::string all;
    if (!first || first->kind != Kind::Voice) return all;
    for (const Message &m : link.inbox())
        if (m.number >= first->number && m.number < first->number + first->parts() && m.kind == Kind::Voice) all += m.body.substr(2);
    return all;
}
void Friend::read_next() {
    for (size_t i = 0; i < link.inbox().size(); i++) {
        if (!to_read(i)) continue;
        reading_ = link.inbox()[i].number;
        return;
    }
}
void Friend::close_note(Platform &p) {
    const Message *m = reading();
    const uint32_t first = reading_, parts = m ? m->parts() : 0;
    for (uint32_t i = 0; i < parts; i++) link.done(p, first + i);
    reading_ = 0;
}

// ---- Visits ----

void Friend::send_visitor_home(Platform &p, int64_t utc) {
    if (!visitor()) return;
    visitor_until_ = -1;
    link.send(p, Kind::Home, "", utc);  // if this can't be sent, he makes his own way back
}

// ---- The game ----

void Friend::tick_match(Platform &p, const Now &now) {
    for (size_t i = 0; i < link.inbox().size();) {
        const Message m = link.inbox()[i];
        if (m.kind != Kind::Game) { i++; continue; }
        const Match::News news = match.hear(p, m.body, waiting_to_send(Kind::Game));
        if (news != Match::News::None) match_news_ = news;
        link.done(p, m.number);
    }
    const std::string text = match.to_send();
    if (text.empty() || now.ms < match_retry_at_) return;
    if (post(p, Kind::Game, text, now.utc)) match.sent(p, now.ms);
    else match_retry_at_ = now.ms + 5000;
}

// ---- Status ----

void Friend::share_status(Platform &p, const Weather &weather, const Now &now) {
    const bool joined = seen_connection_ != link.connections();
    if (!link.connected() || !now.utc) return;
    if (!joined && !answer_ && seen_weather_ == weather.version() && status_sent_ >= 0 &&
        now.ms - status_sent_ < STATUS_MS) return;
    JsonDocument doc;
    const time_t t = (time_t)now.utc;
    struct tm local, utc;
    localtime_r(&t, &local);
    gmtime_r(&t, &utc);
    local.tm_isdst = utc.tm_isdst = 0;
    doc["t"] = now.utc;
    doc["o"] = (int)((mktime(&local) - mktime(&utc)) / 60);
    doc["ask"] = joined;  // so a clock that has just started hears back at once
    if (weather.has_now() && !weather.stale(now.ms)) {
        doc["f"] = weather.current().temp_f;
        doc["k"] = (int)weather.current().sky;
        doc["c"] = weather.current().city.substr(0, 40);
    }
    std::string text;
    serializeJson(doc, text);
    if (!link.send_status(p, text)) return;
    seen_connection_ = link.connections();
    seen_weather_ = weather.version();
    status_sent_ = now.ms;
    answer_ = false;
}

void Friend::hear_status(const std::string &text) {
    JsonDocument doc;
    if (deserializeJson(doc, text)) return;
    TheirStatus s;
    s.at_utc = doc["t"] | (int64_t)0;
    if (s.at_utc <= theirs_.at_utc) return;  // old news
    s.utc_offset_min = std::clamp(doc["o"] | 0, -14 * 60, 14 * 60);
    s.has_weather = doc["f"].is<int>();
    s.temp_f = doc["f"] | 0;
    s.sky = (Sky)std::clamp(doc["k"] | 4, 0, 4);
    s.city = doc["c"] | "";
    theirs_ = s;
    if (doc["ask"] | false) answer_ = true;
}

std::string Friend::presence(int64_t utc) const {
    if (!link.pairing().ready()) return "NOT PAIRED";
    if (!link.connected()) return "NO LINK";
    if (!theirs_.at_utc || !utc) return "NOT SEEN YET";
    const int64_t age = utc - theirs_.at_utc;
    return age <= HERE_S ? "HERE NOW" : "SEEN " + ago(age);
}

std::string Friend::delivery(int64_t ms) const {
    if (ms < problem_until_ && !problem_.empty()) return problem_;
    const size_t n = Link::whole(link.outbox());
    if (n) return link.connected() ? std::to_string(n) + " ON THE WAY" : std::to_string(n) + " WAITING";
    return delivered_at_ >= 0 && ms - delivered_at_ < 10000 ? "DELIVERED" : "";
}

// ---- Deciding what to show, and when ----

// Several that waited together make one banner, "HI! X3", from the latest.
void Friend::show_hi(Platform &p, const Now &now) {
    std::vector<Message> all;
    for (const Message &m : link.inbox()) if (m.kind == Kind::Hi) all.push_back(m);
    for (size_t i = 0; i + 1 < all.size(); i++) link.done(p, all[i].number);
    toast_ = with_age(all.size() > 1 ? "HI! X" + std::to_string(all.size()) : "HI!", all.back(), now.utc);
    toast_number_ = all.back().number;
    toast_until_ = now.ms + TOAST_MS;
    chimes_++;
}

void Friend::tick(Platform &p, const std::string &relay, const Weather &weather, const Now &now) {
    ms_ = now.ms;
    link.tick(p, relay, now.online, now.ms);
    std::string text;
    if (link.take_status(text)) hear_status(text);
    share_status(p, weather, now);

    if (outbox_was_ && link.outbox().empty()) delivered_at_ = now.ms;
    outbox_was_ = link.outbox().size();

    if (away_until_ >= 0 && now.ms >= away_until_) away_until_ = -1;
    if (visitor_until_ >= 0 && now.ms >= visitor_until_) send_visitor_home(p, now.utc);

    if (toast_until_ >= 0 && now.ms >= toast_until_) {
        link.done(p, toast_number_);
        toast_.clear();
        toast_until_ = -1;
    }

    tick_match(p, now);
    drop_pieces(p);
    if (!match.my_turn() && match_news_ != Match::News::Over) match_news_ = Match::News::None;  // already answered
    if (watching_match && match_news_ != Match::News::Nudge) match_news_ = Match::News::None;

    // Kirby coming home makes no fuss, so it needn't wait for anything.
    for (const Message &m : link.inbox()) {
        if (m.kind != Kind::Home) continue;
        away_until_ = -1;
        link.done(p, m.number);
        break;
    }

    if (now.quiet || now.busy || composing || reading()) return;  // it will keep

    if (toast_until_ < 0) {
        for (const Message &m : link.inbox()) {
            if (m.kind != Kind::Hi && m.kind != Kind::Visit) continue;
            const bool late = m.sent_utc && now.utc && now.utc - m.sent_utc > AWAY_MS / 1000;
            if (m.kind == Kind::Visit && !late) {
                if (visitor()) continue;
                visitor_until_ = now.ms + VISIT_MS;
            }
            if (m.kind == Kind::Hi) {
                show_hi(p, now);
                break;
            }
            toast_ = with_age(late ? "KIRBY CAME BY" : "KIRBY IS HERE", m, now.utc);
            toast_number_ = m.number;
            toast_until_ = now.ms + TOAST_MS;
            chimes_++;
            break;
        }
    }
    if (toast_until_ < 0 && match_news_ != Match::News::None) {
        const int us = match.my_score(), them = match.their_score();
        const std::string result = std::to_string(us) + " TO " + std::to_string(them);
        toast_ = match_news_ == Match::News::Turn ? "STAR LINES: YOUR TURN"
               : match_news_ == Match::News::Nudge ? "THEY ARE WAITING FOR YOUR MOVE"
               : us > them ? "YOU WON STAR LINES " + result : us < them ? "THEY WON STAR LINES " + result
                                                                      : "STAR LINES: A TIE";
        toast_number_ = 0;  // not a message, so nothing to mark as shown
        toast_until_ = now.ms + TOAST_MS;
        match_news_ = Match::News::None;
        chimes_++;
    }
    // A note opens by itself, but not under someone's finger.
    if (toast_until_ < 0 && unread() && now.untouched_ms >= POLITE_MS) {
        read_next();
        chimes_++;
    }
}
