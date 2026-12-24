#include "setup.h"
#include <ArduinoJson.h>
#include <algorithm>
#include "brain.h"
#include "setup_page.h"

// No I, L, O, U, 0 or 1, so nothing is misread off the screen.
static std::string random_text(Platform &p, size_t n) {
    static const char letters[] = "23456789ABCDEFGHJKMNPQRSTVWXYZ##";
    std::string out;
    while (out.size() < n) {
        uint8_t b;
        p.randomBytes(&b, 1);
        const char c = letters[b & 31];
        if (c != '#') out += c;
    }
    return out;
}

void Setup::open(Platform &p, Brain &b) {
    if (open_) return;
    *this = Setup();
    network_ = "Desk Clock " + random_text(p, 3);
    password_ = random_text(p, 10);
    opened_at_ = p.nowMs();
    open_ = scanning_ = true;
    b.wifi.hold();  // trying to join moves the radio about, which would throw the phone off
    p.setupOpen(network_, password_);
}

void Setup::close(Platform &p, Brain &b) {
    if (!open_) return;
    p.setupClose();
    open_ = ready_ = false;
    b.wifi.release();
}

Setup::Join Setup::join(const Brain &b) const {
    if (!tried_) return Join::NotTried;
    if (b.wifi.online()) return Join::Joined;
    if (!b.wifi.given_up()) return Join::Joining;
    switch (b.wifi.trouble()) {
        case WifiTrouble::WrongPassword: return Join::WrongPassword;
        case WifiTrouble::NotFound:      return Join::NotFound;
        case WifiTrouble::None:          break;
    }
    return Join::NoAnswer;
}

void Setup::tick(Platform &p, Brain &b, int64_t now) {
    if (!open_) return;
    const Poll status = p.setupStatus();
    ready_ = status == Poll::Ok;
    failed_ = status == Poll::Failed;
    std::vector<WifiNetwork> found;
    const Poll scan = scanning_ ? p.scanPoll(found) : Poll::Pending;
    if (scan == Poll::Ok) {
        // A network with several boxes shows up several times. Keep the strongest.
        networks_.clear();
        for (const WifiNetwork &n : found) {
            const bool seen = std::any_of(networks_.begin(), networks_.end(), [&](const WifiNetwork &o) { return o.name == n.name; });
            if (!n.name.empty() && n.name != network_ && !seen && networks_.size() < 12) networks_.push_back(n);
        }
    }
    if (scan != Poll::Pending) scanning_ = false;

    WebRequest r;
    if (ready_ && p.setupRequest(r)) p.setupReply(answer(p, b, r, now));

    // Give the last reply a moment to get out. A clock that has never been set
    // up keeps waiting. Otherwise carry on with the settings it has.
    const bool unused = !in_use(now) && !b.settings().ssid.empty();
    if ((close_soon_ && now >= close_at_) || unused) close(p, b);
}

static WebReply problem(const char *field, const char *message) {
    JsonDocument doc;
    doc["ok"] = false;
    doc["field"] = field;
    doc["message"] = message;
    WebReply r;
    serializeJson(doc, r.body);
    return r;
}
static WebReply fine() {
    WebReply r;
    r.body = "{\"ok\":true}";
    return r;
}

WebReply Setup::answer(Platform &p, Brain &b, const WebRequest &r, int64_t now) {
    WebReply out;
    // Phones ask for well-known pages to see if there is internet. Sending
    // them here instead is what makes the phone open the page by itself.
    if (r.host != p.setupAddress()) {
        out.status = 302;
        out.location = "http://" + p.setupAddress() + "/";
        return out;
    }
    const bool get = r.method == "GET", post = r.method == "POST";
    if (get && r.path == "/") {
        out.type = "text/html; charset=utf-8";
        out.file = SETUP_PAGE;
        out.file_size = sizeof SETUP_PAGE;
        return out;
    }
    // Only our own page adds this mark, so another web page can't change anything.
    if (r.path.rfind("/api/", 0) != 0 || !r.ours) {
        out.status = 404;
        out.type = "text/plain";
        out.body = "Not here";
        return out;
    }
    heard_at_ = now;
    if (get && r.path == "/api/state") {
        out.body = state(p, b);
        return out;
    }
    if (post && r.path == "/api/save") return save(b, r.body);
    if (TWO_CLOCKS && post && r.path == "/api/new-code") {
        if (b.pair_new().empty()) return problem("pair", "The code could not be saved. Try again.");
        return fine();
    }
    if (post && r.path == "/api/scan") {
        if (!scanning_ && !(tried_ && join(b) == Join::Joining)) {
            p.scanStart();
            scanning_ = true;
        }
        return fine();
    }
    if (post && r.path == "/api/close") {
        close_soon_ = true;
        close_at_ = now + 1000;
        return fine();
    }
    out.status = 404;
    return out;
}

