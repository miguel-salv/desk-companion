#include "solo.h"
#include <sstream>

void Solo::begin(Platform &p) {
    std::istringstream s(p.loadFile("solo"));
    int won_was, lost_was, golden;
    bool first;
    std::string moves;
    if (s >> won_was >> lost_was >> first >> golden) {
        s >> moves;  // empty if nobody had moved yet
        if (board.load(golden, moves)) {
            won = won_was;
            lost = lost_was;
            kirby_first_ = first;
            return;
        }
    }
    kirby_first_ = true;  // so that start() gives you the first go
    start(p);
}

void Solo::moved(Platform &p) {
    if (board.over()) {
        won += my_score() > kirby_score();
        lost += my_score() < kirby_score();
    }
    think_until_ = -1;
    version_++;
    std::ostringstream s;
    s << won << ' ' << lost << ' ' << kirby_first_ << ' ' << board.golden() << ' ' << board.moves();
    p.saveFile("solo", s.str());
}

void Solo::start(Platform &p) {
    uint8_t r = 0;
    p.randomBytes(&r, 1);
    kirby_first_ = !kirby_first_;
    board.start(r % StarLines::SPOTS);
    moved(p);
}

bool Solo::play(Platform &p, int spot) {
    if (!my_turn() || !board.play(spot)) return false;
    moved(p);
    return true;
}

bool Solo::tick(Platform &p, int64_t now) {
    if (board.over() || board.turn() == me()) return false;
    if (think_until_ < 0) think_until_ = now + THINK_MS;
    if (now < think_until_) return false;
    uint32_t r = 0;
    p.randomBytes((uint8_t *)&r, sizeof r);
    board.play(board.kirby(r));
    moved(p);
    return true;
}
