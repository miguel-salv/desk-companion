#include "sim_platform.h"
#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <arpa/inet.h>
#include <cstring>
#include <ifaddrs.h>
#include <sstream>
#include <netinet/in.h>

void SimPlatform::advance(int64_t real_ms) {
    ms += real_ms * speed;
    real_ms_ += real_ms;
    if (wifi_returns_at >= 0 && ms >= wifi_returns_at) {
        wifi_on = true;
        wifi_returns_at = -1;
    }
    if (!wifi_on) joined_at_ = -1;
}

// The pretend networks nearby. See README.md.
static const struct { const char *name, *password; int bars; } NEARBY[] = {
    {"Simulated Wi-Fi", "password", 4}, {"Cafe Next Door", "", 3}, {"Neighbours", "not telling", 1}};

void SimPlatform::wifiConnect(const std::string &name, const std::string &password) {
    joined_at_ = -1;
    tried_at_ = ms;
    trouble_ = WifiTrouble::NotFound;
    for (auto &n : NEARBY) {
        if (!wifi_on || name != n.name) continue;
        trouble_ = password == n.password ? WifiTrouble::None : WifiTrouble::WrongPassword;
        if (trouble_ == WifiTrouble::None) joined_at_ = ms;
    }
}

Poll SimPlatform::scanPoll(std::vector<WifiNetwork> &out) {
    if (ms - scan_at_ < 2000) return Poll::Pending;
    out.clear();
    if (wifi_on) for (auto &n : NEARBY) out.push_back({n.name, n.bars, *n.password != 0});
    return Poll::Ok;
}

static std::string mac_address() {  // where a phone on the same Wi-Fi can find this Mac
    std::string found = "127.0.0.1";
    struct ifaddrs *all = nullptr;
    if (getifaddrs(&all) != 0) return found;
    for (struct ifaddrs *i = all; i; i = i->ifa_next) {
        if (!i->ifa_addr || i->ifa_addr->sa_family != AF_INET || strncmp(i->ifa_name, "en", 2)) continue;
        char text[INET_ADDRSTRLEN];
        inet_ntop(AF_INET, &((struct sockaddr_in *)i->ifa_addr)->sin_addr, text, sizeof text);
        found = text;
        break;
    }
    freeifaddrs(all);
    return found;
}

void SimPlatform::setupOpen(const std::string &network, const std::string &password) {
    const std::string ip = real_phone ? mac_address() : "127.0.0.1";
    address_ = ip + ":" + std::to_string(page_port);
    scan_text_ = "WIFI:T:WPA;S:" + network + ";P:" + password + ";;";
    page_.start(ip, page_port);
    scan_at_ = ms;
}

void SimPlatform::eraseAll() {
    store_ = {{"sim_new", "1"}};  // so the simulator doesn't fill it in again
    write_store();
    files_.clear();
    std::error_code e;
    if (!store_path_.empty()) std::filesystem::remove_all(store_path_ + ".messages", e);
    if (restart) restart();
}

bool SimPlatform::wifiConnected() { return wifi_on && joined_at_ >= 0 && ms - joined_at_ >= 1200; }

Poll SimPlatform::timeSyncPoll(int64_t &out) {
    if (!time_server_on || !wifiConnected() || ms - sync_at_ < 300) return Poll::Pending;
    out = utc();
    return Poll::Ok;
}

bool SimPlatform::clockChipRead(int64_t &out) {
    out = utc();
    return chip_battery && chip_set;
}

bool SimPlatform::fetchStart(Fetch kind, const std::string &url) {
    fetch_at_[(int)kind] = ms;
    const size_t from = url.find("q=") + 2;
    city_ = url.substr(from, url.find_first_of(",&", from) - from);
    key_ = url.substr(url.find("appid=") + 6, url.find("&units") - url.find("appid=") - 6);
    for (size_t at; (at = city_.find("%20")) != std::string::npos;) city_.replace(at, 3, " ");
    return true;
}

// Made-up weather in stretches of three hours, the same now as in the forecast.
static const struct { const char *name, *main; int id, pop, mm; } SKIES[] = {
    {"Clear", "Clear", 800, 0, 0}, {"Clouds", "Clouds", 804, 10, 0}, {"Drizzle", "Drizzle", 300, 60, 1},
    {"Rain", "Rain", 501, 80, 6}, {"Snow", "Snow", 601, 80, 4}, {"Sleet", "Snow", 611, 70, 4},
    {"Storm", "Thunderstorm", 201, 90, 16}, {"Fog", "Fog", 741, 0, 0}, {"Smoke", "Smoke", 711, 0, 0},
    {"Wind", "Clouds", 803, 0, 0}};

static std::string sky_json(const std::string &word, bool forecast) {
    const auto *s = &SKIES[0];
    const size_t digits = word.find_first_of("0123456789:"), colon = word.find(':');
    for (auto &k : SKIES) if (word.substr(0, digits) == k.name) s = &k;
    const int pop = digits != std::string::npos && digits != colon ? atoi(word.c_str() + digits) : s->pop;
    const std::string mm = colon != std::string::npos ? word.substr(colon + 1) : std::to_string(s->mm);
    const bool wind = !strcmp(s->name, "Wind");
    std::string j = R"("weather":[{"id":)" + std::to_string(s->id) + R"(,"main":")" + s->main + R"("}],"wind":{"speed":)" +
                    (wind ? R"(24,"gust":38})" : R"(5,"gust":9})") + R"(,"clouds":{"all":)" + (s->id == 800 ? "5" : "90") +
                    R"(},"visibility":)" + (s->id == 741 ? "300" : "10000");
    if (forecast) j += R"(,"pop":)" + std::to_string(pop / 100.0);
    if (forecast && s->mm) j += std::string(s->id / 100 == 6 ? R"(,"snow":{"3h":)" : R"(,"rain":{"3h":)") + mm + "}";
    return j;
}

