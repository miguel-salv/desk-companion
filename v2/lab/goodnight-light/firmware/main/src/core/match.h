// A game of Star Lines between the two clocks, one turn at a time. A turn can
// take a second or a week.
//
// Every message carries the whole game, so a lost one doesn't matter. Of two
// games, both clocks keep the later round, then the lower id, then the one with
// more moves. So they always end up with the same one, even if both people
// start a new game at the same moment.
#pragma once
#include <string>
#include "platform.h"
#include "star_lines.h"

class Match {
public:
    static constexpr int64_t NUDGE_GAP_MS = 60000;
    enum class News { None, Turn, Nudge, Over };

    void begin(Platform &p);
    void forget(Platform &p);  // the clocks were paired afresh

    bool started() const { return round_ > 0 && !board.moves().empty(); }
    int me() const { return i_started_ ? 0 : 1; }
    bool my_turn() const { return board.over() || !started() || board.turn() == me(); }  // over: either may start again
    int my_score() const { return board.score(me()); }
    int their_score() const { return board.score(1 - me()); }
    int won = 0, lost = 0;

    bool play(Platform &p, int spot);         // the first move of a new game starts it
    void clear() { fresh_ = board.over(); }   // show an empty sky, ready to start again
    bool fresh() const { return fresh_ || !started(); }
    int next_golden() const { return next_golden_; }

    // Something to send, or "". Call sent() once it is safely in the outbox.
    std::string to_send() const { return unsent_ ? text(nudge_) : ""; }
    void sent(Platform &p, int64_t now);
    bool nudge(int64_t now);                  // false if one went less than a minute ago
    bool can_nudge(int64_t now) const { return started() && !my_turn() && (sent_at_ < 0 || now - sent_at_ >= NUDGE_GAP_MS); }

    News hear(Platform &p, const std::string &message, bool sending);
    unsigned version() const { return version_; }  // goes up when the board changes

    StarLines board;

private:
    std::string text(bool nudge) const;
    void save(Platform &p);
    void count_result();
    void choose_golden(Platform &p);

    uint32_t round_ = 0, id_ = 0;
    int next_golden_ = 0;
    bool i_started_ = false, unsent_ = false, nudge_ = false, fresh_ = false;
    int64_t sent_at_ = -1;
    unsigned version_ = 0;
};
