#include "star_catch.h"
#include <algorithm>

void StarCatch::drop(int i) {
    seed_ = seed_ * 1664525u + 1013904223u;
    const int margin = 20, lane = (w_ - margin * 2) / STARS;
    stars[i].x = margin + i * lane + (int)((seed_ >> 8) % (uint32_t)(lane - STAR));
    stars[i].y = -48 - i * 90;
}

void StarCatch::start() {
    score = 0;
    lives = LIVES;
    speed = 4;
    new_high = false;
    player_x = (w_ - PLAYER) / 2;
    for (int i = 0; i < STARS; i++) drop(i);
    state = State::Playing;
}

void StarCatch::move_to(int centre_x) {
    if (state == State::Playing)
        player_x = std::clamp(centre_x - PLAYER / 2, 0, w_ - PLAYER);
}

StarCatch::Event StarCatch::step() {
    if (state != State::Playing) return Event::None;
    Event event = Event::None;
    for (int i = 0; i < STARS; i++) {
        Star &s = stars[i];
        s.y += speed;
        const int dx = player_x + PLAYER / 2 - (s.x + STAR / 2);
        const int dy = player_y_ + PLAYER / 2 - (s.y + STAR / 2);
        const int reach = 74;
        if (dx * dx + dy * dy < reach * reach) {
            score++;
            const bool faster = score % 10 == 0;
            if (faster) speed++;
            event = faster ? Event::SpeedUp : Event::Caught;
            drop(i);
        } else if (s.y > h_) {
            event = Event::Missed;
            if (--lives <= 0) {
                state = State::Over;
                last = score;
                new_high = score > high;
                high = std::max(high, score);
                return Event::Over;
            }
            drop(i);
        }
    }
    return event;
}
