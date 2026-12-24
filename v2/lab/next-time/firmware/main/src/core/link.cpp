#include "link.h"
#include <cstdlib>
#include <sstream>

static constexpr int64_t CONNECT_MS = 10000, RESEND_MS = 10000, RECHECK_MS = 10 * 60 * 1000;
static constexpr int64_t PING_MS = 25000, SILENCE_MS = 60000, REJOIN_MS = 60000;
static constexpr uint32_t MAX_EARLY = 64;

static std::string file(const char *box, uint32_t n) { return box + std::to_string(n); }

// ---- A message as bytes: version, kind, time, body ----

static std::string encode(const Message &m) {
    std::string s = {1, (char)m.kind};
    for (int i = 0; i < 8; i++) s += (char)(m.sent_utc >> (i * 8) & 255);
    return s + m.body;
}
static bool decode(const std::string &s, uint32_t number, Message &m) {
    if (s.size() < 10 || s[0] != 1 || s[1] < 0) return false;  // kinds from newer firmware are taken, then dropped by Features
    m.number = number;
    m.kind = (Kind)s[1];
    uint64_t t = 0;
    for (int i = 0; i < 8; i++) t |= (uint64_t)(uint8_t)s[2 + i] << (i * 8);
    m.sent_utc = (int64_t)t;
    m.body = s.substr(10);
    return true;
}

// ---- Saving ----

bool Link::save_state(Platform &p) {
    const uint32_t oldest_in = inbox_.empty() ? next_in_ : inbox_.front().number;
    const uint32_t oldest_out = outbox_.empty() ? next_out_ : outbox_.front().number;
    std::ostringstream s;
    s << next_in_ << ' ' << oldest_in << ' ' << next_out_ << ' ' << oldest_out;
    return p.saveFile("link", s.str());
}

void Link::begin(Platform &p) {
    const std::string saved = p.loadText("pair", "");  // "A code" or "B code"
    if (saved.size() < 3 || !pairing_.set(saved.substr(2), saved[0] == 'A')) return;
    uint32_t oldest_in = 1, oldest_out = 1;
    std::istringstream s(p.loadFile("link"));
    if (!(s >> next_in_ >> oldest_in >> next_out_ >> oldest_out)) next_in_ = next_out_ = oldest_in = oldest_out = 1;

    for (uint32_t n = oldest_in; n < next_in_; n++) {  // missing ones were shown already
        Message m;
        if (decode(p.loadFile(file("in", n)), n, m)) inbox_.push_back(m);
    }
    for (uint32_t n = oldest_out; n < next_out_; n++) {
        // Usually a missing one was confirmed just before the power went, and
        // will be ignored as a repeat. If not, say so rather than get stuck.
        Message m;
        if (!decode(p.loadFile(file("out", n)), n, m)) m = {n, Kind::Lost, 0, ""};
        outbox_.push_back(m);
    }
}

void Link::wipe(Platform &p) {
    close(p);
    for (const Message &m : inbox_) p.removeFile(file("in", m.number));
    for (const Message &m : outbox_) p.removeFile(file("out", m.number));
    p.removeFile("link");
    const unsigned connections = connections_;
    *this = Link();
    connections_ = connections;  // so the next one is still seen as new
}

bool Link::pair(Platform &p, const std::string &code, bool first) {
    Pairing next;
    if (!next.set(code, first)) return false;
    if (pairing_.ready() && next.my_box() == pairing_.my_box()) return true;  // same as before
    wipe(p);
    pairing_ = next;
    p.saveText("pair", (first ? "A " : "B ") + code);
    return true;
}

void Link::unpair(Platform &p) {
    wipe(p);
    p.saveText("pair", "");
}

// ---- Sending ----

size_t Link::whole(const std::deque<Message> &box) {
    size_t n = 0;
    for (const Message &m : box) n += m.part() == 0;
    return n;
}

Sent Link::send(Platform &p, Kind kind, const std::string &body, int64_t utc) { return send_all(p, kind, {body}, utc); }

Sent Link::send_all(Platform &p, Kind kind, const std::vector<std::string> &bodies, int64_t utc) {
    if (!pairing_.ready()) return Sent::NotPaired;
    for (const std::string &b : bodies) if (b.size() > MAX_BODY) return Sent::TooLong;
    if (whole(outbox_) >= MAX_WAITING || outbox_.size() + bodies.size() > MAX_PIECES) return Sent::Full;
    // Nothing counts as sent until next_out_ is saved, so a power cut part way
    // through leaves only files that are written over next time.
    const size_t was = outbox_.size();
    const uint32_t first = next_out_;
    bool ok = true;
    for (const std::string &b : bodies) {
        const Message m = {next_out_, kind, utc, b};
        if (!(ok = p.saveFile(file("out", m.number), encode(m)))) break;
        outbox_.push_back(m);
        next_out_++;
    }
    if (ok && save_state(p)) return Sent::Ok;
    while (outbox_.size() > was) outbox_.pop_back();
    for (uint32_t n = first; n <= next_out_; n++) p.removeFile(file("out", n));
    next_out_ = first;
    return Sent::NotSaved;
}

bool Link::push(Platform &p, const std::string &slot, const std::string &text) {
    return p.linkSend("SEND " + pairing_.their_box() + " " + slot + " " + pairing_.seal(p, slot, text));
}

bool Link::send_status(Platform &p, const std::string &text) { return connected() && push(p, "s", text); }

bool Link::take_status(std::string &text) {
    if (!status_new_) return false;
    status_new_ = false;
    text = status_;
    return true;
}

