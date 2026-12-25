// Decides how the screen behaves when nobody is touching it.
#pragma once
#include <cstdint>

enum class DisplayMode {
    Awake,    // in use
    Resting,  // left alone by day: the clock page, a little dimmer
    Night,    // left alone at night: the dim night clock
};

class DisplayPolicy {
public:
    static constexpr int64_t IDLE_MS     = 90 * 1000;
    static constexpr int     NIGHT_START = 21;  // 9 PM
    static constexpr int     NIGHT_END   = 7;   // 7 AM

    // A change of brightness takes this long from end to end. When something starts
    // or stops ringing the screen dips first, so that the cut isn't a flash.
    static constexpr int GLIDE_MS = 350, DIP = 12;

    static bool night(int hour) { return hour >= NIGHT_START || (hour >= 0 && hour < NIGHT_END); }

    // hour is the local hour, or -1 if the time isn't known yet.
    static DisplayMode choose(int64_t idle_ms, bool ringing, int hour) {
        if (ringing || idle_ms < IDLE_MS) return DisplayMode::Awake;
        return night(hour) ? DisplayMode::Night : DisplayMode::Resting;
    }
    // Backlight percent. Never 0: v1 went fully black.
    // gentle: woken at night, so not full brightness in a dark room.
    // lonely: ignored all day, so a little dimmer than usual.
    static int brightness(DisplayMode m, bool gentle = false, bool lonely = false) {
        switch (m) {
            case DisplayMode::Awake:   return gentle ? 30 : 80;
            case DisplayMode::Resting: return lonely ? 35 : 50;
            case DisplayMode::Night:   return 4;
        }
        return 80;
    }
};
