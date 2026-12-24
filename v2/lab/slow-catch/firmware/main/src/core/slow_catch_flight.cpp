#include <algorithm>
#include <cmath>
#include "slow_catch.h"

static constexpr float DT = Flight::STEP_MS / 1000.0f, GRAVITY = 170, FADE = 0.9f, W = 480;
static constexpr float PULL = 26, DRAG = 6.2f;  // of the hook: a little springy

Flight Flight::thrown(const Throw &t) {
    Flight f;
    f.x = (float)t.x; f.y = (float)t.y; f.vx = (float)t.vx; f.vy = (float)t.vy;
    f.spin_ = t.bend / 100.0f;
    return f;
}

bool Flight::leaves(const Throw &t) {
    Flight f = thrown(t);
    while (!f.gone() && f.ms_ < LONGEST_MS) f.step();
    return f.gone();
}

// The two skies are side by side, whichever way it was thrown. Off the right
// is in at the left. Off the top is down from the top, still going the same way.
Flight Flight::enter(const Throw &t) {
    Flight out = thrown(t), f;
    while (!out.gone() && out.ms_ < LONGEST_MS) out.step();
    f.vx = out.vx;
    f.vy = out.vy;
    f.y = std::clamp(out.y, 24.0f, (float)FLOOR);
    if (out.x < -EDGE) f.x = W + EDGE;
    else if (out.x > W + EDGE) f.x = -EDGE;
    else {
        f.x = out.vx > 40 ? 70 : out.vx < -40 ? W - 70 : std::clamp(out.x, 40.0f, W - 40);
        f.y = -EDGE;
        f.vy = std::max(140.0f, std::fabs(out.vy));
    }
    f.spin_ = t.bend / 100.0f;
    f.guided_ = true;
    return f;
}

Flight Flight::arriving(const Throw &t) {
    Flight f = enter(t);
    // Most land plainly. Now and then one skips along the clouds, or bounces off
    // Kirby's head. The number decides, so nobody has to say which.
    const uint32_t luck = ((uint32_t)t.n * 2654435761u) >> 24;
    f.head_ = luck % 5 == 1;
    f.skips_ = luck % 5 == 3 ? 3 : 1;
    return f;
}

Flight Flight::to_kirby(const Throw &t) {
    Flight f = enter(t);
    f.mouth_ = true;
    f.tx_ = MOUTH_X;
    f.ty_ = MOUTH_Y;
    return f;
}

Flight Flight::home(float x, float y, float vx, float vy) {
    Flight f;
    f.x = x; f.y = y; f.vx = vx; f.vy = vy;
    f.guided_ = true;
    if (std::hypot(vx, vy) < 150) f.go_home();
    return f;
}

void Flight::step() {
    if (stage_ == Stage::Over) return;
    ms_ += STEP_MS;
    since_ += STEP_MS;
    if (stage_ == Stage::Home || stage_ == Stage::Head) {
        const float to_x = stage_ == Stage::Head ? MOUTH_X : tx_, to_y = stage_ == Stage::Head ? 138 : ty_;
        const float grip = std::min(1.0f, since_ / 350.0f);  // takes hold gently
        vx += ((to_x - x) * PULL - vx * DRAG) * grip * DT;
        vy += ((to_y - y) * PULL - vy * DRAG) * grip * DT;
        const float far = std::hypot(to_x - x, to_y - y);
        if (stage_ == Stage::Head && (far < 20 || since_ > 1500)) {
            bumped_ = true;
            stage_ = Stage::Bounced;
            since_ = 0;
            vx = 150;
            vy = -210;
        } else if (stage_ == Stage::Home && (mouth_ ? far < 22 : far < 1.5f && std::hypot(vx, vy) < 14)) {
            stage_ = Stage::Over;
        } else if (stage_ == Stage::Home && since_ > 5000) {
            stage_ = Stage::Over;
        }
        if (stage_ == Stage::Over) { x = tx_; y = ty_; vx = vy = 0; return; }
    } else {
        const float turn = spin_ * DT, c = std::cos(turn), s = std::sin(turn);
        const float turned = vx * c - vy * s;
        vy = vx * s + vy * c + GRAVITY * DT;
        vx = turned;
        spin_ -= spin_ * DT / FADE;
    }
    x += vx * DT;
    y += vy * DT;
    if (y > FLOOR && vy > 0) {
        y = (float)FLOOR;
        vy = -vy * 0.66f;
        if (guided_) vy = std::max(vy, -260.0f);  // or a hard one would bounce out of sight
        vx *= 0.94f;
        if (stage_ == Stage::Free) { bounces_++; since_ = 0; }
    }
    if (!guided_) return;
    if (stage_ == Stage::Bounced && since_ > 380) go_home();
    if (stage_ != Stage::Free) return;
    const float room = 70 + std::fabs(vx) * 0.3f;  // turn back before the far edge
    const bool edge = (vx > 0 && x > W - room) || (vx < 0 && x < room) || (y < 40 && vy < 0);
    if (edge || (bounces_ >= skips_ && since_ > 140) || ms_ > 2600) {
        go_home();
        if (head_) stage_ = Stage::Head;
    }
}

// ---- The finger ----

void Grip::down(int x, int y, int64_t t) {
    state_ = State::Maybe;
    trail_.assign(1, {x, y, t});
}

Grip::State Grip::move(int x, int y, int64_t t) {
    if (state_ == State::None) return state_;
    const Point &start = trail_.front();
    if (state_ == State::Maybe) {
        if (std::max(std::abs(x - start.x), std::abs(y - start.y)) > SLOP) return state_ = State::None;
        if (t - start.t < HOLD_MS) return state_;
        state_ = State::Held;
        held_at_ = t;
        trail_.assign(1, {x, y, t});
        return state_;
    }
    if (t - trail_.back().t < 5) return state_;
    trail_.push_back({x, y, t});
    while (trail_.size() > 2 && t - trail_[1].t > 250) trail_.erase(trail_.begin());
    return state_;
}

Grip::Point Grip::at(int64_t t) const {
    for (size_t i = trail_.size(); i-- > 0;) if (trail_[i].t <= t) return trail_[i];
    return trail_.front();
}

bool Grip::release(int64_t t, Throw &out) {
    const State was = state_;
    state_ = State::None;
    if (was != State::Held || trail_.size() < 2) return false;
    const Point end = trail_.back(), from = at(t - 90);
    const float s = std::max<int64_t>(t - from.t, 30) / 1000.0f;
    const float fx = (end.x - from.x) / s, fy = (end.y - from.y) / s, speed = std::hypot(fx, fy);
    if (speed < WEAKEST) return false;
    // Heavier than a finger: a hard flick is only about three times a gentle one.
    const float v = std::min(680.0f, 230 + (speed - WEAKEST) * 0.3f);
    out.vx = (int)std::lround(fx / speed * v);
    out.vy = (int)std::lround(fy / speed * v);
    // How much the flick itself curved is how much the comet will.
    const Point mid = at((from.t + end.t) / 2);
    const float ax = (float)(mid.x - from.x), ay = (float)(mid.y - from.y), bx = (float)(end.x - mid.x), by = (float)(end.y - mid.y);
    out.bend = 0;
    if (std::hypot(ax, ay) > 8 && std::hypot(bx, by) > 8) {
        const float turn = std::atan2(ax * by - ay * bx, ax * bx + ay * by);
        if (std::fabs(turn) > 0.08f && std::fabs(turn) < 1.4f) out.bend = (int)std::lround(std::clamp(turn * 2.4f, -1.8f, 1.8f) * 100);
    }
    return true;
}
