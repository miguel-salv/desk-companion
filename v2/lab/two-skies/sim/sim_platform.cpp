#include "sim_platform.h"
#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <arpa/inet.h>
#include <cstring>
#include <ifaddrs.h>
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

// Where the real service says a city is. An unknown one gets no place, so that can be tried too.
static std::string place(const std::string &city) {
    static const struct { const char *name, *at; } cities[] = {
        {"New York", R"("lon":-74.01,"lat":40.71)"}, {"Chicago", R"("lon":-87.65,"lat":41.85)"}, {"London", R"("lon":-0.13,"lat":51.51)"},
        {"Tokyo", R"("lon":139.69,"lat":35.69)"}, {"Sydney", R"("lon":151.21,"lat":-33.87)"}, {"Oslo", R"("lon":10.75,"lat":59.91)"},
        {"Tromso", R"("lon":18.96,"lat":69.65)"}, {"Quito", R"("lon":-78.5,"lat":-0.23)"}, {"Denver", R"("lon":-104.98,"lat":39.74)"}};
    for (auto &c : cities) if (city == c.name) return R"("coord":{)" + std::string(c.at) + "},";
    return "";
}

// Made-up weather that changes every hour, so a refresh is easy to see.
Poll SimPlatform::fetchPoll(Fetch kind, HttpReply &reply) {
    if (ms - fetch_at_[(int)kind] < 700) return Poll::Pending;
    if (!weather_on || !wifiConnected()) return Poll::Failed;
    if (key_ == "wrong") { reply.status = 401; return Poll::Ok; }
    if (city_ == "Nowhere") { reply.status = 404; return Poll::Ok; }
    static const char *const skies[] = {"Clear", "Clouds", "Rain", "Clear", "Snow"};
    auto temp = [](int64_t t) { return 62 + 14 * std::sin(t / 13750.0) + 8 * std::sin(t / 90000.0); };
    auto sky = [](int64_t t) { return std::string(skies[t / 3600 % 5]); };
    const int64_t t = utc();
    reply.status = 200;
    if (kind == Fetch::Weather) {
        reply.body = R"({"weather":[{"main":")" + sky(t) + R"("}],"main":{"temp":)" + std::to_string(temp(t)) +
                     R"(},"wind":{"speed":5},)" + place(city_) + R"("name":")" + city_ + "\"}";
        return Poll::Ok;
    }
    reply.body = R"({"list":[)";
    for (int i = 0; i < 40; i++) {
        const int64_t at = (t / 10800 + 1 + i) * 10800;
        reply.body += std::string(i ? "," : "") + R"({"dt":)" + std::to_string(at) + R"(,"main":{"temp_max":)" +
                      std::to_string(temp(at) + 3) + R"(,"temp_min":)" + std::to_string(temp(at) - 3) +
                      R"(},"weather":[{"main":")" + sky(at / 86400 * 3600) + R"("}],"wind":{"speed":5}})";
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
