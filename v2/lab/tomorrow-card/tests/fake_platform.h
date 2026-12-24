// A pretend world for the tests. Time only moves when a test moves it.
#pragma once
#include <map>
#include <set>
#include <sstream>
#include <string>
#include <vector>
#include "core/platform.h"

// A relay that can go wrong in every way we expect a real one to.
struct FakeRelay {
    bool up = true, lose = false, repeat = false, shuffle = false;
    std::map<std::string, std::map<std::string, std::pair<int, std::string>>> boxes;  // box, slot, id and data
    std::vector<std::string> seen;  // everything it was told
    int ids = 0, generation = 0;
    uint32_t seed = 7;
    uint32_t dice(uint32_t n) { seed = seed * 1103515245u + 12345u; return (seed >> 16) % n; }
    void restart(bool forget = false) { generation++; if (forget) boxes.clear(); }
};

struct FakePlatform : Platform {
    // Knobs
    int64_t ms = 0;
    int64_t real_utc = 1782907200;  // 1 Jul 2026, 12:00 UTC, at ms = 0
    bool wifi_exists = true, time_server_works = true, weather_works = true, forecast_works = true;
    int weather_status = 200;
    int64_t chip = 0;  // 0 means the clock chip lost its time
    double temp = 71.6;

    // What happened
    int wifi_attempts = 0, sync_attempts = 0;
    std::vector<std::string> urls;
    int count(const char *part) const {
        int n = 0;
        for (auto &u : urls) n += u.find(part) != std::string::npos;
        return n;
    }
    std::map<std::string, std::string> texts;
    std::map<std::string, int32_t> ints;

    int64_t utc() const { return real_utc + ms / 1000; }

    int64_t nowMs() override { return ms; }
    void wifiConnect(const std::string &name, const std::string &password) override {
        wifi_attempts++;
        joined_ = (right_name.empty() || name == right_name) && (right_password.empty() || password == right_password);
        trouble_ = joined_ ? WifiTrouble::None : name == right_name ? WifiTrouble::WrongPassword : WifiTrouble::NotFound;
    }
    bool wifiConnected() override { return joined_ && wifi_exists; }
    WifiTrouble wifiTrouble() override { return trouble_; }
    std::string right_name, right_password;  // empty: anything works

    // The setup page. Tests put a request in and look at the reply.
    bool setup_open = false, setup_works = true, erased = false;
    int scans = 0;
    std::vector<WebRequest> requests;
    WebReply reply;
    void setupOpen(const std::string &, const std::string &) override { setup_open = true; scans++; }
    Poll setupStatus() override { return setup_works ? Poll::Ok : Poll::Failed; }
    std::string setupAddress() override { return "192.168.4.1"; }
    std::string setupScan() override { return "WIFI:"; }
    bool setupRequest(WebRequest &out) override {
        if (requests.empty()) return false;
        out = requests.front();
        requests.erase(requests.begin());
        return true;
    }
    void setupReply(const WebReply &r) override { reply = r; }
    void setupClose() override { setup_open = false; }
    void scanStart() override { scans++; }
    Poll scanPoll(std::vector<WifiNetwork> &out) override { out = {{"home", 4, true}, {"cafe", 2, false}, {"home", 1, true}, {"", 1, true}}; return Poll::Ok; }
    void eraseAll() override { texts.clear(); ints.clear(); files.clear(); erased = true; }
    void timeSyncStart() override { sync_attempts++; }
    Poll timeSyncPoll(int64_t &out) override {
        if (!time_server_works) return Poll::Pending;  // a lost packet is just silence
        out = utc();
        return Poll::Ok;
    }
    bool clockChipRead(int64_t &out) override { out = chip; return chip != 0; }
    void clockChipWrite(int64_t t) override { chip = t; }
    bool fetchStart(Fetch, const std::string &url) override { urls.push_back(url); return true; }
    Poll fetchPoll(Fetch kind, HttpReply &r) override {
        if (!wifiConnected()) return Poll::Failed;
        if (kind == Fetch::Weather) {
            if (!weather_works) return Poll::Failed;
            r.status = weather_status;
            r.body = R"({"weather":[{"main":"Clear"}],"main":{"temp":)" + std::to_string(temp) +
                     R"(},"wind":{"speed":3},"name":"Testville"})";
        } else {
            if (!forecast_works) return Poll::Failed;
            r.status = 200;
            r.body = forecast_json(utc());
        }
        return Poll::Ok;
    }
    static std::string forecast_json(int64_t from) {
        std::string s = R"({"list":[)";
        for (int i = 0; i < 40; i++) {
            if (i) s += ",";
            s += R"({"dt":)" + std::to_string(from + i * 10800) + R"(,"main":{"temp_max":)" +
                 std::to_string(60 + i % 8) + R"(,"temp_min":)" + std::to_string(50 - i % 8) +
                 R"(},"weather":[{"main":"Rain"}],"wind":{"speed":2}})";
        }
        return s + "]}";
    }
    std::string loadText(const char *k, const char *f) override { return texts.count(k) ? texts[k] : f; }
    void saveText(const char *k, const std::string &v) override { if (write()) texts[k] = v; }
    int32_t loadInt(const char *k, int32_t f) override { return ints.count(k) ? ints[k] : f; }
    void saveInt(const char *k, int32_t v) override { if (write()) ints[k] = v; }
    int writes_left = -1;  // of any kind, then nothing more is written, as if the power went. -1: plenty
    bool write() { if (writes_left > 0) writes_left--; else if (writes_left == 0) return false; return true; }

