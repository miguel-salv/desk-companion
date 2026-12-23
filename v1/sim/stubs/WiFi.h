#ifndef WIFI_H
#define WIFI_H

#include "Arduino.h"

typedef enum {
    WL_IDLE_STATUS = 0,
    WL_NO_SSID_AVAIL,
    WL_SCAN_COMPLETED,
    WL_CONNECTED,
    WL_CONNECT_FAILED,
    WL_CONNECTION_LOST,
    WL_DISCONNECTED
} wl_status_t;

class IPAddress {
public:
    const char *toString() const { return "127.0.0.1"; }
};

class WiFiClass {
public:
    wl_status_t status() { return WL_CONNECTED; }
    void mode(int) {}
    void begin(const char *, const char *) {}
    void disconnect(bool = false) {}
    IPAddress localIP() { return IPAddress(); }
};

static WiFiClass WiFi;

#ifndef WIFI_STA
#define WIFI_STA 1
#endif
#ifndef WIFI_OFF
#define WIFI_OFF 0
#endif

#endif
