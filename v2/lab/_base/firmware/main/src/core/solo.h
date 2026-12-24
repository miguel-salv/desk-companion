// Star Lines against Kirby. Works with no Wi-Fi and no other clock.
#pragma once
#include "platform.h"
#include "star_lines.h"

class Solo {
public:
    static constexpr int64_t THINK_MS = 1100;

    void begin(Platform &p);
    void start(Platform &p);                // a new game. The two take turns to go first
    bool play(Platform &p, int spot);       // your move
    bool tick(Platform &p, int64_t now);    // true when Kirby has just moved

    int me() const { return kirby_first_ ? 1 : 0; }
    bool my_turn() const { return !board.over() && board.turn() == me(); }
    int my_score() const { return board.score(me()); }
    int kirby_score() const { return board.score(1 - me()); }
    int won = 0, lost = 0;
    unsigned version() const { return version_; }

    StarLines board;

private:
    void moved(Platform &p);
    bool kirby_first_ = false;
    int64_t think_until_ = -1;
    unsigned version_ = 0;
};
