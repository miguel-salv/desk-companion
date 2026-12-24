#include "bells.h"
#include <algorithm>
#include <cmath>

static constexpr int ATTACK = Bells::RATE * 10 / 1000, TAIL = Bells::RATE * 250 / 1000, LET_GO = Bells::RATE * 25 / 1000;
static constexpr float LEVELS[3] = {2000, 4000, 7500};  // the loudest a single note gets, of 32767

void Bells::play(const uint16_t *hz, int count, int loudness) {
    let_go();
    waiting_ = std::clamp(count, 0, NOTES);
    waited_ = 0;
    loudness_ = std::clamp(loudness, 0, 2);
    std::copy(hz, hz + waiting_, hz_);
}

bool Bells::ringing() const {
    if (waiting_) return true;
    for (const Voice &v : voices_) if (v.left) return true;
    return false;
}

void Bells::let_go() {
    for (Voice &v : voices_) {
        if (v.delay) v.left = v.delay = 0;  // hadn't started
        else if (!v.drop) v.drop = 1.0f / LET_GO;
    }
}

void Bells::strike(float hz, float level, int delay) {
    static const float share[PARTIALS] = {0.78f, 0.17f, 0.05f}, seconds[PARTIALS] = {0.42f, 0.20f, 0.09f};
    for (Voice &v : voices_) {
        if (v.left) continue;
        for (int i = 0; i < PARTIALS; i++) {
            const float turn = 6.2831853f * hz * (i + 1) / RATE, shrink = expf(-1 / (seconds[i] * RATE));
            v.x[i] = level * share[i];
            v.y[i] = 0;
            v.c[i] = shrink * cosf(turn);
            v.s[i] = shrink * sinf(turn);
        }
        v.delay = delay;
        v.left = RING_MS * RATE / 1000;
        v.hold = 1;
        v.drop = 0;
        return;
    }  // no room: a note is missed, never cut short with a click
}

bool Bells::mix(int16_t *out, int n, bool others) {
    if (others) {
        let_go();
        if (waiting_ && (waited_ += n) > PATIENCE) waiting_ = 0;
    } else if (waiting_) {
        for (int i = 0; i < waiting_; i++)  // higher notes sound louder to us, so they are played softer
            strike(hz_[i], LEVELS[loudness_] * sqrtf(494.0f / std::max<int>(hz_[i], 494)), AT_MS[i] * RATE / 1000);
        waiting_ = 0;
    }
    bool any = false;
    for (int at = 0; at < n; at++) {
        float sum = 0;
        for (Voice &v : voices_) {
            if (!v.left) continue;
            any = true;
            if (v.delay) { v.delay--; continue; }
            const int age = RING_MS * RATE / 1000 - v.left;
            float gain = v.hold;
            if (age < ATTACK) { const float t = (float)age / ATTACK; gain *= t * t * (3 - 2 * t); }
            if (v.left < TAIL) gain *= (float)v.left / TAIL;
            for (int i = 0; i < PARTIALS; i++) {
                sum += v.y[i] * gain;
                const float x = v.x[i] * v.c[i] - v.y[i] * v.s[i];
                v.y[i] = v.x[i] * v.s[i] + v.y[i] * v.c[i];
                v.x[i] = x;
            }
            v.left--;
            if (v.drop && (v.hold -= v.drop) <= 0) v.left = 0;
        }
        if (sum) out[at] = (int16_t)std::clamp(out[at] + (int)lroundf(sum), -32768, 32767);
    }
    return any || waiting_;
}
