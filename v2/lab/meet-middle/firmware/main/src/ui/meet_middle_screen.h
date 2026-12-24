// HALFWAY on the clock page: a few words in the corner when there is something
// to do, and one soft chime by day.
#pragma once
#include "../core/brain.h"
#include "widgets.h"

void halfway_glance_create(Brain &, lv_obj_t *clock_page);
std::string halfway_glance(Brain &);  // "" if there is nothing. Call it every loop
