// The whole clock, minus drawing and hardware. Call tick() often.
#pragma once
#include <string>
#include "alarm.h"
#include "clock_keeper.h"
#include "display_mode.h"
#include "friend.h"
#include "mood.h"
#include "settings.h"
#include "setup.h"
#include "solo.h"
#include "star_catch.h"
#include "timers.h"
#include "two_clocks.h"
#include "weather.h"
#include "wifi_link.h"

enum class Ringing { No, Alarm, Timer };

class Brain {
public:
    Brain(Platform &p, int screen_w, int screen_h, int player_y)
        : game(screen_w, screen_h, player_y), p_(p) {}

    void begin();
    void tick();

    int64_t now() { return p_.nowMs(); }
    bool local_time(struct tm &out) { return clock.local(p_.nowMs(), out); }

    void touched() { last_touch_ = p_.nowMs(); mood.touched(last_touch_); }
    void pet() { mood.petted(p_.nowMs()); }  // Kirby was tapped
    DisplayMode display() const { return display_; }
    int brightness() const { return (int)level_; }  // percent. Glides to a new level

    // The alarm goes first if the timer runs out at the same time.
    Ringing ringing() const {
        return alarm_ringing_ ? Ringing::Alarm : timer_ringing_ ? Ringing::Timer : Ringing::No;
    }
    void dismiss();
    static constexpr int64_t RING_LIMIT_MS = 30 * 60 * 1000;  // then give up: nobody is home

    void alarm_changed();                  // call after editing alarm. Saved once the wheels stop
    void alarm_switched();                 // the same, for on and off. Saved at once
    void save_soon() { save_at_ = p_.nowMs() + 1500; }

    // Change one setting by name and act on it straight away.
    bool set_setting(const std::string &name, const std::string &value);
    void apply(const Settings &next);  // the same, for several at once
    const Settings &settings() const { return settings_; }

    // Short messages for the corner of the screen. Empty when all is well.
    std::string clock_status();
    std::string weather_status();
    std::string weather_help();  // a second line for weather_status(): what to do about it
    std::string forecast_status();

    WifiLink wifi;
    ClockKeeper clock;
    Weather weather;
    Alarm alarm;
    Stopwatch stopwatch;
    Countdown timer;
    StarCatch game;
    Solo solo;    // Star Lines against Kirby
    Mood mood;
    Friend pal;  // the other clock. Asleep unless TWO_CLOCKS
    Setup setup;  // from a phone

    // The same things, without needing the platform or the time.
    int64_t utc() { return clock.known() ? clock.utc(p_.nowMs()) : 0; }
    bool quiet() const { return quiet_; }  // night, or the time isn't known
    bool say_hi() { return pal.say_hi(p_, utc()); }
    bool send_note(const std::string &text) { return pal.send_note(p_, text, utc()); }
    bool send_doodle(const std::string &data) { return pal.send_doodle(p_, data, utc()); }
    bool send_voice(const std::string &packed) { return pal.send_voice(p_, packed, utc()); }
    bool listen() { return p_.micStart(); }  // to recorder(), in voice.h
    void stop_listening() { p_.micStop(); }
    bool send_kirby() { return pal.send_kirby(p_, utc(), p_.nowMs()); }
    void send_visitor_home() { pal.send_visitor_home(p_, utc()); }
    bool play_match(int spot);
    bool nudge() { return pal.match.nudge(p_.nowMs()); }
    bool play_solo(int spot);
    void new_solo() { solo.start(p_); }
    void close_note() { pal.close_note(p_); }

    void open_setup() { setup.open(p_, *this); }
    void close_setup() { setup.close(p_, *this); touched(); }
    std::string setup_address() { return p_.setupAddress(); }
    std::string setup_scan() { return p_.setupScan(); }
    void erase_everything() { p_.eraseAll(); }

    // Pairing. pair_new makes a code to give to the other clock.
    std::string pair_new();
    bool pair_with(const std::string &code) { return TWO_CLOCKS && pal.pair(p_, code, false); }

private:
    void save();
    void keep_timer();
    void glide(int64_t now);

    Platform &p_;
    Settings settings_;
    DisplayMode display_ = DisplayMode::Awake;
    bool quiet_ = true, night_ = false;
    float level_ = -1;  // brightness, on its way to where it should be
    int64_t glided_at_ = 0;
    Ringing was_ringing_ = Ringing::No;
    int64_t last_touch_ = 0, last_news_ = -DisplayPolicy::IDLE_MS;
    unsigned seen_chimes_ = 0;
    int64_t save_at_ = -1, ring_started_ = -1;
    bool alarm_ringing_ = false, timer_ringing_ = false;
    bool timer_restored_ = false;
    int32_t timer_end_ = 0;  // when it runs out, in real time. 0 if it isn't running
};
