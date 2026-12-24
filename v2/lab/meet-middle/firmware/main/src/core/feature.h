// A feature that plugs into the clock without the rest having to know about it.
// It has a logic half (this file, no LVGL) and usually a screen (ui/more.h).
//
// Rules for a feature:
// - tick() must return in under a millisecond. Never wait for anything.
// - It can't stop the time, alarm or timer: those run first, every tick.
// - Anything it saves goes through Features::save, so its names can't clash.
// - Messages between clocks may arrive late, or days apart, but once and in order.
#pragma once
#include <cstdint>
#include <memory>
#include <string>
#include <vector>
#include "link.h"
#include "platform.h"

class Brain;

class Feature {
public:
    virtual ~Feature() = default;
    virtual const char *tag() const = 0;  // 1 to 6 lower-case letters. Never change it once used
    virtual void begin(Platform &, Brain &) {}
    virtual void tick(Platform &, Brain &, int64_t /*now*/) {}
    // From the same feature on the other clock. sent_utc is 0 if it didn't know the time.
    // This is called at night too: it's up to the feature to stay dark and silent then.
    virtual void hear(Platform &, Brain &, const std::string & /*payload*/, int64_t /*sent_utc*/) {}
    virtual void forget(Platform &, Brain &) {}  // the clocks were paired afresh: drop what was shared
    virtual std::string news(Brain &) { return ""; }     // a few words for its tile in More, or ""
    virtual std::string debug(Platform &, Brain &, const std::string &) { return ""; }  // for scripts and tests
};

class Features {
public:
    static constexpr int BAD_STARTS = 3;            // this many in a row...
    static constexpr int64_t SETTLED_MS = 60000;    // ...each shorter than this, and features stay off
    static constexpr size_t LEAVE_FREE = 8;         // outbox places kept for notes, voices and his visits
    static constexpr size_t MAX_PAYLOAD = Link::MAX_BODY - 16;

    void add(std::unique_ptr<Feature> f) { all_.push_back(std::move(f)); }
    void begin(Platform &p, Brain &b);
    void tick(Platform &p, Brain &b, int64_t now);
    void forget(Platform &p, Brain &b);

    bool off() const { return off_; }             // too many crashes. The clock itself carries on
    void try_again(Platform &p, Brain &b);
    const std::vector<std::unique_ptr<Feature>> &all() const { return all_; }
    Feature *find(const std::string &tag) const;

    // To the same feature on the other clock. Full if too much is waiting: keep
    // what you wanted to say, combine it with anything newer, and try later.
    Sent send(Platform &p, Brain &b, const Feature &from, const std::string &payload);

    static bool save(Platform &p, const Feature &f, const std::string &name, const std::string &data);
    static std::string load(Platform &p, const Feature &f, const std::string &name);
    static void remove(Platform &p, const Feature &f, const std::string &name);

private:
    std::vector<std::unique_ptr<Feature>> all_;
    bool off_ = false, settled_ = false;
    int64_t began_ = 0;
};

// Every feature in this copy of the firmware. Written in all_features.cpp.
void install_features(Features &);