std::string Setup::state(Platform &, Brain &b) {
    static const char *const joins[] = {"", "joining", "joined", "password", "missing", "silent"};
    const Settings &s = b.settings();
    const Pairing &pairing = b.pal.link.pairing();
    JsonDocument doc;
    doc["wifi"] = s.ssid;
    doc["has_password"] = !s.password.empty();
    doc["city"] = s.city;
    doc["zone"] = s.zone;
    doc["timezone"] = s.timezone;
    doc["has_key"] = !s.weather_key.empty();
    doc["two_clocks"] = (bool)TWO_CLOCKS;  // shows the linking part of the page
    doc["relay"] = s.relay;
    doc["paired"] = pairing.ready();
    if (pairing.first()) doc["code"] = pairing.code();  // to pass on again if it got lost
    doc["scanning"] = scanning_;
    JsonArray list = doc["networks"].to<JsonArray>();
    for (const WifiNetwork &n : networks_) {
        JsonObject o = list.add<JsonObject>();
        o["name"] = n.name;
        o["bars"] = n.bars;
        o["locked"] = n.locked;
    }
    doc["join"] = joins[(int)join(b)];
    doc["online"] = b.wifi.online();
    doc["time_known"] = b.clock.known();
    doc["weather"] = b.weather_status();  // empty when all is well
    doc["linked"] = b.pal.link.connected();
    std::string out;
    serializeJson(doc, out);
    return out;
}

static std::string trimmed(const std::string &s) {
    const size_t a = s.find_first_not_of(" \t"), b = s.find_last_not_of(" \t");
    return a == std::string::npos ? "" : s.substr(a, b - a + 1);
}

// Checks everything first, so a mistake in one box changes nothing.
WebReply Setup::save(Brain &b, const std::string &body) {
    JsonDocument doc;
    if (deserializeJson(doc, body) || !doc.is<JsonObject>()) return problem("", "The clock could not read that. Try again.");
    for (JsonPair kv : doc.as<JsonObject>()) {
        const std::string v = kv.value() | "";
        if (std::any_of(v.begin(), v.end(), [](unsigned char c) { return c < 32 || c == 127; }))
            return problem("", "One of the boxes has a character the clock can't use.");
    }
    auto has = [&](const char *name) { return doc[name].is<const char *>(); };
    auto get = [&](const char *name) { return std::string(doc[name] | ""); };
    const Settings old = b.settings();
    Settings next = old;

    if (has("wifi")) {
        if (!next.set("wifi", get("wifi"))) return problem("wifi", "Wi-Fi names have at most 32 characters.");
        if (next.ssid != old.ssid) next.password.clear();
    }
    if (has("password")) {
        const std::string password = get("password");
        if ((!password.empty() && password.size() < 8) || !next.set("password", password))
            return problem("password", "Wi-Fi passwords have 8 to 64 characters.");
    }
    if (has("city") && !next.set("city", trimmed(get("city")))) return problem("city", "That city name is too long.");
    if ((has("timezone") && !next.set("timezone", get("timezone"))) || (has("zone") && !next.set("zone", get("zone"))))
        return problem("zone", "The clock doesn't know that time zone.");
    if (has("key") && !next.set("key", trimmed(get("key")))) return problem("key", "That key is too long.");
    if (TWO_CLOCKS && has("relay") && !relay_looks_valid(trimmed(get("relay"))))
        return problem("relay", "Use numbers, like 192.168.1.5:7707.");
    if (TWO_CLOCKS && has("relay")) next.set("relay", trimmed(get("relay")));

    const std::string code = TWO_CLOCKS ? trimmed(get("pair")) : "";
    if (!code.empty()) {
        Pairing theirs;
        const Pairing &mine = b.pal.link.pairing();
        if (!theirs.set(code, false)) return problem("pair", "That code isn't right. Check it against the other clock's page.");
        if (mine.ready() && mine.first() && theirs.their_box() == mine.my_box())
            return problem("pair", "That is this clock's own code. Enter it on the other clock.");
        if (!b.pair_with(code)) return problem("pair", "The code could not be saved. Try again.");
    }
    b.apply(next);
    if (!next.ssid.empty()) {
        if (!b.wifi.online()) b.wifi.try_once();
        tried_ = true;
    }
    return fine();
}
