// Slow Catch: one comet, thrown between the two clocks. A throw can take a
// second or a week to land. slow_catch_flight.cpp has how it flies.
//
// There is always exactly one comet, because all either clock keeps is how many
// throws there have been. The clock that made the pairing code has it before
// the first throw, so with an even number it is there and with an odd number it
// is on the other one. Only the clock that has it can add one, and of two
// numbers the higher is right. Nothing lost, repeated, late or saved twice can
// make a second comet, and a clock that missed a throw is told again.
#pragma once
#include <vector>
#include "feature.h"

// Pixels, pixels a second, and hundredths of a turn rate. Both clocks work out
// the same flight from it.
struct Throw {
    int n = 0;                  // the first one is 1
    int x = 0, y = 0;           // where it left the finger
    int vx = 0, vy = 0, bend = 0;
    int colour = 0, sky = 0;    // sky: what it was thrown through, see Through
};
enum class Through { Nothing, Rain, Snow, Wind, Night };
constexpr int COMET_COLOURS = 5, THROUGHS = 5;

class Flight {
public:
    static constexpr int STEP_MS = 10, EDGE = 22, FLOOR = 246;
    static constexpr int HOOK_X = 404, HOOK_Y = 196;    // where it hangs on the clock page
    static constexpr int MOUTH_X = 240, MOUTH_Y = 204;  // Kirby's
    static constexpr int LONGEST_MS = 4000;             // to get off the screen, or it falls back

    float x = 0, y = 0, vx = 0, vy = 0;

    static Flight thrown(const Throw &t);     // from the finger, off the edge
    static bool leaves(const Throw &t);       // or it was too gentle, and comes back
    static Flight arriving(const Throw &t);   // in at the far edge, and on to the hook
    static Flight to_kirby(const Throw &t);   // the same, but he catches it
    static Flight home(float x, float y, float vx, float vy);  // back to the hook

    void step();
    bool over() const { return stage_ == Stage::Over; }
    bool gone() const { return x < -EDGE || x > 480 + EDGE || y < -EDGE; }
    int ms() const { return ms_; }
    int bounces() const { return bounces_; }  // on the clouds
    bool bumped() const { return bumped_; }   // off Kirby's head, on some throws

private:
    enum class Stage { Free, Head, Bounced, Home, Over };
    static Flight enter(const Throw &t);
    void go_home() { stage_ = Stage::Home; since_ = 0; }
    Stage stage_ = Stage::Free;
    float spin_ = 0, tx_ = HOOK_X, ty_ = HOOK_Y;
    int ms_ = 0, since_ = 0, bounces_ = 0, skips_ = 1;
    bool guided_ = false, head_ = false, bumped_ = false, mouth_ = false;
};

// A finger on the comet. It has to rest there a moment before the comet comes
// with it, so a quick swipe that happens to start there still changes rooms.
class Grip {
public:
    static constexpr int HOLD_MS = 180, SLOP = 14, COLOUR_MS = 900, WEAKEST = 220;
    enum class State { None, Maybe, Held };

    void down(int x, int y, int64_t t);
    State move(int x, int y, int64_t t);
    void drop() { state_ = State::None; }
    State state() const { return state_; }
    int64_t held_ms(int64_t t) const { return state_ == State::Held ? t - held_at_ : 0; }
    // Fills in the speed and bend. False if it was let go rather than thrown.
    bool release(int64_t t, Throw &out);

private:
    struct Point { int x, y; int64_t t; };
    Point at(int64_t t) const;
    State state_ = State::None;
    std::vector<Point> trail_;
    int64_t held_at_ = 0;
};

class SlowCatch : public Feature {
public:
    static constexpr size_t KEEP = 7;
    static constexpr int64_t RETRY_MS = 5000, ASK_MS = 20 * 60 * 60 * 1000LL, UNKNOWN_MS = 60 * 60 * 1000, SETTLE_MS = 10 * 60 * 1000;

    const char *tag() const override { return "catch"; }
    void begin(Platform &p, Brain &b) override;
    void tick(Platform &p, Brain &b, int64_t now) override;
    void hear(Platform &p, Brain &b, const std::string &payload, int64_t sent_utc) override;
    void forget(Platform &p, Brain &b) override;
    std::string news(Brain &b) override;
    std::string debug(Platform &p, Brain &b, const std::string &cmd) override;

    bool linked() const { return linked_; }          // no: the comet is here, to play with Kirby
    bool known() const { return !linked_ || n_ >= 0; }  // no: still asking the other clock
    bool here() const { return !linked_ || (n_ >= 0 && (n_ % 2 == 0) == first_); }
    bool arriving() const { return linked_ && here() && !seen_; }  // it hasn't flown in yet
    bool on_its_way(Brain &b) const;                 // thrown, and not on the other clock yet
    int count() const { return linked_ && n_ > 0 ? n_ : 0; }
    const std::vector<Throw> &throws() const { return throws_; }  // the last few, oldest first
    bool only_ours_waiting(Brain &b) const;

    bool throw_it(Platform &p, Throw t);  // false: not ours to throw, or it couldn't be saved
    void landed(Platform &p);
    static Through through(Brain &b);     // what is outside now

private:
    bool save(Platform &p);
    std::string payload() const;

    bool linked_ = false, first_ = false, seen_ = true;
    int n_ = -1;          // throws so far. -1: this clock has lost track, or never knew
    uint32_t pair_ = 0;   // which pairing this belongs to
    std::vector<Throw> throws_;
    bool sent_ = true;    // the last throw is in the outbox, or further. If not, it still has to go
    bool tell_ = false, unsaved_ = false;
    int64_t retry_at_ = 0, asked_at_ = 0, save_at_ = 0;
};
