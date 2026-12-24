#include "clock_keeper.h"

void ClockKeeper::set(int64_t utc, int64_t now, Source source) {
    base_utc_ = utc;
    base_ms_ = now;
    source_ = source;
}

void ClockKeeper::begin(Platform &p) {
    int64_t utc = 0;
    if (p.clockChipRead(utc) && utc >= EARLIEST) set(utc, p.nowMs(), Source::Chip);
}

void ClockKeeper::tick(Platform &p, bool online, int64_t now) {
    if (syncing_) {
        int64_t utc = 0;
        Poll result = p.timeSyncPoll(utc);
        if (result == Poll::Ok && utc >= EARLIEST) {
            syncing_ = false;
            set(utc, now, Source::Internet);
            p.clockChipWrite(utc);
            retry_.succeeded(now, RESYNC_MS);
        } else if (result != Poll::Pending || now - sync_started_ >= TIMEOUT_MS) {
            syncing_ = false;
            retry_.failed(now);
        }
        return;
    }
    if (online && retry_.due(now)) {
        p.timeSyncStart();
        syncing_ = true;
        sync_started_ = now;
    }
}

bool ClockKeeper::local(int64_t now, struct tm &out) const {
    if (!known()) return false;
    time_t t = (time_t)utc(now);
    return localtime_r(&t, &out) != nullptr;
}
