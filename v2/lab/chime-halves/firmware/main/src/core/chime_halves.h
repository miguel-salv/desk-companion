// The hourly chime. It has four notes: two are chosen here, two on the other
// clock, and either half can change at any time.
//
// Each clock only ever changes its own half and the latest word wins, so both
// people can do it at once. Kirby fills in for a half nobody has chosen yet.
// The chime rings only when the clock is seen to pass the hour. After a
// restart, a time jump or a time zone change it waits for the next one.
#pragma once
#include <array>
#include "feature.h"

class ChimeHalves : public Feature {
public:
    static constexpr int NOTES = 4, HALF = 2, HEIGHTS = 8;
    static constexpr int FIRST_HOUR = 7, LAST_HOUR = 20;     // the hours that are never night
    static constexpr uint32_t OFFICE = 0x0FFC;               // 9 AM to 6 PM. Bit 0 is FIRST_HOUR
    static constexpr uint32_t ALL_HOURS = (1u << (LAST_HOUR - FIRST_HOUR + 1)) - 1;
    static constexpr uint32_t NOON_AND_SIX = 1u << (12 - FIRST_HOUR) | 1u << (18 - FIRST_HOUR);
    static constexpr int64_t SETTLE_MS = 3000;               // after the last change, before it is saved and sent
    static constexpr int64_t RETRY_MS = 5000, DISK_RETRY_MS = 60000;
    static constexpr int64_t LATE_S = 2;                     // how far the time may stray and still count as passing

    enum class On { Yes, NotToday, No };
    enum class Whose { Mine, Theirs, Kirby };

    const char *tag() const override { return "chime"; }
    void begin(Platform &p, Brain &) override;
    void tick(Platform &p, Brain &b, int64_t now) override;
    void hear(Platform &p, Brain &b, const std::string &payload, int64_t sent_utc) override;
    void forget(Platform &p, Brain &) override;
    std::string news(Brain &) override { return fresh_ ? "NEW NOTES" : ""; }
    std::string debug(Platform &p, Brain &b, const std::string &cmd) override;

    // The tune, as heights from 0 to 7, in the order it is played. It is the
    // same on both clocks: the half from the clock that made the pairing code goes first.
    std::array<int, NOTES> tune(Brain &b) const;
    int first_of_mine(Brain &b) const;                       // where our half starts: 0 or 2
    Whose whose(Brain &b, int note) const;
    void move(Platform &p, Brain &b, int note, int height);  // ours only. Others are left alone
    bool chosen() const { return mine_ != NOBODY; }          // false: Kirby is filling in for us too
    static int hz(int height);
    bool waiting(Brain &b) const;                            // the other clock doesn't have our half yet
    bool saved() const { return saved_; }                    // false: the storage failed

    On on() const { return !on_ ? On::No : off_day_ && off_day_ == today_ ? On::NotToday : On::Yes; }
    void set_on(Platform &p, On on);
    bool rings_at(int hour) const { return hour >= FIRST_HOUR && hour <= LAST_HOUR && hours_ >> (hour - FIRST_HOUR) & 1; }
    uint32_t hours() const { return hours_; }
    void set_hours(Platform &p, uint32_t hours);
    int loudness() const { return loudness_; }               // 0 soft, 1 medium, 2 loud
    void set_loudness(Platform &p, int loudness);
    std::string next(Brain &b) const;                        // "NEXT AT\n3 PM"

    unsigned rung() const { return rung_; }                  // goes up on the hour: play it now
    void hold(bool yes) { held_ = yes; }                     // a voice note or a recording. Set by the screen
    bool fresh(Brain &b, int note) const;                    // they changed it, and it hasn't been heard here yet
    void heard(Platform &p);                                 // now it has

private:
    using Half = std::array<int, HALF>;
    static constexpr Half NOBODY = {-1, -1};
    Half kirby(int half) const;                              // his choice for today, the same on both clocks
    bool passed_the_hour(Brain &b, int64_t now);
    bool on_the_way(Brain &b) const;
    void changed(Platform &p, int64_t wait = SETTLE_MS);
    bool save(Platform &p);

    Half mine_ = NOBODY, theirs_ = NOBODY;
    Half told_ = NOBODY;                                     // our half, as the other clock has it
    int fresh_ = 0;                                          // a bit for each of their notes
    uint32_t hours_ = OFFICE;
    int loudness_ = 0;
    bool on_ = true;
    int off_day_ = 0, today_ = 0;

    int64_t save_at_ = -1, send_at_ = 0;
    unsigned rung_ = 0;
    bool held_ = false, saved_ = true;
    int64_t seen_utc_ = 0, seen_ms_ = 0, last_hour_ = 0;     // hours since 1970, local
    long seen_offset_ = 0;
};
