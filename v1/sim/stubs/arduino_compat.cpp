#include "Arduino.h"
#include "esp_timer.h"

#include <chrono>
#include <thread>

static const auto kSimStart = std::chrono::steady_clock::now();

SimSerial Serial;

uint32_t millis(void) {
    auto d = std::chrono::steady_clock::now() - kSimStart;
    return (uint32_t)std::chrono::duration_cast<std::chrono::milliseconds>(d).count();
}

void delay(uint32_t ms) {
    std::this_thread::sleep_for(std::chrono::milliseconds(ms));
}

int64_t esp_timer_get_time(void) {
    auto d = std::chrono::steady_clock::now() - kSimStart;
    return (int64_t)std::chrono::duration_cast<std::chrono::microseconds>(d).count();
}

bool getLocalTime(struct tm *info, uint32_t timeout_ms) {
    (void)timeout_ms;
    if (!info) return false;
    time_t now = time(nullptr);
    if (now < (time_t)1609459200) return false;
    localtime_r(&now, info);
    return true;
}

void configTime(long gmt_offset_sec, int daylight_offset_sec,
                const char *server1, const char *server2) {
    (void)gmt_offset_sec;
    (void)daylight_offset_sec;
    (void)server1;
    (void)server2;
}
