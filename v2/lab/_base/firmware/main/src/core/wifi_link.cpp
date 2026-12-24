#include "wifi_link.h"

void WifiLink::tick(Platform &p, const Settings &s, int64_t now) {
    if (s.ssid.empty()) {
        state_ = State::NotSet;
        return;
    }
    if (state_ == State::NotSet) restart();

    if (state_ != State::Waiting && p.wifiConnected()) {
        state_ = State::Online;
        if (tries_ == 0) tries_ = 1;  // may come back if it drops
        retry_.now();
        return;
    }
    if (state_ == State::Online) restart();  // just dropped, so try again at once
    // When only one try is allowed, somebody is waiting to hear why it failed.
    if (state_ == State::Connecting) trouble_ = p.wifiTrouble();
    const bool known_bad = tries_ == 0 && trouble_ != WifiTrouble::None && now - attempt_started_ >= SETTLE_MS;
    if (state_ == State::Connecting && (known_bad || now - attempt_started_ >= ATTEMPT_MS)) {
        state_ = State::Waiting;
        retry_.failed(now);
    }
    if (state_ == State::Waiting && tries_ != 0 && retry_.due(now)) {
        if (tries_ > 0) tries_--;
        trouble_ = WifiTrouble::None;
        p.wifiConnect(s.ssid, s.password);
        attempt_started_ = now;
        state_ = State::Connecting;
    }
}
