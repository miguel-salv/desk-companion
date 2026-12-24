// Tomorrow Card: one card each evening sets tomorrow's alarm with one tap.
//
// The choice itself lives in Alarm, so it is kept and rung even if features are
// switched off. This only makes the choice, saves it, and says what will ring.
// A choice counts only once it has been saved and read back: what is shown is
// what survives a power cut.
#pragma once
#include "alarm.h"
#include "feature.h"

class TomorrowCard : public Feature {
public:
    static constexpr int EVENING = 20;            // the card is out from 8 PM
    static constexpr int64_t SETTLE_MS = 30000;   // a shared time is sent once it has stayed put this long

    enum class Did { Ok, NoTime, NewDay, Gone, NotSaved };

    const char *tag() const override { return "card"; }
    void begin(Platform &p, Brain &) override;
    void tick(Platform &p, Brain &b, int64_t now) override;
    void hear(Platform &p, Brain &b, const std::string &payload, int64_t sent_utc) override;
    void forget(Platform &p, Brain &) override;
    std::string news(Brain &b) override;
    std::string debug(Platform &p, Brain &b, const std::string &cmd) override;

    // at is in minutes, or Alarm::NONE or Alarm::USUAL. day must be the one the card
    // was showing: if it has moved on since, nothing changes.
    Did choose(Platform &p, Brain &b, int day, int at);
    Did every(Platform &p, Brain &b, int weekday, int at);  // from now on
    int other(Brain &b, int day) const;  // the second button: the last time you picked, or two hours later than usual

    // Letting the other clock see the next wake time. Off unless its owner turns it on.
    bool sharing() const { return share_; }
    bool share(Platform &p, bool yes);   // false: it couldn't be saved, so it stays off
    std::string theirs(Brain &b) const;  // "THEY'RE UP AT 3:00 AM HERE", or "" once that time has passed

private:
    bool save(Platform &p);
    std::string to_share(Brain &b) const;

    int other_ = Alarm::NONE;
    bool share_ = false;
    std::string sent_, want_;
    int64_t want_since_ = 0, look_at_ = 0;
    struct { bool up = false; int64_t utc = 0; } theirs_;
};

// Words for the screens. All of these work with features switched off.
std::string card_time(int at);                  // "9:00 AM", or "NO ALARM"
std::string card_day(int day, int64_t utc);     // "TODAY", "TOMORROW" or "FRI"
const char *weekday_name(int weekday);          // "THURSDAY"
bool card_out(Brain &b);                        // is it evening, or the night before the alarm?
std::string alarm_corner(Brain &b);             // the clock page: "9:00 AM", "NO ALARM", or "" if it's off
std::string alarm_line(Brain &b);               // the alarm page: "TOMORROW 9:00 AM, JUST ONCE"
std::string alarm_night(Brain &b);              // the night clock: "ALARM 9:00 AM, JUST ONCE"