// ---- Receiving ----

void Link::done(Platform &p, uint32_t number) {
    for (auto i = inbox_.begin(); i != inbox_.end(); ++i) {
        if (i->number != number) continue;
        p.removeFile(file("in", number));
        inbox_.erase(i);
        break;
    }
    accept_held(p);  // there may be room now
}

// False means not yet: out of order, no room, or it couldn't be saved.
bool Link::accept(Platform &p, uint32_t number, const Held &held) {
    if (number != next_in_) return false;
    std::string text;
    Message m;
    if (!pairing_.open(file("m", number), held.data, text) || !decode(text, number, m)) {
        p.linkSend("DONE " + held.id);  // not from the other clock, or damaged. If real, it will be sent again
        return true;
    }
    // Once a voice note has begun, there is always room for the rest of it.
    if (m.part() == 0 && (whole(inbox_) >= MAX_WAITING || inbox_.size() >= MAX_PIECES)) return false;
    if (!p.saveFile(file("in", number), text)) return false;
    inbox_.push_back(m);
    next_in_++;
    if (!save_state(p)) {
        inbox_.pop_back();
        next_in_--;
        return false;
    }
    p.linkSend("DONE " + held.id);
    receipt_due_ = true;
    return true;
}

void Link::accept_held(Platform &p) {
    for (auto i = held_.find(next_in_); i != held_.end(); i = held_.find(next_in_)) {
        const Held h = i->second;
        const uint32_t number = i->first;
        if (!accept(p, number, h)) return;
        held_.erase(number);
    }
}

void Link::hear(Platform &p, const std::string &line, int64_t now) {
    heard_at_ = now;
    retry_.now();
    std::istringstream in(line);
    std::string word, slot;
    Held m;
    in >> word;
    if (word == "KEPT" && in >> slot && slot[0] == 'm') {
        auto t = trips_.find((uint32_t)strtoul(slot.c_str() + 1, nullptr, 10));
        if (t != trips_.end()) t->second.kept = true;
    }
    if (word != "MSG" || !(in >> m.id >> slot >> m.data)) return;

    if (slot[0] == 'm') {
        const uint32_t number = (uint32_t)strtoul(slot.c_str() + 1, nullptr, 10);
        if (number < next_in_) {  // a repeat, so our receipt may have been lost
            p.linkSend("DONE " + m.id);
            receipt_due_ = true;
        } else if (number - next_in_ < MAX_EARLY) {
            held_[number] = m;
            accept_held(p);
        }
        return;
    }
    p.linkSend("DONE " + m.id);
    std::string text;
    if (!pairing_.open(slot, m.data, text)) return;
    if (slot == "s") {
        status_ = text;
        status_new_ = true;
    } else if (slot == "r") {
        const uint32_t have = (uint32_t)strtoul(text.c_str(), nullptr, 10);  // they have all before this
        if (have > next_out_) return;
        bool changed = false;
        while (!outbox_.empty() && outbox_.front().number < have) {
            p.removeFile(file("out", outbox_.front().number));
            trips_.erase(outbox_.front().number);
            outbox_.pop_front();
            changed = true;
        }
        if (changed) save_state(p);
    }
}

// ---- The connection ----

void Link::close(Platform &p) {
    if (state_ != State::Down) p.linkClose();
    state_ = State::Down;
    held_.clear();   // the relay will send these again
    trips_.clear();  // and we will send ours again
}

void Link::tick(Platform &p, const std::string &relay, bool online, int64_t now) {
    if (!pairing_.ready() || !online || relay.empty()) {
        if (state_ != State::Down) restart(p);
        return;
    }
    if (state_ == State::Down) {
        if (!retry_.due(now)) return;
        if (p.linkOpen(relay)) state_ = State::Connecting;
        else retry_.failed(now);
        since_ = now;
        return;
    }
    const Poll status = p.linkStatus();
    const bool slow = state_ == State::Connecting ? now - since_ > CONNECT_MS : now - heard_at_ > SILENCE_MS;
    if (status == Poll::Failed || slow || (state_ == State::Up && status != Poll::Ok)) {
        close(p);
        retry_.failed(now);
        return;
    }
    if (state_ == State::Connecting) {
        if (status != Poll::Ok || !p.linkSend("JOIN " + pairing_.my_box())) return;
        state_ = State::Up;
        connections_++;
        heard_at_ = joined_at_ = now;
        pinged_at_ = now - PING_MS;  // ask at once, to be sure it is really there
        receipt_due_ = next_in_ > 1;
    }

    std::string line;
    for (int i = 0; i < 8 && p.linkReceive(line); i++) hear(p, line, now);

    if (receipt_due_ && push(p, "r", std::to_string(next_in_))) receipt_due_ = false;
    for (const Message &m : outbox_) {
        Trip &t = trips_[m.number];
        if (t.sent_at >= 0 && now - t.sent_at < (t.kept ? RECHECK_MS : RESEND_MS)) continue;
        if (push(p, file("m", m.number), encode(m))) t = {now, false};
        break;  // one at a time, to keep the screen moving
    }
    // Join again now and then. The relay repeats anything we haven't dealt with,
    // so a clock can't end up connected but never told about its messages.
    if (now - joined_at_ >= REJOIN_MS && p.linkSend("JOIN " + pairing_.my_box())) {
        joined_at_ = now;
        receipt_due_ = next_in_ > 1;
    }
    if (now - pinged_at_ >= PING_MS && p.linkSend("PING")) pinged_at_ = now;
}
