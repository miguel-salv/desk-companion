#ifdef ARDUINO
#include "esp_platform.h"
#include <esp_system.h>
#include <Arduino.h>
#include <LittleFS.h>
#include <WiFi.h>
#include <esp_crt_bundle.h>
#include <esp_http_client.h>
#include <esp_random.h>
#include <esp_sntp.h>
#include <esp_timer.h>
#include <nvs_flash.h>
#include <algorithm>
#include "board.h"
#include "board_audio.h"

static std::atomic<int64_t> synced_utc{0};
static std::atomic<bool> has_address{false};
static std::atomic<int> why_dropped{0};

void EspPlatform::begin() {
    if (!saved_.begin("clock", false)) Serial.println("[storage] could not open; nothing will be saved");
    // The big spare part of the flash. Formatted the first time, which takes a while.
    files_ok_ = LittleFS.begin(true, "/littlefs", 5, "ffat");
    if (!files_ok_) Serial.println("[storage] could not open; messages can't be sent or received");
    WiFi.persistent(false);  // the login is kept in our own settings
    WiFi.setAutoReconnect(false);  // WifiLink decides when to try again
    WiFi.onEvent([](arduino_event_id_t event, arduino_event_info_t info) {
        if (event == ARDUINO_EVENT_WIFI_STA_GOT_IP) has_address = true;
        if (event == ARDUINO_EVENT_WIFI_STA_LOST_IP) has_address = false;
        if (event == ARDUINO_EVENT_WIFI_STA_DISCONNECTED) {
            has_address = false;
            why_dropped = info.wifi_sta_disconnected.reason;
        }
    });
    WiFi.mode(WIFI_STA);
    sntp_set_time_sync_notification_cb([](struct timeval *tv) { synced_utc = tv->tv_sec; });
}

int64_t EspPlatform::nowMs() { return esp_timer_get_time() / 1000; }

void EspPlatform::wifiConnect(const std::string &ssid, const std::string &password) {
    WiFi.disconnect();  // waits until the old network has gone
    has_address = false;
    why_dropped = 0;
    WiFi.begin(ssid.c_str(), password.c_str());
}
bool EspPlatform::wifiConnected() { return has_address; }

WifiTrouble EspPlatform::wifiTrouble() {
    switch (why_dropped) {
        case WIFI_REASON_4WAY_HANDSHAKE_TIMEOUT:
        case WIFI_REASON_HANDSHAKE_TIMEOUT:
        case WIFI_REASON_AUTH_FAIL:
        case WIFI_REASON_MIC_FAILURE:
            return WifiTrouble::WrongPassword;
        case WIFI_REASON_NO_AP_FOUND:
            return WifiTrouble::NotFound;
        default:
            return WifiTrouble::None;
    }
}

// ---- Setting up from a phone ----
//
// The clock has one radio, so its own network has to sit on the same channel
// as the home Wi-Fi it joins, and phones drop off if it moves. So look around
// first, then start on the channel of the strongest network: probably home.

void EspPlatform::setupOpen(const std::string &network, const std::string &password) {
    network_ = network;
    password_ = password;
    stage_ = Stage::Looking;
    scanStart();
}

void EspPlatform::start_network() {
    if (has_address) channel_ = WiFi.channel();
    const IPAddress ip(192, 168, 4, 1);
    const bool up = WiFi.mode(WIFI_AP_STA) && WiFi.softAPConfig(ip, ip, IPAddress(255, 255, 255, 0)) &&
                    WiFi.softAP(network_.c_str(), password_.c_str(), channel_) && page_.start(SETUP_IP, 80);
    // Every name leads here, which is how phones notice there is a page to show.
    // Not also announced over DHCP: phones expect a different kind of page there.
    if (up && !names_.start(53, "", ip)) Serial.println("[setup] the page won't open by itself");
    if (!up) Serial.println("[setup] could not start");
    stage_ = up ? Stage::Open : Stage::Failed;
}

Poll EspPlatform::setupStatus() {
    return stage_ == Stage::Open ? Poll::Ok : stage_ == Stage::Looking ? Poll::Pending : Poll::Failed;
}

void EspPlatform::setupClose() {
    page_.stop();
    names_.stop();
    WiFi.softAPdisconnect(false);
    WiFi.mode(WIFI_STA);
    WiFi.scanDelete();
    stage_ = Stage::Closed;
}

void EspPlatform::scanStart() { scan_ = WiFi.scanNetworks(true) == WIFI_SCAN_FAILED ? Poll::Failed : Poll::Pending; }

Poll EspPlatform::scanPoll(std::vector<WifiNetwork> &out) {
    const int found = scan_ == Poll::Pending ? WiFi.scanComplete() : WIFI_SCAN_FAILED;
    if (found == WIFI_SCAN_RUNNING) return Poll::Pending;
    scan_ = found < 0 ? Poll::Failed : Poll::Ok;
    if (found >= 0) {
        std::vector<int> order(found);
        for (int i = 0; i < found; i++) order[i] = i;
        std::sort(order.begin(), order.end(), [](int a, int b) { return WiFi.RSSI(a) > WiFi.RSSI(b); });
        if (found) channel_ = WiFi.channel(order[0]);
        out.clear();
        for (int i : order) {
            const int strength = WiFi.RSSI(i);
            out.push_back({WiFi.SSID(i).c_str(), strength > -60 ? 4 : strength > -70 ? 3 : strength > -80 ? 2 : 1,
                           WiFi.encryptionType(i) != WIFI_AUTH_OPEN});
        }
        WiFi.scanDelete();
    }
    if (stage_ == Stage::Looking) start_network();  // even if nothing was found
    return scan_;
}

