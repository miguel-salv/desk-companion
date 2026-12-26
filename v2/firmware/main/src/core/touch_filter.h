// Decides whether a finger is still down when the touch chip can't be read.
// Without this, one failed reading would end a drag or a swipe halfway.
#pragma once
#include <cstdint>

enum class TouchRead { Up, Down, Failed };

class TouchFilter {
public:
    // A real "no finger" counts at once, so taps and swipes don't feel slow.
    bool down(TouchRead read, int64_t now) {
        if (read != TouchRead::Failed) {
            failing_since_ = -1;
            return down_ = read == TouchRead::Down;
        }
        // Counted from the first failure, not the last good reading, because
        // drawing can keep the main loop away for a while in between.
        if (failing_since_ < 0) failing_since_ = now;
        if (now - failing_since_ >= GAP_MS) down_ = false;
        return down_;
    }

    static constexpr int64_t GAP_MS = 120;

private:
    bool down_ = false;
    int64_t failing_since_ = -1;
};
