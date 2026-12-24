#include "example.h"
#include <algorithm>
#include <sstream>
#include "core/brain.h"

void Example::begin(Platform &p, Brain &) {
    std::istringstream s(Features::load(p, *this, "state"));
    int mine, theirs;
    bool unsent;
    if (s >> mine >> theirs >> unsent) { mine_ = mine; theirs_ = theirs; unsent_ = unsent; }
}

void Example::save(Platform &p) {
    Features::save(p, *this, "state", std::to_string(mine_) + " " + std::to_string(theirs_) + " " + std::to_string(unsent_));
}

void Example::tick(Platform &p, Brain &b, int64_t now) {
    if (!unsent_ || now < retry_at_) return;
    retry_at_ = now + 5000;  // so ten quick taps make one or two messages, not ten
    if (b.features.send(p, b, *this, std::to_string(mine_)) != Sent::Ok) return;
    unsent_ = false;
    save(p);
}

void Example::hear(Platform &p, Brain &, const std::string &payload, int64_t) {
    theirs_ = std::max(theirs_, atoi(payload.c_str()));
    save(p);
}

void Example::forget(Platform &p, Brain &) {
    *this = Example();
    Features::remove(p, *this, "state");
}

std::string Example::debug(Platform &p, Brain &, const std::string &cmd) {
    if (cmd == "add") add_one(p);
    return "mine=" + std::to_string(mine_) + " theirs=" + std::to_string(theirs_);
}
