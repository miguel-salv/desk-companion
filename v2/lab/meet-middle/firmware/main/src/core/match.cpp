#include "match.h"
#include <sstream>

// "round id golden started-by-sender nudge moves"
std::string Match::text(bool nudge) const {
    std::ostringstream s;
    s << round_ << ' ' << id_ << ' ' << board.golden() << ' ' << i_started_ << ' ' << nudge << ' ' << board.moves();
    return s.str();
}

void Match::choose_golden(Platform &p) {
    uint8_t r = 0;
    p.randomBytes(&r, 1);
    next_golden_ = r % StarLines::SPOTS;
}

void Match::save(Platform &p) {
    std::ostringstream s;
    s << won << ' ' << lost << ' ' << unsent_ << ' ' << text(false);
    p.saveFile("match", s.str());
}

void Match::begin(Platform &p) {
    choose_golden(p);
    std::istringstream s(p.loadFile("match"));
    Match m;
    int golden, nudge;
    std::string moves;
    if (!(s >> m.won >> m.lost >> m.unsent_ >> m.round_ >> m.id_ >> golden >> m.i_started_ >> nudge >> moves)) return;
    if (!m.board.load(golden, moves)) return;
    m.next_golden_ = next_golden_;
    *this = m;
}

void Match::forget(Platform &p) {
    p.removeFile("match");
    const unsigned v = version_ + 1;
    *this = {};
    version_ = v;
    choose_golden(p);
}

void Match::count_result() {
    if (!board.over()) return;
    won += my_score() > their_score();
    lost += my_score() < their_score();
}

bool Match::play(Platform &p, int spot) {
    if (fresh()) {
        if (started() && !board.over()) return false;
        round_++;
        p.randomBytes((uint8_t *)&id_, sizeof id_);
        i_started_ = true;
        fresh_ = false;
        board.start(next_golden_);
        choose_golden(p);
    }
    if (board.turn() != me() || !board.play(spot)) return false;
    count_result();
    unsent_ = true;
    nudge_ = false;
    version_++;
    save(p);  // before sending, so a power cut can't lose the move
    return true;
}

void Match::sent(Platform &p, int64_t now) {
    unsent_ = nudge_ = false;
    sent_at_ = now;
    save(p);
}

bool Match::nudge(int64_t now) {
    if (!can_nudge(now)) return false;
    unsent_ = nudge_ = true;
    return true;
}

Match::News Match::hear(Platform &p, const std::string &message, bool sending) {
    std::istringstream s(message);
    uint32_t round, id;
    int golden;
    bool they_started, nudge;
    std::string moves;
    StarLines theirs;
    if (!(s >> round >> id >> golden >> they_started >> nudge >> moves) || !theirs.load(golden, moves) || !round) return News::None;

    const bool same = round == round_ && id == id_;
    const bool newer = round != round_ ? round > round_ : id != id_ ? id < id_ : moves.size() > board.moves().size();
    if (!newer) {
        const bool level = same && moves == board.moves();
        if (!level && !sending) unsent_ = true;  // they are behind, so tell them
        return level && nudge && board.turn() == me() && !board.over() ? News::Nudge : News::None;
    }
    board = theirs;
    round_ = round;
    id_ = id;
    i_started_ = !they_started;
    fresh_ = unsent_ = false;
    sent_at_ = -1;
    count_result();
    version_++;
    save(p);
    return board.over() ? News::Over : board.turn() == me() ? News::Turn : News::None;
}
