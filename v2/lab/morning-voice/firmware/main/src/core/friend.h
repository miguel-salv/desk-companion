// The other clock, and the person at it: what they sent, when to show it,
// Kirby's visits, and their time and weather.
#pragma once
#include <string>
#include "link.h"
#include "match.h"
#include "weather.h"

struct TheirStatus {
    int64_t at_utc = 0;       // 0 if never heard from
    int utc_offset_min = 0;
    bool has_weather = false;
    int temp_f = 0;
    Sky sky = Sky::Cloud;
    std::string city;
};

class Friend {
public:
    // What is going on around the clock right now.
    struct Now {
        int64_t ms, utc;       // utc is 0 if the time isn't known
        bool online, quiet;    // quiet: night, so no light and no sound
        bool busy;             // ringing, or in a game
        int64_t untouched_ms;  // since a finger was last on the screen
    };

    static constexpr int64_t TOAST_MS = 5000, POLITE_MS = 10000;
    static constexpr int64_t VISIT_MS = 10 * 60 * 1000, AWAY_MS = 30 * 60 * 1000;
    static constexpr int64_t STATUS_MS = 10 * 60 * 1000, HERE_S = 25 * 60;
    static constexpr size_t NOTE_MAX = 60;
    static constexpr int64_t HI_GAP_MS = 10000;  // tapping Kirby over and over sends one hi

    void tick(Platform &p, const std::string &relay, const Weather &weather, const Now &now);

    // Sending. note_result() gives a short reason if it didn't work.
    bool say_hi(Platform &p, int64_t utc);
    bool send_note(Platform &p, const std::string &text, int64_t utc);
    bool send_doodle(Platform &p, const std::string &data, int64_t utc);
    bool send_voice(Platform &p, const std::string &packed, int64_t utc, bool morning = false);  // see voice.h
    bool send_kirby(Platform &p, int64_t utc, int64_t ms);

    // Notes, doodles and voice notes stay until someone closes them.
    int unread() const;
    bool whole_voice(size_t at) const;  // every part of a voice note is here, starting at this place in the inbox
    bool hold_mornings = false;         // set by Morning Voice, which plays those itself
    const Message *reading() const;
    void read_next();
    void put_back() { reading_ = 0; }  // still unread: it opens again later
    std::string voice() const;  // all of the voice note being read
    void close_note(Platform &p);
    bool composing = false;  // set by the screen, so nothing pops up over a draft

    // Short lines for the screen
    const std::string &toast() const { return toast_; }  // empty if none
    std::string presence(int64_t utc) const;             // "HERE NOW", "SEEN 3 HR AGO"
    std::string delivery(int64_t ms) const;              // "DELIVERED", "2 WAITING"

    // Visits
    bool kirby_away() const { return away_until_ >= 0; }
    bool visitor() const { return visitor_until_ >= 0; }
    void send_visitor_home(Platform &p, int64_t utc);

    // The game between the two clocks
    Match match;
    bool watching_match = false;  // set by the screen: no need for a banner

    const TheirStatus &theirs() const { return theirs_; }
    unsigned chimes() const { return chimes_; }  // goes up when something arrives to be seen
    // Pairs with a new code. Nothing from an earlier pairing carries over.
    bool pair(Platform &p, const std::string &code, bool first);
    Link link;

private:
    bool post(Platform &p, Kind kind, const std::string &body, int64_t utc);
    bool posted(Sent result);
    bool to_read(size_t at) const;
    void drop_pieces(Platform &p);
    bool waiting_to_send(Kind kind) const;
    void show_hi(Platform &p, const Now &now);
    void tick_match(Platform &p, const Now &now);
    void share_status(Platform &p, const Weather &weather, const Now &now);
    void hear_status(const std::string &text);

    uint32_t reading_ = 0, toast_number_ = 0;
    std::string toast_, problem_;
    int64_t toast_until_ = -1, problem_until_ = -1, delivered_at_ = -1, ms_ = 0;
    int64_t away_until_ = -1, visitor_until_ = -1;
    unsigned chimes_ = 0, seen_connection_ = 0, seen_weather_ = 0;
    size_t outbox_was_ = 0;
    int64_t said_hi_at_ = -HI_GAP_MS;
    int64_t status_sent_ = -1;
    bool answer_ = false;
    TheirStatus theirs_;
    Match::News match_news_ = Match::News::None;
    int64_t match_retry_at_ = 0;
};

std::string ago(int64_t seconds);  // "5 MIN AGO", or "" if under 2 minutes
