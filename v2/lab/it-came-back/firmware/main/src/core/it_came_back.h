// It Came Back: messages worth keeping, and one of them turning up again now
// and then, on both clocks.
//
// Whoever taps Keep has the message in front of them, so their clock sends a
// copy back to the clock it came from. From then on both have it, and neither
// needs the other. Both then work out the same choice for each week from the
// same sums, and tell each other what it was in case their boxes differ.
#pragma once
#include <iosfwd>
#include "feature.h"

class ItCameBack : public Feature {
public:
    static constexpr size_t MAX_KEPT = 150, MAX_VOICES = 30;  // then Keep says the box is full
    static constexpr size_t SPARE = 50, SPARE_VOICES = 10;    // past that, for what was kept on the other clock meanwhile
    static constexpr size_t PIECE = 7800, MAX_PARTS = 8;      // a voice note is kept and sent in pieces
    static constexpr int64_t DAY_S = 86400, WEEK_S = 7 * DAY_S;
    static constexpr int64_t OLD_ENOUGH_S = 21 * DAY_S;       // nothing comes back sooner
    static constexpr int REST_WEEKS = 13;                     // nor twice within this
    static constexpr int64_t STAYS_S = WEEK_S;                // how long it waits to be opened

    struct Item {
        uint64_t id = 0;
        Kind kind = Kind::Note;
        bool mine = false;       // this clock's owner sent it
        int64_t sent = 0, kept = 0;  // 0: the time wasn't known
        int32_t last = 0;        // the week it last came back, or 0
        uint32_t bytes = 0;
        uint8_t parts = 1, have = 0, shared = 0;  // pieces: in all, saved here, sent to the other clock
        bool asleep = false;     // they let it go for both clocks: never comes back. Not shown, as nobody is told
        bool unwanted = false;   // they let go of theirs, so don't send it again. Never shown
        bool old = false;        // from before the clocks were paired again
        bool doomed = false;     // being deleted, a little at a time
        bool whole() const { return have == parts; }
    };
    enum class Result { Kept, Full, NotSaved, Nothing };

    const char *tag() const override { return "back"; }
    void begin(Platform &p, Brain &b) override;
    void tick(Platform &p, Brain &b, int64_t now) override;
    void hear(Platform &p, Brain &b, const std::string &payload, int64_t sent_utc) override;
    void forget(Platform &p, Brain &b) override;
    std::string news(Brain &b) override;
    std::string debug(Platform &p, Brain &b, const std::string &cmd) override;

    // Keeping. Without an id, these are about the message being read.
    static uint64_t reading_id(Brain &b);  // 0 if there is nothing that can be kept
    Result keep(Platform &p, Brain &b);
    Result keep(Platform &p, uint64_t id, Kind kind, const std::string &data, int64_t sent, int64_t utc);
    void take_out(Platform &p, Brain &b);  // tapped by mistake
    bool has(uint64_t id) const { const Item *i = find(id); return i && i->whole() && !i->doomed; }

    // The box, newest first
    std::vector<uint64_t> box() const;
    const Item *find(uint64_t id) const;
    std::string body(Platform &p, const Item &i) const;  // "" if damaged
    bool almost_full() const { return items_.size() + 10 >= MAX_KEPT; }
    unsigned version() const { return version_; }        // goes up when the box changes
    void let_go(Platform &p, uint64_t id, bool both);  // both: it won't come back on theirs either

    // The one that has come back
    const Item *star(Brain &b) const;  // waiting to be opened, or none. Never at night
    void opened(Platform &p);
    bool paused() const { return paused_; }
    void pause(Platform &p, bool yes) { paused_ = yes; save(p); }  // on this clock only
    bool none_yet() const;             // nothing has ever come back

    // After pairing again: are these from the same two people?
    int from_before() const;
    void same_person(Platform &p);     // share them again, and let them come back
    void someone_new(Platform &p);     // delete them

    static std::string when(const Item &i, int64_t utc);   // "A TUESDAY IN MARCH"
    static std::string year(const Item &i, int64_t utc);   // "2026" if that was a while ago, or ""
    static std::string short_date(const Item &i);          // "MAR 3"
    static int64_t due(uint64_t seed, int32_t week);       // when that week's arrives
    static bool nothing_this_week(uint64_t seed, int32_t week);
    static uint64_t seed(Brain &b);                        // the same on both clocks
    int32_t planned_week() const { return plan_.week; }
    uint64_t planned() const { return plan_.id; }

private:
    struct Choice { int32_t week = 0; uint64_t id = 0; };
    struct Gone { uint64_t id; bool both, tell; };  // tell: the other clock hasn't heard yet

    Item *change(uint64_t id) { return const_cast<Item *>(find(id)); }
    bool save(Platform &p);
    void load(Platform &p);
    void drop(Platform &p, uint64_t id);   // forget it and delete its pieces
    void remove_pieces(Platform &p, uint64_t id, int parts);
    bool ready(const Item &i) const { return i.whole() && !i.old && !i.asleep && !i.doomed; }
    bool only_here(uint64_t id) const { const Item *i = find(id); return i && i->unwanted; }
    uint64_t pick(uint64_t seed, int32_t week) const;
    void plan(Platform &p, Brain &b, int64_t utc);
    void talk(Platform &p, Brain &b);
    void hear_copy(Platform &p, Brain &b, std::istringstream &in, const std::string &data);
    void hear_choice(Platform &p, Brain &b, int32_t week, uint64_t id);

    std::vector<Item> items_;
    std::vector<Gone> gone_;           // never take these back
    std::vector<uint64_t> wanted_;     // ask for these: they have them and we don't
    Choice plan_, heard_, here_;       // this week's, what the other clock chose, and what has arrived
    bool opened_ = false, paused_ = false, tell_plan_ = false, dirty_ = false;
    int64_t look_at_ = 0, retry_at_ = 0;
    unsigned version_ = 0;
};
