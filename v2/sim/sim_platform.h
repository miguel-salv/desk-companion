// The simulated world: a pretend Wi-Fi network, time server and weather
// service, each of which can be broken on purpose.
#pragma once
#include <functional>
#include <map>
#include <string>
#include "core/platform.h"
#include "device/page_server.h"
#include "device/relay_socket.h"

struct SimPlatform : Platform {
    // Things to break
    bool wifi_on = true, time_server_on = true, weather_on = true, chip_battery = false;
    bool relay_on = true;  // whether this clock can reach the relay
    int64_t wifi_returns_at = -1;  // for "late Wi-Fi"
    int speed = 1;
    int page_port = 7782;
    bool real_phone = false;  // let a phone on the same Wi-Fi as this Mac open the setup page
    std::function<void()> restart;

    int64_t ms = 0;          // simulated time since power-up
    int64_t world_utc = 0;   // the true time at ms = 0
    bool chip_set = false;

    void advance(int64_t real_ms);
    int64_t utc() const { return world_utc + ms / 1000; }

    void open_store(const std::string &path);

    int64_t nowMs() override { return ms; }
    void wifiConnect(const std::string &ssid, const std::string &password) override;
    bool wifiConnected() override;
    WifiTrouble wifiTrouble() override { return ms - tried_at_ > 2500 ? trouble_ : WifiTrouble::None; }

    // There is no clock Wi-Fi to join here. The page is served on this Mac.
    void setupOpen(const std::string &network, const std::string &password) override;
    Poll setupStatus() override { return page_.running() ? Poll::Ok : Poll::Failed; }
    std::string setupAddress() override { return address_; }
    std::string setupScan() override { return real_phone ? "http://" + address_ : scan_text_; }
    bool setupRequest(WebRequest &out) override { return page_.request(out, real_ms_); }
    void setupReply(const WebReply &r) override { page_.reply(r); }
    void setupClose() override { page_.stop(); }
    void scanStart() override { scan_at_ = ms; }
    Poll scanPoll(std::vector<WifiNetwork> &out) override;
    void eraseAll() override;
    void timeSyncStart() override { sync_at_ = ms; }
    Poll timeSyncPoll(int64_t &out) override;
    bool clockChipRead(int64_t &out) override;
    void clockChipWrite(int64_t) override { chip_set = true; }
    bool fetchStart(Fetch kind, const std::string &url) override;
    Poll fetchPoll(Fetch kind, HttpReply &reply) override;
    std::string loadText(const char *key, const char *fallback) override;
    void saveText(const char *key, const std::string &value) override;
    int32_t loadInt(const char *key, int32_t fallback) override;
    void saveInt(const char *key, int32_t value) override;
    bool saveFile(const std::string &name, const std::string &data) override;
    std::string loadFile(const std::string &name) override;
    void removeFile(const std::string &name) override;

    // The relay is real: a program on this Mac.
    bool linkOpen(const std::string &address) override { return relay_on && socket_.open(address); }
    Poll linkStatus() override { return relay_on && wifiConnected() ? socket_.status() : Poll::Failed; }
    bool linkSend(const std::string &line) override { return socket_.send(line); }
    bool linkReceive(std::string &line) override { return socket_.receive(line); }
    void linkClose() override { socket_.close(); }
    std::function<bool(bool)> mic;  // turns the Mac's microphone on or off
    bool micStart() override { return mic && mic(true); }
    void micStop() override { if (mic) mic(false); }
    void randomBytes(uint8_t *out, size_t n) override { arc4random_buf(out, n); }

private:
    void write_store();
    int64_t joined_at_ = -1, tried_at_ = 0, scan_at_ = 0, real_ms_ = 0, sync_at_ = 0, fetch_at_[FETCH_KINDS] = {};
    WifiTrouble trouble_ = WifiTrouble::None;
    std::string city_, key_, address_, scan_text_;
    RelaySocket socket_;
    PageServer page_;
    std::map<std::string, std::string> files_;  // used when nothing is being saved
    std::string store_path_;
    std::map<std::string, std::string> store_;
};

std::string mac_timezone();  // this Mac's own time zone, in POSIX form
