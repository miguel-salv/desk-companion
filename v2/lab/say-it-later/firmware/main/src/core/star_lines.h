// The rules of Star Lines. Two players take turns to claim a spot in the sky.
// Three of yours in a row, any direction, make a line worth 1 point. Lines
// through the golden spot are worth 2. When the sky is full, most points wins.
#pragma once
#include <cstdint>
#include <string>

class StarLines {
public:
    static constexpr int COLS = 6, ROWS = 4, SPOTS = COLS * ROWS;
    struct Line { int from, to, player, points; };  // from and to are its end spots

    void start(int golden) { golden_ = golden; moves_.clear(); }
    // Every move so far, one letter per spot. Player 0 goes first.
    bool load(int golden, const std::string &moves);
    const std::string &moves() const { return moves_; }

    int golden() const { return golden_; }
    int turn() const { return (int)moves_.size() % 2; }  // whose go it is: 0 or 1
    bool over() const { return moves_.size() == SPOTS; }
    int owner(int spot) const;  // -1 if free
    int last() const { return moves_.empty() ? -1 : moves_.back() - 'A'; }

    bool play(int spot);
    int gain(int spot, int player) const;  // points it would make now
    int score(int player) const;
    int lines(Line *out, int max) const;   // returns how many

    // Kirby's choice. He looks one move ahead, and is sometimes careless.
    int kirby(uint32_t random) const;
    static constexpr int CARELESS = 28;  // higher makes him easier to beat

private:
    int golden_ = 0;
    std::string moves_;
};
