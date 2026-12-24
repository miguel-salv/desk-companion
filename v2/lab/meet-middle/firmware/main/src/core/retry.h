// Waits longer after each failure, up to a limit. Never gives up.
#pragma once
#include <algorithm>
#include <cstdint>

class Retry {
public:
    Retry(int64_t first_ms, int64_t max_ms) : first_(first_ms), max_(max_ms) {}

    bool due(int64_t now) const { return now >= next_; }
    void failed(int64_t now) {
        wait_ = wait_ ? std::min(wait_ * 2, max_) : first_;
        next_ = now + wait_;
    }
    void succeeded(int64_t now, int64_t next_in_ms) {
        wait_ = 0;
        next_ = now + next_in_ms;
    }
    void now() { wait_ = 0; next_ = 0; }

private:
    int64_t first_, max_;
    int64_t wait_ = 0, next_ = 0;
};
