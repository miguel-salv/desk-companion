// Everything the clock's logic needs from the outside world.
// The real board, the simulator and the tests each provide their own version.
#pragma once
#include <cstdint>
#include <string>
#include <vector>

enum class Poll { Pending, Ok, Failed };
enum class Fetch { Weather = 0, Forecast = 1 };

struct HttpReply {
    int status = 0;  // 0 means the server was never reached
    std::string body;
};

enum class WifiTrouble { None, WrongPassword, NotFound };

struct WifiNetwork {
    std::string name;
    int bars = 0;  // 1 to 4
    bool locked = false;
};

struct WebRequest {
    std::string method, path, host, body;
    bool ours = false;  // sent by our own page, not by some other one
};
struct WebReply {
    int status = 200;
    std::string type = "application/json", body, location;
    const uint8_t *file = nullptr;  // sent instead of body. Already gzipped
    size_t file_size = 0;
};

class Platform {
public:
    virtual ~Platform() = default;

    // Milliseconds since power-up. Never jumps or goes backwards.
    virtual int64_t nowMs() = 0;

    // Wi-Fi. There is deliberately no way to turn it off: v1 did that when
    // idle, and a linked clock could not have received anything.
    virtual void wifiConnect(const std::string &ssid, const std::string &password) = 0;
    virtual bool wifiConnected() = 0;
    virtual WifiTrouble wifiTrouble() = 0;  // why the current try is not working, if known

    // The clock's own Wi-Fi network and web page, for setting it up from a phone.
    // Opening also looks for networks. Then scanPoll until it is not Pending.
    virtual void setupOpen(const std::string &network, const std::string &password) = 0;
    virtual Poll setupStatus() = 0;           // Ok: a phone can join now
    virtual std::string setupAddress() = 0;   // as typed in a phone's browser, without http://
    virtual std::string setupScan() = 0;      // what the square code on the screen says
    virtual bool setupRequest(WebRequest &out) = 0;  // false: nobody is asking
    virtual void setupReply(const WebReply &reply) = 0;
    virtual void setupClose() = 0;
    virtual void scanStart() = 0;
    virtual Poll scanPoll(std::vector<WifiNetwork> &out) = 0;  // strongest first

    // Internet time. Start it, then poll. Must not block.
    virtual void timeSyncStart() = 0;
    virtual Poll timeSyncPoll(int64_t &utc_seconds) = 0;

    // Battery-backed clock chip. Returns false if it has no trustworthy time.
    virtual bool clockChipRead(int64_t &utc_seconds) = 0;
    virtual void clockChipWrite(int64_t utc_seconds) = 0;

    // Web requests. fetchStart returns false if one of that kind is still going.
    virtual bool fetchStart(Fetch kind, const std::string &url) = 0;
    virtual Poll fetchPoll(Fetch kind, HttpReply &reply) = 0;

    // Saved values. Keys are at most 15 characters (a limit of ESP32 storage).
    virtual std::string loadText(const char *key, const char *fallback) = 0;
    virtual void saveText(const char *key, const std::string &value) = 0;
    virtual int32_t loadInt(const char *key, int32_t fallback) = 0;
    virtual void saveInt(const char *key, int32_t value) = 0;

    // Saved messages. A save must be all or nothing, even if the power goes.
    virtual bool saveFile(const std::string &name, const std::string &data) = 0;
    virtual std::string loadFile(const std::string &name) = 0;  // empty if missing
    virtual void removeFile(const std::string &name) = 0;

    virtual void eraseAll() = 0;  // forgets everything saved, then restarts

    // The connection to the relay: lines of text, both ways. Must not block.
    virtual bool linkOpen(const std::string &address) = 0;
    virtual Poll linkStatus() = 0;                       // Ok means connected
    virtual bool linkSend(const std::string &line) = 0;  // false: try again later
    virtual bool linkReceive(std::string &line) = 0;     // false: nothing waiting
    virtual void linkClose() = 0;

    // The microphone. While it is on, sound goes to recorder() in voice.h.
    virtual bool micStart() { return false; }  // false: it isn't working
    virtual void micStop() {}

    // Did the last run end in a crash, rather than a power cut or an upload?
    virtual bool crashed() { return false; }

    // The motion sensor, in thousandths of g, and the light sensor. The simulator
    // and tests can pretend. On the board neither is written yet: see lab notes.
    virtual bool motion(int &, int &, int &) { return false; }  // false: nothing new
    virtual int lux() { return -1; }                            // -1: no sensor

    virtual void randomBytes(uint8_t *out, size_t n) = 0;  // fit for making keys
};
