// The secret the two clocks share, and what is worked out from it.
//
// One clock makes a code. The other is told it. The code holds 128 random
// bits, so it can't be guessed, and the relay never sees it.
#pragma once
#include <string>
#include "cipher.h"
#include "platform.h"

class Pairing {
public:
    static std::string make_code(Platform &p);  // "ABCD-EFGH-...", 28 letters and digits
    bool set(const std::string &code, bool first);  // false if mistyped. first: this clock made it
    void clear() { *this = Pairing(); }

    bool ready() const { return ready_; }
    bool first() const { return first_; }
    const std::string &code() const { return code_; }

    // Mailbox names at the relay. Only the two clocks can work them out.
    const std::string &my_box() const { return box_[!first_]; }
    const std::string &their_box() const { return box_[first_]; }

    // Encrypts for the other clock, as text. what names the message, so one
    // can't be passed off as another. Each direction has its own key.
    std::string seal(Platform &p, const std::string &what, const std::string &text) const;
    bool open(const std::string &what, const std::string &sealed, std::string &text) const;

private:
    bool ready_ = false, first_ = false;
    std::string code_, box_[2];
    Key key_[2] = {};
};
