// The smallest useful feature: a count that both clocks share. It shows how to
// save, send, combine what is waiting, and join two counts made while apart.
// Kept here only to test the feature layer: weather-way sends nothing this way.
#pragma once
#include "core/feature.h"

class Example : public Feature {
public:
    const char *tag() const override { return "ex"; }
    void begin(Platform &p, Brain &) override;
    void tick(Platform &p, Brain &b, int64_t now) override;
    void hear(Platform &p, Brain &b, const std::string &payload, int64_t sent_utc) override;
    void forget(Platform &p, Brain &) override;
    std::string news(Brain &) override { return mine_ + theirs_ ? std::to_string(mine_ + theirs_) : ""; }
    std::string debug(Platform &p, Brain &, const std::string &cmd) override;

    void add_one(Platform &p) { mine_++; unsent_ = true; save(p); }
    int mine() const { return mine_; }
    int theirs() const { return theirs_; }

private:
    void save(Platform &p);
    // Each clock only ever changes its own number, so there is nothing to argue about.
    int mine_ = 0, theirs_ = 0;
    bool unsent_ = false;
    int64_t retry_at_ = 0;
};
