// Next Time: the next date that matters, for one person or for both.
//
// There is one next call, one next visit and so on: a slot for each kind. A
// slot holds what each person last said about it, and each clock only ever
// changes its own half. What both see is worked out from the two halves by the
// same rules on both clocks, so they agree as soon as both have arrived,
// whatever the order and however late.
#pragma once
#include <string>
#include <vector>
#include "feature.h"
#include "friend.h"
#include "next_zone.h"

enum class NextKind { Call, Night, Visit, Trip, Birthday, Big };
constexpr int NEXT_KINDS = 6;

// A moment, the same for both, or a whole day, which is a date on the calendar
// wherever you are.
struct NextPlan {
    bool all_day = false;
    int64_t at = 0;    // UTC seconds, or a day number (dates.h). 0: no plan
    int64_t made = 0;  // UTC, when it was first asked for. Kirby sets off then
    explicit operator bool() const { return at != 0; }
    bool same(const NextPlan &o) const { return at == o.at && all_day == o.all_day; }
};

struct NextCard {
    enum class Mode {
        Ask,     // they asked, we haven't answered
        Asked,   // we asked, they haven't answered
        Ahead,   // agreed, and Kirby is on his way
        Now,     // it is happening
        Passed,  // nobody answered in time
        Off,     // they said not now, or called it off
        Over,    // it has been. Shown for two days
    };
    bool shared = false;
    NextKind kind = NextKind::Call;
    Mode mode = Mode::Ahead;
    NextPlan plan;        // what the card is about
    NextPlan instead_of;  // Ask and Asked: what was already agreed
    bool clash = false;     // both asked at once, and this one won
    bool on_way = false;    // our side of it hasn't reached them
    bool late = false;      // Over: the yes got there too late
    bool declined = false;  // Off: a no, rather than called off
    bool chime = false;     // Ahead, a call: a sound 5 minutes before
};

class NextTime : public Feature {
public:
    static constexpr int64_t CHIME_S = 5 * 60, TOAST_MS = 6000, NEAR_S = 12 * 3600;

    const char *tag() const override { return "next"; }
    void begin(Platform &p, Brain &b) override;
    void tick(Platform &p, Brain &b, int64_t now) override;
    void hear(Platform &p, Brain &b, const std::string &payload, int64_t sent_utc) override;
    void forget(Platform &p, Brain &b) override;
    std::string news(Brain &b) override;
    std::string debug(Platform &p, Brain &b, const std::string &cmd) override;

    // What there is to show, most pressing first.
    std::vector<NextCard> cards(int64_t utc) const;

    // All of these save first, and return false if that failed or the card has
    // changed since it was drawn.
    bool set(Platform &p, Brain &b, bool shared, NextKind kind, NextPlan plan);  // ours at once, or asks them
    bool yes(Platform &p, Brain &b, const NextCard &seen);
    bool no(Platform &p, Brain &b, const NextCard &seen);        // not now, or take our own back. What was agreed stays
    bool call_off(Platform &p, Brain &b, const NextCard &seen);  // nothing stays
    bool put_away(Platform &p, const NextCard &seen);            // Off and Over
    bool toggle_chime(Platform &p, const NextCard &seen);

    // How long is left, in whatever way says it best.
    struct Left { enum Form { Days, Clock, Minutes, Today, Now } form; int value; };  // value: days, minutes since midnight, or minutes
    Left left(const NextPlan &plan, int64_t utc) const;
    // For the clock page: two lines of 10 letters at most, or empty.
    struct Glance { std::string what, when; bool ask = false; };
    Glance glance(int64_t utc) const;
    const std::string &toast() const { return toast_; }
    enum class Chime { None, Ask, Good, Soft, Soon };
    Chime take_chime() { const Chime c = chime_; chime_ = Chime::None; return c; }
    unsigned version() const { return version_; }

