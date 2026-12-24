// Connects the clock's logic to the real Wi-Fi, internet and storage.
#pragma once
#ifdef ARDUINO
#include <DNSServer.h>
#include <Preferences.h>
#include <atomic>
#include "../core/platform.h"
#include "page_server.h"
#include "relay_socket.h"

class EspPlatform : public Platform {
public:
    void begin();
    int64_t nowMs() override;
    void wifiConnect(const std::string &ssid, const std::string &password) override;
    bool wifiConnected() override;
    WifiTrouble wifiTrouble() override;
    void setupOpen(const std::string &network, const std::string &password) override;
    Poll setupStatus() override;
    std::string setupAddress() override { return SETUP_IP; }
    std::string setupScan() override { return "WIFI:T:WPA;S:" + network_ + ";P:" + password_ + ";;"; }
    bool setupRequest(WebRequest &out) override { return page_.request(out, nowMs()); }
    void setupReply(const WebReply &reply) override { page_.reply(reply); }
    void setupClose() override;
    void scanStart() override;
    Poll scanPoll(std::vector<WifiNetwork> &out) override;
    void eraseAll() override;
    void timeSyncStart() override;
    Poll timeSyncPoll(int64_t &utc) override;
    bool clockChipRead(int64_t &utc) override;
    void clockChipWrite(int64_t utc) override;
    bool fetchStart(Fetch kind, const std::string &url) override;
    Poll fetchPoll(Fetch kind, HttpReply &reply) override;
    std::string loadText(const char *key, const char *fallback) override;
    void saveText(const char *key, const std::string &value) override;
    int32_t loadInt(const char *key, int32_t fallback) override;
    void saveInt(const char *key, int32_t value) override;
    bool saveFile(const std::string &name, const std::string &data) override;
    std::string loadFile(const std::string &name) override;
    void removeFile(const std::string &name) override;
    bool linkOpen(const std::string &address) override { return socket_.open(address); }
    Poll linkStatus() override { return socket_.status(); }
    bool linkSend(const std::string &line) override { return socket_.send(line); }
    bool linkReceive(std::string &line) override { return socket_.receive(line); }
    void linkClose() override { socket_.close(); }
    bool crashed() override;
    bool micStart() override;
    void micStop() override;
    void randomBytes(uint8_t *out, size_t n) override;

private:
    struct Job {
        enum State { Idle, Running, Done };
        std::atomic<int> state{Idle};
        std::string url;
        HttpReply reply;
    };
    static void fetch_task(void *job);
    Job jobs_[2];
    Preferences saved_;
    RelaySocket socket_;

    static constexpr const char *SETUP_IP = "192.168.4.1";
    void start_network();
    enum class Stage { Closed, Looking, Open, Failed } stage_ = Stage::Closed;
    std::string network_, password_;
    int channel_ = 1;  // of the strongest network
    Poll scan_ = Poll::Failed;
    DNSServer names_;
    PageServer page_;
    bool files_ok_ = false;
};
#endif
