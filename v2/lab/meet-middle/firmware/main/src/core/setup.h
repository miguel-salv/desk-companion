// Setting up from a phone. The clock makes its own Wi-Fi network, whose name
// and password are only shown on its screen, and serves one web page there.
//
// The page talks to the clock in JSON:
//   GET  /api/state     everything the page shows. Never the Wi-Fi password or weather key
//   POST /api/save      any of wifi, password, city, zone, timezone, key, relay, pair
//   POST /api/new-code  makes a pairing code, replacing any old one
//   POST /api/scan      looks for Wi-Fi networks again
//   POST /api/close     finished
#pragma once
#include <algorithm>
#include <string>
#include <vector>
#include "platform.h"

class Brain;

class Setup {
public:
    // How joining the home Wi-Fi is going, once the page has been saved.
    enum class Join { NotTried, Joining, Joined, WrongPassword, NotFound, NoAnswer };

    void open(Platform &p, Brain &b);
    void close(Platform &p, Brain &b);
    void tick(Platform &p, Brain &b, int64_t now);

    bool is_open() const { return open_; }
    bool failed() const { return failed_; }  // the network could not be started
    bool ready() const { return ready_; }
    const std::string &network() const { return network_; }
    const std::string &password() const { return password_; }
    bool phone_here(int64_t now) const { return heard_at_ >= 0 && now - heard_at_ < 8000; }
    Join join(const Brain &b) const;

    // Keep the screen lit: just opened, or somebody is using the page.
    bool in_use(int64_t now) const { return open_ && now - std::max(opened_at_, heard_at_) < IDLE_MS; }

private:
    static constexpr int64_t IDLE_MS = 5 * 60 * 1000;

    WebReply answer(Platform &p, Brain &b, const WebRequest &r, int64_t now);
    std::string state(Platform &p, Brain &b);
    WebReply save(Brain &b, const std::string &body);

    bool open_ = false, ready_ = false, failed_ = false, tried_ = false, scanning_ = false, close_soon_ = false;
    int64_t opened_at_ = 0, heard_at_ = -1, close_at_ = 0;
    std::string network_, password_;
    std::vector<WifiNetwork> networks_;
};
