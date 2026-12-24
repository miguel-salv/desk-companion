// One pull of the lantern at bedtime: this clock goes dim, and a small light
// hangs in the other clock's sky until morning.
//
// Each clock tells the other only about its own light, and the latest word
// wins, so both people can do it at once. A light shows while it is night at
// either end, and is over once both mornings have come. Anything that arrives
// later than that is dropped.
#pragma once
#include "feature.h"

class GoodnightLight : public Feature {
public:
    static constexpr int BEDTIME_ENDS = 5;            // the lantern is out from 8 PM until 5 AM
    static constexpr int64_t UNDO_MS = 8000;          // nothing is sent until this has passed
    static constexpr int64_t RETRY_MS = 5000;
    static constexpr int64_t LINGER_S = 5 * 3600;     // unseen by morning: wait for a touch, until noon
    static constexpr int64_t LONGEST_S = 25 * 3600;   // from one bedtime to the next morning, on the day the clocks go back
    static constexpr int64_t AHEAD_S = 15 * 60;       // how far apart the two clocks may be

    const char *tag() const override { return "gnight"; }
    void begin(Platform &p, Brain &b) override;
    void tick(Platform &p, Brain &b, int64_t now) override;
    void hear(Platform &p, Brain &b, const std::string &payload, int64_t sent_utc) override;
    void forget(Platform &p, Brain &) override;
    std::string news(Brain &) override { return lit_ ? "LIT" : ""; }
    std::string debug(Platform &p, Brain &b, const std::string &cmd) override;

    bool bedtime(Brain &b) const;     // the lantern is out
    bool pull(Brain &b);              // goodnight. False if it isn't bedtime
    void take_back(Platform &p);      // any time later the same night

    bool undoing() const { return pulled_at_ >= 0; }  // just pulled: a touch takes it back
    bool given() const { return undoing() || (mine_.said && !mine_.back); }
    bool lit() const { return lit_; }                 // their light, in our sky
    bool both() const { return lit_ && mine_.said && !mine_.back; }
    bool waiting(Brain &b) const { return unsent_ || on_the_way(b); }  // they can't have it yet
    unsigned undone() const { return undone_; }       // goes up when a touch takes one back

    static int64_t next_morning(int64_t utc);         // 7 AM here, the first after this

private:
    struct Mine { int64_t said = 0, ends = 0; bool back = false; };
    struct Theirs { int64_t said = 0, ends = 0; bool in_time = false; };

    void save(Platform &p);
    void look_at_the_time(Platform &p, Brain &b);
    void send(Platform &p, Brain &b, int64_t now);
    bool on_the_way(Brain &b) const;

    Mine mine_;
    Theirs theirs_;
    bool unsent_ = false;
    bool told_ = false;   // they may be holding a light of ours
    bool lit_ = false;
    int64_t pulled_at_ = -1, retry_at_ = 0, looked_ = 0;
    unsigned undone_ = 0;
};
