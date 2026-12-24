// Everything on the screen. Same code on the board and in the simulator.
#pragma once
#include "../core/brain.h"

constexpr int GAME_KIRBY_Y = 158;

enum class Swipe { Left, Right, Up, Down };

void ui_create(Brain &brain);      // after the display driver is registered
void ui_update();                  // call every loop, after brain.tick()
// For the display driver, on the last flush: the rows that were just redrawn.
// In direct mode LVGL always hands over the whole screen, however little changed.
void ui_drawn_rows(int &first, int &last);
void ui_pointer(bool down, int x, int y);  // latest touch state
void ui_swipe(Swipe s);            // what a finger swipe does
void ui_go(int room);              // 0 clock, 1 weather, 2 stopwatch, 3 game, 4 settings (or friend)
