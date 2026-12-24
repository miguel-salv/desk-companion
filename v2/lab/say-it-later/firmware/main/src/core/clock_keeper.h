// Knows the time, or knows that it doesn't. It never makes one up.
#pragma once
#include <cstdint>
#include <ctime>
#include "platform.h"
#include "retry.h"

class ClockKeeper {
public:
    enum class Source { None, Chip, Internet };

    void begin(Platform &p);
    void tick(Platform &p, bool online, int64_t now);

    bool known() const { return source_ != Source::None; }
    Source source() const { return source_; }
    int64_t utc(int64_t now) const { return base_utc_ + (now - base_ms_) / 1000; }
    bool local(int64_t now, struct tm &out) const;

private:
    static constexpr int64_t EARLIEST   = 1767225600;  // 1 Jan 2026: anything older is a dead clock
    static constexpr int64_t TIMEOUT_MS = 20000;
    static constexpr int64_t RESYNC_MS  = 6 * 3600 * 1000LL;

    void set(int64_t utc, int64_t now, Source source);

    Source source_ = Source::None;
    int64_t base_utc_ = 0, base_ms_ = 0;
    bool syncing_ = false;
    int64_t sync_started_ = 0;
    Retry retry_{5000, 5 * 60 * 1000};
};
