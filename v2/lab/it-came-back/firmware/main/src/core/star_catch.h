// Rules of the star catching game, separate from how it is drawn.
#pragma once
#include <cstdint>

class StarCatch {
public:
    static constexpr int STARS = 2, LIVES = 3, STAR = 32;
    static constexpr int PLAYER = 128;  // width and height
    static constexpr int STEP_MS = 33;

    enum class State { Menu, Playing, Over };
    enum class Event { None, Caught, SpeedUp, Missed, Over };
    struct Star { int x, y; };

    StarCatch(int width, int height, int player_y)
        : w_(width), h_(height), player_y_(player_y) {}

    void start();
    void quit() { state = State::Menu; }
    void move_to(int centre_x);
    Event step();

    State state = State::Menu;
    int score = 0, lives = LIVES, speed = 0;
    int last = 0, high = 0;
    bool new_high = false;
    int player_x = 0;
    Star stars[STARS] = {};

private:
    void drop(int i);
    int w_, h_, player_y_;
    uint32_t seed_ = 12345;
};