std::string SimPlatform::sky_at(int64_t t) const {
    static const char *const usual[] = {"Clear", "Clouds", "Rain", "Drizzle", "Clear", "Clear", "Clouds", "Storm",
                                        "Rain", "Clear", "Fog", "Clear", "Rain40", "Snow", "Snow", "Clouds", "Wind"};
    const int64_t step = t / 10800;
    if (plan.empty()) return usual[step % 17];
    std::istringstream in(plan);
    std::string word, last = "Clear";
    for (int64_t i = step - plan_from; i >= 0 && in >> word; i--) last = i ? "Clear" : word;
    return last;
}

Poll SimPlatform::fetchPoll(Fetch kind, HttpReply &reply) {
    if (ms - fetch_at_[(int)kind] < 700) return Poll::Pending;
    if (!weather_on || !wifiConnected()) return Poll::Failed;
    if (key_ == "wrong") { reply.status = 401; return Poll::Ok; }
    if (city_ == "Nowhere") { reply.status = 404; return Poll::Ok; }
    auto temp = [](int64_t t) { return 55 + 14 * std::sin(t / 13750.0) + 8 * std::sin(t / 90000.0); };
    const int64_t t = utc();
    reply.status = 200;
    if (kind == Fetch::Weather) {
        reply.body = "{" + sky_json(outside.empty() ? sky_at(t) : outside, false) + R"(,"main":{"temp":)" + std::to_string(temp(t)) +
                     R"(},"name":")" + city_ + "\"}";
        return Poll::Ok;
    }
    reply.body = R"({"list":[)";
    bool any = false;
    for (int i = 0; i < 40; i++) {
        const int64_t at = (t / 10800 + 1 + i) * 10800;  // the end of a stretch
        const std::string sky = sky_at(at - 1);
        if (sky == "End") break;
        if (sky == "Gap") continue;
        reply.body += std::string(any ? "," : "") + R"({"dt":)" + std::to_string(at) + R"(,"main":{"temp":)" + std::to_string(temp(at)) +
                      R"(,"temp_max":)" + std::to_string(temp(at) + 1) + R"(,"temp_min":)" + std::to_string(temp(at) - 1) + "}," +
                      sky_json(sky, true) + R"(,"sys":{"pod":")" + (at / 3600 % 24 > 12 ? "d" : "n") + "\"}}";
        any = true;
    }
    reply.body += "]}";
    return Poll::Ok;
}

// ---- Saved values: one "key=value" per line ----

void SimPlatform::open_store(const std::string &path) {
    store_path_ = path;
    std::ifstream in(path);
    for (std::string line; std::getline(in, line);) {
        const size_t eq = line.find('=');
        if (eq != std::string::npos) store_[line.substr(0, eq)] = line.substr(eq + 1);
    }
}
void SimPlatform::write_store() {
    if (store_path_.empty()) return;
    std::ofstream out(store_path_);
    for (auto &[k, v] : store_) out << k << '=' << v << '\n';
}
std::string SimPlatform::loadText(const char *k, const char *f) { return store_.count(k) ? store_[k] : f; }
void SimPlatform::saveText(const char *k, const std::string &v) { store_[k] = v; write_store(); }
int32_t SimPlatform::loadInt(const char *k, int32_t f) {
    return store_.count(k) ? (int32_t)strtol(store_[k].c_str(), nullptr, 10) : f;
}
void SimPlatform::saveInt(const char *k, int32_t v) { saveText(k, std::to_string(v)); }

// ---- Saved messages: files in a folder next to the saved values ----

bool SimPlatform::saveFile(const std::string &name, const std::string &data) {
    if (store_path_.empty()) { files_[name] = data; return true; }
    std::error_code e;
    const std::filesystem::path folder = store_path_ + ".messages", part = folder / (name + ".part");
    std::filesystem::create_directories(folder, e);
    {
        std::ofstream out(part, std::ios::binary);
        out << data;
        if (!out.flush()) return false;
    }
    std::filesystem::rename(part, folder / name, e);  // all or nothing
    return !e;
}
std::string SimPlatform::loadFile(const std::string &name) {
    if (store_path_.empty()) return files_.count(name) ? files_[name] : "";
    std::ifstream in(store_path_ + ".messages/" + name, std::ios::binary);
    return {std::istreambuf_iterator<char>(in), {}};
}
void SimPlatform::removeFile(const std::string &name) {
    files_.erase(name);
    std::error_code e;
    if (!store_path_.empty()) std::filesystem::remove(store_path_ + ".messages/" + name, e);
}

// The last line of a time zone file is the zone in POSIX form.
std::string mac_timezone() {
    std::ifstream in("/etc/localtime", std::ios::binary);
    std::string all((std::istreambuf_iterator<char>(in)), {});
    while (!all.empty() && all.back() == '\n') all.pop_back();
    const size_t at = all.rfind('\n');
    return at == std::string::npos ? "UTC0" : all.substr(at + 1);
}
