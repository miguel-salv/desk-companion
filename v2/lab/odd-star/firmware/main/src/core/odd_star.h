// The Odd Star. Once a day one star on the ordinary pages behaves strangely, and
// holds a line to read. Hold empty sky to hide one with a few words, and it turns
// up in the same place on the other clock.
//
// - Nothing is announced, and nobody is told whether a star was found unless the
//   finder chooses to say so. That answer is a star too.
// - Words are never dropped. A star nobody finds glows after 3 days, comes to the
//   clock page after 6, and stays there until it is tapped.
// - Without another clock, a hidden star comes back to its own sky some days later.
#pragma once
#include <cstdint>
#include <string>
#include <vector>
#include "feature.h"

// Pages are numbered 0 to 5 for the lower row of rooms, and 6 to 11 for the upper.
constexpr int ODD_ROOMS = 6, ODD_PAGES = 12;
struct OddZone { int8_t page; int16_t x1, y1, x2, y2; };  // where the middle of a star may be
extern const OddZone ODD_ZONES[];
extern const int ODD_ZONE_COUNT;
bool odd_nearest(int page, int &x, int &y);  // moves the point into the sky. Returns false if that page has none

// What a star does. New ones go at the end: the numbers are sent to the other clock.
constexpr int ODD_TRICKS = 16;
struct OddLook {
    int8_t x = 0, y = 0;    // away from its place, at most ODD_REACH
    uint8_t size = 2;       // 0 can't be seen, 1 is like the stars around it, up to 4
    uint8_t colour = 0;     // gold, pink, blue, cream
    bool turned = false;    // an x instead of a +
    uint8_t other = 0;      // size of a second one, or 0
    int8_t other_x = 0, other_y = 0;
    bool operator==(const OddLook &o) const {
        return x == o.x && y == o.y && size == o.size && colour == o.colour && turned == o.turned && other == o.other && other_x == o.other_x && other_y == o.other_y;
    }
};
constexpr int ODD_REACH = 16;
int odd_trick_ms(int trick);                         // how long it takes
OddLook odd_trick(int trick, int ms, int size);      // at rest before and after
const char *odd_trick_name(int trick);               // "SWING"

int odd_line_count();
const char *odd_line(int i);          // starting with & if it is about the other person
std::string odd_moon_line(int64_t utc);  // on the four days a month when it is new, full or half, or ""

struct OddStar {
    enum From : uint8_t { Clock, Them, Mine, Answer };  // Answer: "they found this one"
    From from = Clock;
    int page = 0, x = 0, y = 0, trick = 0, also = -1;  // also: a second trick, taking turns
    int days = 0;         // how long it has been out
    int due = 0;          // days until it comes out
    int64_t utc = 0;      // when it was hidden, or 0
    uint32_t id = 0;
    std::string words;
    unsigned key = 0;     // which star this is, until the next restart. 0 is the clock's own
    bool asleep = false;  // arrived in the night
    int glow() const { return from == Clock ? 0 : days >= 3; }
};
struct OddKept { OddStar::From from = OddStar::Clock; int64_t utc = 0; std::string words; };

class OddStars : public Feature {
public:
    static constexpr size_t WORDS = 40, LINE = 100, MAX_SKY = 30, MAX_KEPT = 40;
    static constexpr int A_DAY = 3;            // hidden by one person
    static constexpr int GLOW_DAYS = 3, HOME_DAYS = 6;
    static constexpr int HOME_X = 366, HOME_Y = 168;  // on the clock page, beside Kirby
    static constexpr int EVENING = 17;         // the clock's own star comes to the clock page
    static constexpr int64_t GAP_MS = 60000;   // between two stars on one page

    const char *tag() const override { return "odd"; }
    void begin(Platform &p, Brain &b) override;
    void tick(Platform &p, Brain &b, int64_t now) override;
    void hear(Platform &p, Brain &b, const std::string &payload, int64_t sent_utc) override;
    void forget(Platform &p, Brain &b) override;
    std::string debug(Platform &p, Brain &b, const std::string &cmd) override;

    bool on(Brain &b, int page, OddStar &out) const;  // the one star to show on this page now
    struct Found { bool ok = false; OddStar star; bool same_place = false; };
    Found find(Platform &p, Brain &b, unsigned key);  // it goes on the shelf
    bool tell(Platform &p, const OddStar &found);     // send it back as an answer. false: not saved
    enum class Hid { Ok, Enough, NotSaved };
    Hid hide(Platform &p, Brain &b, int page, int x, int y, int trick, std::string words);
    bool enough() const { return hid_ >= A_DAY && hid_day_ == day_; }
    std::string hint(Brain &b) const;
    void nowhere(unsigned key);  // its page turned out to have no room for it: try another
    void finger(bool on_star) { finger_ = on_star; }  // the day waits while it is being tapped

    const std::vector<OddKept> &kept() const { return kept_; }  // newest last
    const std::vector<OddStar> &sky() const { return sky_; }
    size_t to_send() const { return outgoing_.size(); }
    int today() const { return day_; }
    static std::string clean(const std::string &words, size_t most = WORDS);

private:
    struct Place { int page, x, y; };
    bool save(Platform &p);
    std::string pack() const;
    void unpack(const std::string &text);
    void new_day(Platform &p, int day);
    bool todays(Brain &b, OddStar &out) const;
    void arrive(OddStar s);
    void keep(OddKept k);
    bool in_sky(int page) const;

    std::vector<OddStar> sky_, outgoing_;  // outgoing: hidden or answered, not yet given to the link
    std::vector<OddKept> kept_;
    std::vector<uint32_t> heard_;          // lately, in case one is sent twice
    std::vector<Place> places_;            // where I hid some lately
    int day_ = -1, hid_day_ = -1, hid_ = 0;
    bool found_ = false;                   // today's own star
    uint32_t line_ = 0, next_id_ = 1;
    unsigned next_key_ = 1;
    bool finger_ = false, unsaved_ = false;
    int64_t send_at_ = 0, save_at_ = 0, check_at_ = 0;
    int64_t gap_until_[ODD_PAGES] = {};
    int64_t now_ = 0;
};
