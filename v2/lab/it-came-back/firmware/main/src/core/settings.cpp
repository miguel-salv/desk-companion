#include "settings.h"
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <ctime>

void Settings::load(Platform &p) {
    ssid        = p.loadText("wifi_ssid", "");
    password    = p.loadText("wifi_pass", "");
    city        = p.loadText("city", "");
    timezone    = p.loadText("timezone", "UTC0");
    zone        = p.loadText("zone", "");
    weather_key = p.loadText("weather_key", "");
    relay       = p.loadText("relay", "");
    if (!timezone_looks_valid(timezone)) timezone = "UTC0";
}

void Settings::save(Platform &p) const {
    p.saveText("wifi_ssid", ssid);
    p.saveText("wifi_pass", password);
    p.saveText("city", city);
    p.saveText("timezone", timezone);
    p.saveText("zone", zone);
    p.saveText("weather_key", weather_key);
    p.saveText("relay", relay);
}

bool Settings::set(const std::string &name, const std::string &value) {
    if (name == "wifi" && value.size() <= 32)          ssid = value;
    else if (name == "password" && value.size() <= 64) password = value;
    else if (name == "city" && value.size() <= 80)     city = value;
    else if (name == "timezone" && timezone_looks_valid(value)) timezone = value;
    else if (name == "zone" && value.size() <= 40)     zone = value;
    else if (name == "key" && value.size() <= 64)      weather_key = value;
    else if (name == "relay" && value.size() <= 80)    relay = value;
    else return false;
    return true;
}

// A name of three or more letters (or <+03> style), then an offset.
bool timezone_looks_valid(const std::string &tz) {
    if (tz.size() > 60) return false;
    size_t i = 0;
    if (!tz.empty() && tz[0] == '<') {
        i = tz.find('>');
        if (i == std::string::npos || i < 4) return false;
        i++;
    } else {
        while (i < tz.size() && isalpha((unsigned char)tz[i])) i++;
        if (i < 3) return false;
    }
    if (i < tz.size() && (tz[i] == '+' || tz[i] == '-')) i++;
    return i < tz.size() && isdigit((unsigned char)tz[i]);
}

bool relay_looks_valid(const std::string &address) {
    if (address.empty()) return true;
    int a, b, c, d, port, used = 0;
    if (sscanf(address.c_str(), "%3d.%3d.%3d.%3d:%5d%n", &a, &b, &c, &d, &port, &used) != 5) return false;
    if (used != (int)address.size() || port < 1 || port > 65535) return false;
    for (int n : {a, b, c, d}) if (n < 0 || n > 255) return false;
    return true;
}

void timezone_apply(const std::string &tz) {
    setenv("TZ", tz.c_str(), 1);
    tzset();
}
