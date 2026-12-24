// Gets messages to the other clock, whatever goes wrong on the way.
//
// Messages are numbered 1, 2, 3... A message is saved before it is sent, and
// kept until the other clock says it has it. The other clock saves it before
// saying so, takes messages strictly in order, and ignores repeats. So the
// relay may lose, repeat or reorder things, and either clock may lose power.
//
// What is said to the relay, one line each. It only ever sees encrypted data.
//   to it:    JOIN box | SEND box slot data | DONE id | PING
//   from it:  MSG id slot data | KEPT slot | PONG
// JOIN also asks for anything not yet marked DONE to be sent again.
// A slot holds one thing, so sending it again replaces it. Slots are m1, m2...
// for messages, r for "I have everything up to", and s for status.
#pragma once
#include <deque>
#include <map>
#include <string>
#include <vector>
#include "pairing.h"
#include "platform.h"
#include "retry.h"

// Lost means the sender's storage failed. It is shown, never hidden.
enum class Kind : uint8_t { Lost = 0, Hi = 1, Note = 2, Doodle = 3, Visit = 4, Home = 5, Game = 6, Voice = 7, App = 8 };  // App: see feature.h

struct Message {
    uint32_t number = 0;
    Kind kind = Kind::Lost;
    int64_t sent_utc = 0;  // 0 if the sender didn't know the time
    std::string body;

    // A voice note is too big for one message, so it is sent as several in a
    // row. Each body starts with which part it is, from 0, and how many there are.
    int part() const { return kind == Kind::Voice && body.size() > 2 ? (uint8_t)body[0] : 0; }
    int parts() const { return kind == Kind::Voice && body.size() > 2 ? (uint8_t)body[1] & 127 : 1; }
    bool morning() const { return kind == Kind::Voice && body.size() > 2 && (uint8_t)body[1] & 128; }  // see morning_voice.h
};

enum class Sent { Ok, NotPaired, Full, TooLong, NotSaved };

class Link {
public:
    static constexpr size_t MAX_WAITING = 20;  // each way. A voice note counts as one
    static constexpr size_t MAX_PIECES = 60;   // each way, counting every part. The relay holds 100
    static constexpr size_t MAX_BODY = 8000;   // still fits the relay's longest line once encrypted

    void begin(Platform &p);
    bool pair(Platform &p, const std::string &code, bool first);  // starts afresh if the code is new
    void unpair(Platform &p);
    const Pairing &pairing() const { return pairing_; }

    void tick(Platform &p, const std::string &relay, bool online, int64_t now);
    void restart(Platform &p) { close(p); retry_.now(); }
    bool connected() const { return state_ == State::Up; }
    unsigned connections() const { return connections_; }  // goes up on each connect

    Sent send(Platform &p, Kind kind, const std::string &body, int64_t utc);
    // Several at once: either all of them are sent, or none.
    Sent send_all(Platform &p, Kind kind, const std::vector<std::string> &bodies, int64_t utc);
    static size_t whole(const std::deque<Message> &box);  // how many, with a voice note as one
    const std::deque<Message> &outbox() const { return outbox_; }  // not yet confirmed

    const std::deque<Message> &inbox() const { return inbox_; }    // not yet shown
    void done(Platform &p, uint32_t number);                       // it has been shown

    // Status only matters while fresh, so it is replaced rather than queued.
    bool send_status(Platform &p, const std::string &text);
    bool take_status(std::string &text);

private:
    enum class State { Down, Connecting, Up };
    struct Trip { int64_t sent_at = -1; bool kept = false; };
    struct Held { std::string id, data; };

    void close(Platform &p);
    void hear(Platform &p, const std::string &line, int64_t now);
    bool accept(Platform &p, uint32_t number, const Held &m);
    void accept_held(Platform &p);
    bool push(Platform &p, const std::string &slot, const std::string &text);
    bool save_state(Platform &p);
    void wipe(Platform &p);

    Pairing pairing_;
    std::deque<Message> outbox_, inbox_;
    std::map<uint32_t, Trip> trips_;  // how each outbox message is getting on
    std::map<uint32_t, Held> held_;   // arrived early, or no room yet
    uint32_t next_out_ = 1, next_in_ = 1;
    bool receipt_due_ = false, status_new_ = false;
    std::string status_;

    State state_ = State::Down;
    int64_t since_ = 0, heard_at_ = 0, pinged_at_ = 0, joined_at_ = 0;
    unsigned connections_ = 0;
    Retry retry_{1000, 60000};
};
