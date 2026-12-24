// Two Skies: the clock page's sky follows the real sun, and when nobody is
// touching the clock the right-hand half is the other clock's sky.
//
// This half knows the two places and what to paint. It works out the sun by
// itself, so the other side keeps moving however long that clock is off.
//
// Between the clocks, once and only when it changes:
//   "1 ask state lat lon offset"   ask: 1 if we don't have theirs. state: 1 a
//   place, 2 not shared. lat and lon are whole degrees.
// A clock that doesn't know where it is says nothing.
#pragma once
#include "feature.h"
#include "two_skies_paint.h"
#include "two_skies_sun.h"

class TwoSkies : public Feature {
public:
    enum class Theirs { Unknown, Place, Private };

    const char *tag() const override { return "skies"; }
    void begin(Platform &p, Brain &b) override;
    void tick(Platform &p, Brain &b, int64_t now) override;
    void hear(Platform &p, Brain &b, const std::string &payload, int64_t sent_utc) override;
    void forget(Platform &p, Brain &b) override;
    std::string debug(Platform &p, Brain &b, const std::string &cmd) override;

    void share(Platform &p, Brain &b, bool yes);
    bool sharing() const { return share_; }

    bool here_known(Brain &b) const;
    bool there_known(Brain &b) const;
    Theirs theirs() const { return theirs_; }
    bool same_sky() const;  // close enough to look up at the same one

    SkyScene scene(Brain &b, bool resting) const;
    SkySide side(Brain &b, bool there, int64_t utc) const;  // the sun and nothing else, for any time
    SunDay day(Brain &b, bool there, int ago = 0) const;    // today at that place, or some days ago
    int offset_min(Brain &b, bool there, int64_t utc) const;
    std::string time_text(Brain &b, bool there, int64_t utc, int round_min = 1) const;  // "4:24 PM"

    // For the clock page at rest. Empty if there is nothing to say.
    std::string their_time(Brain &b) const;
    std::string line(Brain &b) const;  // "LONDON", "HEARD 3 DAYS AGO" or "SUNSET 4:24 PM"

private:
    struct Place { bool known = false; int lat10 = 0, lon10 = 0; };  // tenths of a degree
    bool waiting(Brain &b) const;
    std::string message() const;
    void save(Platform &p, int64_t now);
    void find_place(Brain &b);
    int64_t heard_at(Brain &b) const;

    Place mine_;
    std::string city_;  // the setting mine_ was found with
    bool share_ = true;
    std::string sent_;  // the part of the last message that matters: state, lat and lon
    Theirs theirs_ = Theirs::Unknown;
    int their_lat_ = 0, their_lon_ = 0, their_offset_ = 0;
    int64_t heard_ = 0, heard_saved_ = 0;  // UTC

    bool ask_ = true, answer_ = false, dirty_ = false;
    unsigned seen_weather_ = ~0u;
    int64_t send_at_ = 0, save_at_ = 0;
    int pretend_[2] = {-1, -1};  // weather held by a script
};
