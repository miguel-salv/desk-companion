// Stopwatch and countdown. Both run on time since power-up, so a clock
// correction can't disturb them.
#pragma once
#include <cstdint>

class Stopwatch {
public:
    bool running() const { return running_; }
    int64_t elapsed(int64_t now) const { return total_ + (running_ ? now - since_ : 0); }
    void toggle(int64_t now) {
        total_ = elapsed(now);
        since_ = now;
        running_ = !running_;
    }
    void reset() { running_ = false; total_ = 0; }

private:
    bool running_ = false;
    int64_t since_ = 0, total_ = 0;
};

class Countdown {
public:
    int minutes = 0, seconds = 5;  // what the wheels are set to

    int64_t length() const { return (minutes * 60 + seconds) * 1000LL; }
    bool running() const { return running_; }
    bool start(int64_t now) {
        if (length() == 0) return false;
        end_ = now + length();
        return running_ = true;
    }
    void resume(int64_t now, int64_t left) { end_ = now + left; running_ = true; }  // after a restart
    void cancel() { running_ = false; }
    int64_t left(int64_t now) const { return running_ && end_ > now ? end_ - now : 0; }
    // True once, when it runs out.
    bool check(int64_t now) {
        if (!running_ || now < end_) return false;
        running_ = false;
        return true;
    }

private:
    bool running_ = false;
    int64_t end_ = 0;
};