void EspPlatform::eraseAll() {
    saved_.end();
    if (files_ok_) LittleFS.format();
    WiFi.mode(WIFI_OFF);
    nvs_flash_deinit();
    nvs_flash_erase();  // all of it, so old Wi-Fi passwords don't linger
    ESP.restart();
}

void EspPlatform::timeSyncStart() {
    synced_utc = 0;
    // Restarts the time client, with the locking it needs. It also sets the
    // time zone, so hand it the one already in use.
    const char *zone = getenv("TZ");
    const std::string keep = zone ? zone : "UTC0";
    configTzTime(keep.c_str(), "pool.ntp.org", "time.nist.gov");
}
Poll EspPlatform::timeSyncPoll(int64_t &utc) {
    utc = synced_utc;
    return utc ? Poll::Ok : Poll::Pending;  // the caller has its own time limit
}

bool EspPlatform::clockChipRead(int64_t &utc) { return board_clock_read(utc); }
void EspPlatform::clockChipWrite(int64_t utc) { board_clock_write(utc); }

// ---- Web requests, each in its own task so the screen never waits ----

void EspPlatform::fetch_task(void *arg) {
    Job &job = *(Job *)arg;
    esp_http_client_config_t config = {};
    config.url = job.url.c_str();
    config.timeout_ms = 10000;
    config.crt_bundle_attach = esp_crt_bundle_attach;  // check the server really is who it says
    if (esp_http_client_handle_t client = esp_http_client_init(&config)) {
        if (esp_http_client_open(client, 0) == ESP_OK && esp_http_client_fetch_headers(client) >= 0) {
            job.reply.status = esp_http_client_get_status_code(client);
            char part[1024];
            for (int n; (n = esp_http_client_read(client, part, sizeof part)) > 0 && job.reply.body.size() < 65536;)
                job.reply.body.append(part, n);
        }
        esp_http_client_cleanup(client);
    }
    job.state = Job::Done;
    vTaskDelete(nullptr);
}

bool EspPlatform::fetchStart(Fetch kind, const std::string &url) {
    Job &job = jobs_[(int)kind];
    if (job.state == Job::Running) return false;
    job.url = url;
    job.reply = {};
    job.state = Job::Running;
    if (xTaskCreate(fetch_task, "fetch", 10240, &job, 1, nullptr) == pdPASS) return true;
    job.state = Job::Idle;
    return false;
}

Poll EspPlatform::fetchPoll(Fetch kind, HttpReply &reply) {
    Job &job = jobs_[(int)kind];
    if (job.state == Job::Running) return Poll::Pending;
    if (job.state == Job::Idle) return Poll::Failed;
    reply = std::move(job.reply);
    job.state = Job::Idle;
    return reply.status ? Poll::Ok : Poll::Failed;
}

// ---- Storage. Only writes real changes, to spare the flash ----

std::string EspPlatform::loadText(const char *key, const char *fallback) {
    return saved_.isKey(key) ? std::string(saved_.getString(key).c_str()) : fallback;
}
void EspPlatform::saveText(const char *key, const std::string &value) {
    if (!saved_.isKey(key) || loadText(key, "") != value) saved_.putString(key, value.c_str());
}
int32_t EspPlatform::loadInt(const char *key, int32_t fallback) { return saved_.getInt(key, fallback); }
void EspPlatform::saveInt(const char *key, int32_t value) {
    if (!saved_.isKey(key) || loadInt(key, 0) != value) saved_.putInt(key, value);
}

// ---- Saved messages ----

bool EspPlatform::saveFile(const std::string &name, const std::string &data) {
    if (!files_ok_) return false;
    File f = LittleFS.open("/part", "w");
    if (!f) return false;
    const bool ok = f.write((const uint8_t *)data.data(), data.size()) == data.size();
    f.close();
    return ok && LittleFS.rename("/part", ("/" + name).c_str());  // all or nothing
}
std::string EspPlatform::loadFile(const std::string &name) {
    const std::string path = "/" + name;
    if (!files_ok_ || !LittleFS.exists(path.c_str())) return "";
    File f = LittleFS.open(path.c_str(), "r");
    std::string data(f ? f.size() : 0, '\0');
    if (!data.empty()) data.resize(f.read((uint8_t *)&data[0], data.size()));
    return data;
}
void EspPlatform::removeFile(const std::string &name) {
    const std::string path = "/" + name;
    if (files_ok_ && LittleFS.exists(path.c_str())) LittleFS.remove(path.c_str());
}

bool EspPlatform::micStart() { return board_microphone(true); }
void EspPlatform::micStop() { board_microphone(false); }

void EspPlatform::randomBytes(uint8_t *out, size_t n) { esp_fill_random(out, n); }  // truly random once Wi-Fi is on

bool EspPlatform::crashed() {
    switch (esp_reset_reason()) {
        case ESP_RST_PANIC: case ESP_RST_INT_WDT: case ESP_RST_TASK_WDT: case ESP_RST_WDT: return true;
        default: return false;
    }
}
#endif