    const NextZone &ours() const { return ours_; }
    // Theirs, or if they haven't told us yet, what their clock says today. Neither: not known().
    const NextZone &theirs() const { return theirs_.known() ? theirs_ : guess_; }
    // Someone is looking: they need the other's zone soon, and no longer need the banner.
    void opened() { used_ = true; toast_.clear(); toast_until_ = -1; }
    int suggest(NextKind kind, int day, int64_t utc) const;     // a time of day when both are up
    NextPlan again(const NextCard &over, int64_t utc) const;    // next week, or next year. None if it can't guess
    int64_t moment(const NextPlan &p) const { return p.all_day ? ours_.utc((int)p.at, 0) : p.at; }  // when it starts, here
    int walked(const NextPlan &plan, int64_t utc) const;        // how far along the path, 0 to 1000
    int days_to(const NextPlan &plan, int64_t utc) const;       // midnights to go, here
    int days_to(const NextPlan &plan, int64_t utc, const NextZone &where) const;
    std::string day_text(const NextPlan &plan, int64_t utc) const;  // "TODAY", "FRI", "JAN 14"

private:
    struct Say {               // one person's side of a slot
        uint32_t n = 0;        // goes up each time they say something
        uint32_t seen = 0;     // the other side's n when they said it
        NextPlan agreed, asked;
    };
    struct Local {             // for this clock only, never sent
        int chime = -1;        // -1: not chosen, so on by day and off by night
        int64_t told = 0;      // the plan already announced
        int64_t away = 0;      // the plan put away once over
    };
    enum class News { None, Ask, Move, ClashTheirs, ClashOurs, Yes, LateYes, Same, No, Off };
    struct Slot {
        Say mine, theirs;
        uint32_t sent = 0, arrived = 0;  // my n, last posted and last known to have got there
        News news = News::None;
        bool late = false, declined = false;
        NextPlan off;
        Local local;
    };
    struct Own { NextPlan plan; Local local; };
    struct Look { NextPlan agreed, asked; bool by_me = false, clash = false; };

    static Look look(const Slot &s, int64_t utc);
    bool say(Platform &p, int kind, const NextPlan &agreed, const NextPlan &asked);
    bool find(const NextCard &seen, NextCard &now, int64_t utc) const;
    Local &local(const NextCard &c) { return c.shared ? slots_[(int)c.kind].local : own_[(int)c.kind].local; }
    bool chimes(const NextPlan &plan, const Local &l) const;
    int64_t ends(const NextPlan &p, NextKind kind) const;
    int64_t too_late(const NextPlan &p) const { return p.all_day ? ours_.utc((int)p.at + 1, 0) : p.at; }
    static bool on_way(Brain &b);
    std::string message() const;
    bool save(Platform &p);
    void load(Platform &p);
    void announce(Brain &b, int64_t now, const std::string &text, Chime chime);
    void remind(Platform &p, Brain &b, int64_t now, int64_t utc);
    void tell(Platform &p, Brain &b, int64_t now, int64_t utc);
    void fail(int64_t now);
    void guess(const TheirStatus &s);

    Slot slots_[NEXT_KINDS];
    Own own_[NEXT_KINDS];
    NextZone ours_, theirs_, guess_;
    std::string zone_sent_;
    bool used_ = false;      // until someone opens it, on either clock, it sends nothing
    bool due_ = false;       // something to post
    bool unsaved_ = false;   // heard, but there was no room to save it
    bool posted_ = false;    // a message of ours may still be on its way
    std::string toast_;
    Chime chime_ = Chime::None;
    int64_t toast_until_ = -1, next_tick_ = 0, retry_at_ = 0, ms_ = 0, utc_ = 0;
    int guess_minutes_ = -9999;
    unsigned version_ = 1;
};

const char *next_name(NextKind k);            // "DATE NIGHT"
bool next_is_timed(NextKind k);               // calls and date nights start at a time
std::string next_day_name(int day);           // "THU JAN 14"
std::string next_clock_name(int minute);      // "8:00 PM"
