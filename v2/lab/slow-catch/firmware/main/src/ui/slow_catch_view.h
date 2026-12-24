// The comet on the clock page: hanging there, held, thrown, and arriving.
#pragma once
#include "../core/slow_catch.h"
#include "kirby.h"

void slow_catch_create(Brain &b, lv_obj_t *page, Kirby &kirby);
void slow_catch_update(Brain &b, bool showing);  // showing: the clock page is in front, in use
// Every touch, before anything else sees it. True if the comet has it, so it
// isn't a swipe or a tap on something else.
bool slow_catch_touch(Brain &b, bool down, int x, int y, bool in_front);
void slow_catch_line(Brain &b, std::string &line);  // may change the words in the bottom corner

extern lv_color_t comet_colour(int i);
SlowCatch &slow_catch(Brain &b);
