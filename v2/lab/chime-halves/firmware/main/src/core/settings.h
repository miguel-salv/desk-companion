// Wi-Fi login, city, time zone and weather key. Saved on the device, never
// compiled in. Set from a phone (setup.h) or the serial console.
#pragma once
#include <string>
#include "platform.h"

struct Settings {
    std::string ssid;
    std::string password;
    std::string city;      // "City,State,Country"
    std::string timezone;  // POSIX form, such as EST5EDT,M3.2.0,M11.1.0
    std::string zone;      // the same as a place, such as America/New_York. Only for showing
    std::string weather_key;
    std::string relay;     // "address:port" of the relay that links the clocks

    void load(Platform &p);
    void save(Platform &p) const;

    // name is wifi, password, city, timezone, zone, key or relay.
    // Returns false, changing nothing, if the name or value is no good.
    bool set(const std::string &name, const std::string &value);
};

bool timezone_looks_valid(const std::string &tz);
bool relay_looks_valid(const std::string &address);  // empty, or numbers like 192.168.1.5:7707
void timezone_apply(const std::string &tz);
