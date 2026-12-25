// The five rooms. Each has a lower page, and all but Settings an upper one.
#pragma once
#include "../core/brain.h"
#include "ui.h"
#include "widgets.h"

constexpr int ROOMS = 5, GAME_ROOM = 3;
constexpr int LAST_ROOM = 4;  // Settings, or Friend with two clocks

struct Page {
    void (*create)(Brain &, lv_obj_t *lower, lv_obj_t *upper);
    void (*update)(Brain &);  // often; changes only what is different
};
extern const Page clock_page, weather_page, stopwatch_page, game_page, settings_page, friend_page;

bool ui_showing(int room, bool upper);  // in use, with nothing on top
void clock_page_hello();             // Kirby waves
void game_page_drag(Brain &, int x);

struct ClockText { std::string time, ampm, date; };  // "3:59", "P\nM", "WED DEC 23"
ClockText clock_text(Brain &);
std::string alarm_text(const Alarm &);               // "7:00 AM"
std::string timer_text(Brain &);                     // "TIMER 4:59", or nothing if it isn't running
lv_obj_t *stacked_ampm(lv_obj_t *parent);            // goes to the right of a time
void place_time(Digits &, lv_obj_t *ampm, const std::string &time, const std::string &half, int y);  // both, centred

// The alarm and the timer share a layout: two wheels, and buttons at the side.
constexpr int WHEELS_Y = 48, WHEEL_GAP = 40;
constexpr int SIDE_X = MARGIN + 2 * Wheel::W + WHEEL_GAP + 24, SIDE_W = SCREEN_W - MARGIN - SIDE_X;

lv_obj_t *new_badge(Brain &, lv_obj_t *page);         // "2 NEW": opens the first
void update_badge(Brain &, lv_obj_t *badge);
const char *sky_name(Sky);                           // "SUNNY"
lv_obj_t *cover();                                   // a hidden page over everything

void corner(lv_obj_t *label, bool right, int line);  // put text in a top corner
void room_name(lv_obj_t *page, int room, const char *name);
