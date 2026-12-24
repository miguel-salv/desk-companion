// Say It Later: a few seconds of voice, or a short phrase, kept until a chosen
// time. For yourself, or as a parcel that travels to the other clock at once
// and stays shut there until its time comes.
//
// A time is kept as what the clock on the wall will say, not as an instant. So
// 8:45 on a parcel is 8:45 where it is opened, whatever the zones do meanwhile.
//
// Nothing here is thrown away unheard: it calls out twice, then waits quietly
// until someone says they have got it.
#pragma once
#include <string>
#include <vector>
#include "feature.h"

class SayLater : public Feature {
public:
    enum class Way : uint8_t { Mine, Theirs, Sent };                 // Theirs: from the other clock. Sent: to it
    enum class Post : uint8_t { Sending, There, NoRoom, TakingBack };  // only for Sent

    struct Item {
        uint32_t id = 0;
        Way way = Way::Mine;
        int32_t when = 0;       // minutes on the wall, counted from 1 January 1970
        int parts = 0, ms = 0;  // of voice. No parts means words only
        std::string words;
        int calls = 0;          // times it has called out. 2 is enough
        bool opened = false;    // Theirs, and no longer a surprise
        int have = 0;           // Theirs: which parts have arrived, a bit for each
        int sent = 0;           // Sent: 1 once announced, then one more for each part
        Post post = Post::Sending;
        bool whole() const { return have == (1 << parts) - 1; }
        bool own() const { return way == Way::Mine || opened; }  // its time was chosen on this clock
    };

    static constexpr size_t MAX_KEPT = 12;     // for me and on their way out, together
    static constexpr size_t MAX_PARCELS = 12;  // from them
    static constexpr size_t PIECE = 7900, WORDS_MAX = 40;
    static constexpr int PARTS_MAX = 7;        // of a 10-second voice
    static constexpr int DAYS_AHEAD = 365, LATE_MIN = 60, DAY_MIN = 1440;
    static constexpr int64_t AGAIN_MS = 10 * 60 * 1000, BREATH_MS = 3000, APART_MS = 30000;

    const char *tag() const override { return "later"; }
    void begin(Platform &p, Brain &b) override;
    void tick(Platform &p, Brain &b, int64_t now) override;
    void hear(Platform &p, Brain &b, const std::string &payload, int64_t sent_utc) override;
    void forget(Platform &p, Brain &b) override;
    std::string news(Brain &b) override;
    std::string debug(Platform &p, Brain &b, const std::string &cmd) override;

    // The time on this wall and on theirs, in minutes, or -1 if it isn't known.
    static int32_t wall(Brain &b);
    int32_t their_wall(Brain &b) const;

    // Keeping something new. Saving takes a few ticks: watch saving(), then problem().
    void keep(Brain &b, const std::string &packed, int ms, const std::string &words, int32_t when, bool for_them);
    bool saving() const { return saving_; }
    const std::string &problem() const { return problem_; }  // empty if it worked
    bool full() const;

    const std::vector<Item> &items() const { return items_; }
    std::vector<Item> in_order(Brain &b) const;  // waiting to be heard, then by time
    const Item *find(uint32_t id, Way way) const;
    std::string voice(Platform &p, const Item &i) const;  // reads the files. "" if any part is missing

    bool move(Platform &p, Brain &b, const Item &which, int32_t when);  // false: see problem()
    void drop(Platform &p, Brain &b, const Item &which);                // deletes mine, takes back one I sent
    void try_again(Platform &p, const Item &which);                     // there was no room for it

    // When its time comes
    bool due(Brain &b, const Item &i) const;
    std::vector<Item> to_hear(Brain &b) const;  // the oldest first
    struct Call { unsigned count = 0; uint32_t id = 0; Way way = Way::Mine; bool chime = false, speak = false; };
    const Call &call() const { return call_; }  // count goes up each time one calls out
    void hold(bool yes) { hold_ = yes; }        // from the screen: this is a bad moment
    void open(Platform &p, const Item &which);
    void got_it(Platform &p, const Item &which);
    void next_week(Platform &p, Brain &b, const Item &which);
    void not_now(Platform &p, const Item &which);  // seen, so it needn't call again

    bool aloud() const { return aloud_; }  // or only show, for a shared room
    void set_aloud(Platform &p, bool yes) { aloud_ = yes; save(p); }

    std::string notice;  // the last thing worth saying about one that was sent

    static std::string time_text(int32_t when);               // "8:45 AM"
    static std::string day_text(int32_t when, int32_t now);   // "TODAY", "FRI DEC 25"
    std::string hint(Brain &b, int32_t when, bool for_them) const;  // under the time, while choosing

private:
    struct Rubbish { std::string name; int parts; };
    Item *get(uint32_t id, Way way);
    static std::string piece(const Item &i, int n);
    void throw_away(const Item &i);  // its sound, a file each tick
    bool remove(Platform &p, uint32_t id, Way way);
    bool save(Platform &p);
    void say(Platform &p, const std::string &line);
    void unsay(uint32_t id);
    void save_new(Platform &p, Brain &b);
    void post(Platform &p, Brain &b, int64_t now);
    void call_out(Platform &p, Brain &b, int64_t now);
    void hear_line(Platform &p, Brain &b, const std::string &line);
    void hear_part(Platform &p, const std::string &payload);
    void arrived(Platform &p, Item &i);

    std::vector<Item> items_;
    std::vector<Rubbish> rubbish_;
    std::vector<std::string> to_say_;   // short lines for the other clock, until the link has them
    std::vector<uint32_t> finished_;    // parcels already heard, in case word of one is repeated
    uint32_t next_id_ = 0;
    bool aloud_ = true, hold_ = false;
    int their_offset_ = 0;              // minutes from UTC, as last heard
    bool offset_known_ = false;

    bool saving_ = false;               // something new, a part each tick
    Item new_;
    std::string new_sound_, problem_;
    int new_part_ = 0;

    Call call_;
    bool calling_ = false;              // the last call may still be going on
    int64_t called_at_ = -APART_MS, ready_at_ = 0, retry_at_ = 0, unanswered_since_ = -1;
    int resends_ = 0;
};
