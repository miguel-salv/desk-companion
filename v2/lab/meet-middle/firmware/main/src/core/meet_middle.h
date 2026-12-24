// HALFWAY, a slow word game for two. Each person writes a word in secret. When
// both are in, they open together, and each looks for a word that lies between
// the two, until both write the same one. A round can take a minute or a week.
//
// Every message carries the whole game, so late, repeated or lost ones do no
// harm. A clock only ever adds to its own words, and the rules that join two
// copies of a game are the same on both, so they always end up equal. There is
// nothing to argue about when both start at once: those are simply the two
// words of round one.
#pragma once
#include "feature.h"
#include "word_match.h"

struct WordGame {
    static constexpr size_t MAX_ROUNDS = 60;
    uint32_t n = 0;                      // 0: none yet
    std::vector<std::string> me, them;   // one word a round
    int met = 0;                         // the round in which they met, from 1. 0: not yet
    bool resting = false;                // put down without meeting

    size_t opened() const { return me.size() < them.size() ? me.size() : them.size(); }
    bool over() const { return met || resting; }
    bool waiting() const { return !over() && me.size() > them.size(); }  // for the other one
    bool operator==(const WordGame &o) const { return n == o.n && me == o.me && them == o.them && met == o.met && resting == o.resting; }
    WordGame swapped() const { WordGame g = *this; g.me.swap(g.them); return g; }
    void settle();                       // works out whether they have met
    void join(const WordGame &other);    // the same game, as the other clock knows it
    std::string text() const;
    bool read(std::istream &in);         // false if it makes no sense
};

struct Meeting {
    static constexpr size_t KEEP = 12;   // rounds. Of a longer game, the first two and the last ten
    uint32_t n = 0;
    bool kirby = false, seen = false, skipped = false;
    int day = 0;                         // days since 1970 on this clock, or 0 if it didn't know
    std::vector<std::string> me, them;   // the last of each is where they met
    std::string word() const;            // the same on both clocks
};

class MeetMiddle : public Feature {
public:
    static constexpr size_t LONGEST = 12, ALBUM = 24, KIRBYS = 12;
    static constexpr int64_t RETRY_MS = 5000, ANSWER_MS = 20000, REMIND_MS = 24LL * 3600 * 1000;
    enum class Lock { Ok, Empty, Used, Changed, NotSaved };

    const char *tag() const override { return "middle"; }
    void begin(Platform &p, Brain &b) override;
    void tick(Platform &p, Brain &b, int64_t now) override;
    void hear(Platform &p, Brain &b, const std::string &payload, int64_t sent_utc) override;
    void forget(Platform &p, Brain &b) override;
    std::string news(Brain &b) override;
    std::string debug(Platform &p, Brain &b, const std::string &cmd) override;

    // The game on the table. With Kirby, or with the other clock.
    const WordGame &game(bool kirby) const { return kirby ? solo_ : cur_; }
    // Which round a word would be for: game number and round, from 1.
    struct Turn { uint32_t n; size_t round; bool operator==(const Turn &o) const { return n == o.n && round == o.round; } };
    Turn turn(bool kirby) const;
    bool can_write(bool kirby) const;
    bool their_word_is_in(bool kirby) const;  // that it is here. Never what it is
    bool on_its_way(Brain &b) const;          // my latest word hasn't been confirmed

    // For the round the person was looking at. If that has changed, nothing is written.
    Lock lock(Platform &p, Brain &b, bool kirby, Turn t, const std::string &word);
    bool can_count(bool kirby) const;         // the last two were nearly the same
    bool count_it(Platform &p, Brain &b, bool kirby);  // and somebody says they are
    bool can_rest(bool kirby) const;
    bool rest(Platform &p, Brain &b, bool kirby);
    std::vector<std::string> ideas(bool kirby) const;  // three, the same on both clocks

    // What this person has not been shown yet.
    bool unopened(bool kirby) const { return game(kirby).opened() > (kirby ? solo_shown_ : shown_); }
    size_t shown(bool kirby) const { return kirby ? solo_shown_ : shown_; }  // rounds they have seen open
    void opened_it(Platform &p, bool kirby);
    const Meeting *new_meeting() const;       // the oldest one not yet celebrated
    void celebrated(Platform &p, uint32_t n, bool kirby);
    const std::vector<Meeting> &meetings() const { return album_; }  // oldest first, new ones too
    std::vector<Meeting> seen_meetings() const;  // those that are no surprise any more

    unsigned version() const { return version_; }    // goes up when anything changes
    unsigned arrivals() const { return arrivals_; }  // goes up when there is something to do
    std::string draft;                        // half a word, kept while the screen is closed

private:
    bool save_games(Platform &p);
    bool save_solo(Platform &p);
    bool save_album(Platform &p);
    bool hang(Brain &b, const WordGame &g, bool kirby);  // false: it was there already
    void kirby_writes(Platform &p);
    std::string message() const;

    WordGame cur_, last_, solo_;
    size_t shown_ = 0, solo_shown_ = 0;
    std::vector<Meeting> album_;
    bool unsent_ = false, unsaved_ = false;
    int64_t retry_at_ = 0, save_at_ = 0, sent_at_ = 0, answer_at_ = -1;
    unsigned version_ = 1, arrivals_ = 0;
};