    std::map<std::string, std::string> files;
    bool storage_works = true;
    int saves_left = -1;  // then the disk is full. -1: plenty
    bool saveFile(const std::string &n, const std::string &d) override {
        if (saves_left == 0 || !write()) return false;
        if (saves_left > 0) saves_left--;
        if (storage_works) files[n] = d;
        return storage_works;
    }
    std::string loadFile(const std::string &n) override { return files.count(n) ? files[n] : ""; }
    void removeFile(const std::string &n) override { files.erase(n); }

    FakeRelay *relay = nullptr;
    bool linkOpen(const std::string &) override {
        linked_ = relay && relay->up && wifiConnected();
        generation_ = relay ? relay->generation : 0;
        box_.clear(); lines_.clear(); told_.clear();
        return linked_;
    }
    Poll linkStatus() override {
        return linked_ && relay->up && wifiConnected() && generation_ == relay->generation ? Poll::Ok : Poll::Failed;
    }
    bool linkSend(const std::string &line) override {
        if (linkStatus() != Poll::Ok) return false;
        relay->seen.push_back(line);
        if (relay->lose && relay->dice(3) == 0) return true;
        std::istringstream in(line);
        std::string cmd, a, b, c;
        in >> cmd >> a >> b >> c;
        if (cmd == "JOIN") { box_ = a; told_.clear(); }
        if (cmd == "PING") lines_.push_back("PONG");
        if (cmd == "SEND") { relay->boxes[a][b] = {++relay->ids, c}; lines_.push_back("KEPT " + b); }
        if (cmd == "DONE") {
            auto &box = relay->boxes[box_];
            for (auto i = box.begin(); i != box.end(); ++i)
                if (std::to_string(i->second.first) == a) { box.erase(i); break; }
        }
        return true;
    }
    bool linkReceive(std::string &line) override {
        if (linkStatus() != Poll::Ok) return false;
        if (!box_.empty()) for (auto &[slot, item] : relay->boxes[box_]) {
            if (!told_.insert(item.first).second) continue;
            const std::string msg = "MSG " + std::to_string(item.first) + " " + slot + " " + item.second;
            for (int i = 0; i < (relay->repeat ? 3 : 1); i++)
                if (!relay->lose || relay->dice(3)) lines_.push_back(msg);
        }
        if (lines_.empty()) return false;
        const size_t at = relay->shuffle ? relay->dice((uint32_t)lines_.size()) : 0;
        line = lines_[at];
        lines_.erase(lines_.begin() + (long)at);
        return true;
    }
    bool after_crash = false;
    bool crashed() override { return after_crash; }
    int gx = 0, gy = 0, gz = 1000, light = -1;  // pretend sensors
    bool motion(int &x, int &y, int &z) override { x = gx; y = gy; z = gz; return true; }
    int lux() override { return light; }
    void linkClose() override { linked_ = false; }
    void randomBytes(uint8_t *out, size_t n) override {
        static uint32_t seed = 99;
        for (size_t i = 0; i < n; i++) out[i] = (uint8_t)((seed = seed * 1664525u + 1013904223u) >> 24);
    }

private:
    bool joined_ = false, linked_ = false;
    WifiTrouble trouble_ = WifiTrouble::None;
    int generation_ = 0;
    std::string box_;
    std::vector<std::string> lines_;
    std::set<int> told_;
};
