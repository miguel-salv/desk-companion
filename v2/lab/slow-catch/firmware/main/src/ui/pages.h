// The five rooms. Each has a lower and an upper page.
#pragma once
#include "../core/brain.h"
#include "ui.h"
#include "widgets.h"

constexpr int ROOMS = 6, GAME_ROOM = 3, FRIEND_ROOM = 4, MORE_ROOM = 5;

struct Page {
    void (*create)(Brain &, lv_obj_t *lower, lv_obj_t *upper);
    void (*update)(Brain &);  // often; changes only what is different
};
extern const Page clock_page, weather_page, stopwatch_page, game_page, friend_page, more_page;

bool ui_showing(int room, bool upper);  // in use, with nothing on top
bool ui_clock_page();                // the clock page is in front, even if the screen is resting
void clock_page_hello();             // Kirby waves
void game_page_drag(Brain &, int x);

struct ClockText { std::string time, ampm, date; };  // "03:59", "P\nM", "WED DEC 23"
ClockText clock_text(Brain &);
std::string alarm_text(const Alarm &);               // "7:00 AM"

lv_obj_t *new_badge(Brain &, lv_obj_t *page);         // "2 NEW": opens the first
void update_badge(Brain &, lv_obj_t *badge);
const char *sky_name(Sky);                           // "SUNNY"
lv_obj_t *cover();                                   // a hidden page over everything

void corner(lv_obj_t *label, bool right, int line);  // put text in a top corner
void room_name(lv_obj_t *page, int room, const char *name);
