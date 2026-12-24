#include "feature.h"
#include "brain.h"

static std::string file(const Feature &f, const std::string &name) { return std::string("f-") + f.tag() + "-" + name; }

bool Features::save(Platform &p, const Feature &f, const std::string &name, const std::string &data) { return p.saveFile(file(f, name), data); }
std::string Features::load(Platform &p, const Feature &f, const std::string &name) { return p.loadFile(file(f, name)); }
void Features::remove(Platform &p, const Feature &f, const std::string &name) { p.removeFile(file(f, name)); }

Feature *Features::find(const std::string &tag) const {
    for (auto &f : all_) if (tag == f->tag()) return f.get();
    return nullptr;
}

// If a feature crashes the clock, it starts again by itself. If that keeps
// happening, start without any features, so there is always a working clock.
void Features::begin(Platform &p, Brain &b) {
    if (all_.empty()) install_features(*this);
    began_ = p.nowMs();
    settled_ = false;
    const int starts = p.crashed() ? p.loadInt("feat_starts", 0) : 0;  // unplugging it is not a crash
    off_ = starts >= BAD_STARTS;
    if (off_) return;
    p.saveInt("feat_starts", starts + 1);
    for (auto &f : all_) f->begin(p, b);
}

void Features::try_again(Platform &p, Brain &b) {
    p.saveInt("feat_starts", 0);
    begin(p, b);
}

void Features::tick(Platform &p, Brain &b, int64_t now) {
    if (!off_ && !settled_ && now - began_ >= SETTLED_MS) {
        settled_ = true;
        p.saveInt("feat_starts", 0);
    }
    // Messages for a feature this clock doesn't have are dropped, not kept, or
    // they would hold up everything behind them.
    Link &link = b.pal.link;
    for (size_t i = 0; i < link.inbox().size();) {
        const Message m = link.inbox()[i];
        if (m.kind < Kind::App) { i++; continue; }
        if (off_ && m.kind == Kind::App) { i++; continue; }  // it may only be off for a while
        const size_t end = m.body.find('\n');
        Feature *f = m.kind == Kind::App && end != std::string::npos ? find(m.body.substr(0, end)) : nullptr;
        // Marked as done first: if hearing it crashes the clock, it can't do so forever.
        link.done(p, m.number);
        if (f) f->hear(p, b, m.body.substr(end + 1), m.sent_utc);
    }
    if (off_) return;
    for (auto &f : all_) f->tick(p, b, now);
}

void Features::forget(Platform &p, Brain &b) {
    for (auto &f : all_) f->forget(p, b);
}

Sent Features::send(Platform &p, Brain &b, const Feature &from, const std::string &payload) {
    Link &link = b.pal.link;
    if (payload.size() > MAX_PAYLOAD) return Sent::TooLong;
    if (Link::whole(link.outbox()) + LEAVE_FREE >= Link::MAX_WAITING) return Sent::Full;
    return link.send(p, Kind::App, std::string(from.tag()) + "\n" + payload, b.utc());
}
