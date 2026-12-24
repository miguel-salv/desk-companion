// Keeps trying to stay on Wi-Fi, without ever making anything else wait.
#pragma once
#include "platform.h"
#include "retry.h"
#include "settings.h"

class WifiLink {
public:
    enum class State { NotSet, Connecting, Online, Waiting };

    void tick(Platform &p, const Settings &s, int64_t now);
    void restart() { state_ = State::Waiting; retry_.now(); }
    State state() const { return state_; }
    bool online() const { return state_ == State::Online; }

    // While a phone is setting the clock up, only try when told to.
    void hold() { tries_ = 0; }
    void try_once() { tries_ = 1; restart(); }
    void release() { tries_ = -1; if (!online()) restart(); }
    bool given_up() const { return tries_ == 0 && state_ != State::Connecting && !online(); }
    WifiTrouble trouble() const { return trouble_; }  // why the last try failed

private:
    static constexpr int64_t ATTEMPT_MS = 15000, SETTLE_MS = 6000;  // radios often fail once, then work
    State state_ = State::Waiting;
    int tries_ = -1;  // how many more are allowed; -1 means no limit
    WifiTrouble trouble_ = WifiTrouble::None;
    int64_t attempt_started_ = 0;
    Retry retry_{2000, 60000};
};
