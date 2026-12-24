// Morning Voice: a voice note left tonight plays on the other clock right after
// they turn off their alarm.
//
// It travels as an ordinary voice note with one bit set (Message::morning). Once
// every part is here it is moved out of the inbox into a box of its own, one
// part a tick, so it takes none of the 20 places for notes and says nothing.
//
// One plays each morning, oldest first: when a person turns off the alarm, or if
// no alarm is still to come today, at the first touch between 7 AM and 9 PM.
// It counts as heard only once it has played to the end. Until then it stays.
//
// The alarm knows nothing about any of this. Nothing is read, written or loaded
// while something rings, and the recording is checked before a screen opens.
// Nothing is ever sent back, so the sender can't tell when it was played.
#pragma once
#include "feature.h"
#include "voice.h"

struct MorningNote {
    enum State : char { Waiting = 'w', Heard = 'h', Kept = 'k' };  // Heard: this morning's, until the next one
    uint32_t number = 0;   // of its first message. Also names its files
    int parts = 0;
    State state = Waiting;
    int64_t sent_utc = 0;  // 0 if the sender didn't know the time
    int from_day = 0;      // without an alarm, not before this day
    uint32_t sum = 0;      // so that damage is noticed, not played as noise
};

class MorningVoice : public Feature {
public:
    static constexpr int BOX_MAX = 20;     // waiting here
    static constexpr int KEPT_MAX = 8;
    static constexpr int AHEAD_MAX = 5;    // how many mornings one person can fill
    static constexpr int STUCK_MAX = 3;    // if they can't be moved, more than this arrive as ordinary voice notes
    static constexpr int PARTS_MAX = 8;
    static constexpr int WAKE_FROM = 3, WAKE_TO = 18;  // an alarm between these hours is for getting up
    static constexpr int64_t POLITE_MS = 1500;         // after a touch, so it doesn't open under a finger
    static constexpr int64_t LATER_MS = 10 * 60 * 1000;
    static constexpr int64_t ALARM_HOLD_MS = 2 * 60 * 60 * 1000;
    static constexpr int64_t RETRY_MS = 10 * 60 * 1000;

    const char *tag() const override { return "mvoice"; }
    void begin(Platform &p, Brain &b) override;
    void tick(Platform &p, Brain &b, int64_t now) override;
    void forget(Platform &p, Brain &b) override;
    std::string news(Brain &b) override;
    std::string debug(Platform &p, Brain &b, const std::string &cmd) override;

    // Leaving one. Returns why not, or "" if it is on its way.
    std::string send(Platform &p, Brain &b, const std::string &packed);
    int ahead(Brain &b) const;  // mornings already filled, by our own calendar. They tell us nothing

    // Playing the one for this morning.
    bool ready() const { return due_ != Due::No && loaded_; }
    MorningNote take(Voice &out);          // hands it to the screen
    void heard(Platform &p, Brain &b);     // played to the end
    void put_off(Brain &b, int64_t ms);    // it wasn't. Try again at a touch after this long
    bool keep(Platform &p);                // the one just heard. False: no room
    bool on_screen = false;                // set by the screen, to hold banners and notes back

    // What can be played again: this morning's and the kept ones, newest first.
    std::vector<MorningNote> shelf() const;
    bool shelf_full() const;               // of kept ones
    bool load(Platform &p, uint32_t number, Voice &out);
    bool keep(Platform &p, uint32_t number);
    void remove(Platform &p, uint32_t number);
    int waiting(Brain &b) const;           // whole ones, here
    bool take_damaged(Platform &p);        // once, if one could not be played

private:
    enum class Due { No, Alarm, Touch };
    struct Trash { uint32_t number; int parts; };

    void read_state(Platform &p);
    bool save(Platform &p);
    void changed(Platform &p) { if (!save(p)) unsaved_ = true; }
    bool pick(Brain &b, bool any_day, MorningNote &out, bool &in_link) const;
    void load_step(Platform &p, Brain &b);
    void move_step(Platform &p, Brain &b, int64_t now);
    void trash_step(Platform &p);
    void throw_out(uint32_t number);
    void stop_loading();
    void finish_day(Platform &p, Brain &b);
    bool alarm_to_come(Brain &b) const;
    MorningNote *find(uint32_t number);
    static int today(Brain &b, int *hour = nullptr, int *minute = nullptr);  // 0 if the time isn't known

    std::vector<MorningNote> box_;
    std::vector<Trash> trash_;
    int played_ = 0, up_ = 0;           // the last morning one was played, and the last day someone was up
    int booked_ = 0, last_day_ = 0;     // for sending: the last morning filled, and the day that was worked out
    uint32_t moved_ = 0;                // everything up to this number has left the inbox
    bool read_ = false, unsaved_ = false, damaged_ = false;
    int64_t save_again_at_ = 0, move_again_at_ = 0;

    Due due_ = Due::No;
    int due_day_ = 0;
    int64_t due_since_ = 0, not_before_ = 0, touched_at_ = 0;
    unsigned seen_offs_ = 0, seen_touches_ = 0;
    bool touch_ = false;

    MorningNote now_;                   // being loaded or played
    bool in_link_ = false, loaded_ = false;
    std::string packed_;
    int part_ = 0;
    Voice voice_;

    uint32_t seen_ = 0;                 // the oldest in the inbox, and its from_day
    int seen_from_ = 0;
    uint32_t moving_ = 0;               // being copied out of the inbox
    int moved_parts_ = 0;
    uint32_t moving_sum_ = 0;
};

std::string left_when(int64_t sent_utc, int64_t utc);  // "LAST NIGHT", "ON TUESDAY", or "" if not known
std::string short_day(int64_t sent_utc);               // "DEC 15"
MorningVoice *morning_voice(Brain &b);  // null if features are switched off
