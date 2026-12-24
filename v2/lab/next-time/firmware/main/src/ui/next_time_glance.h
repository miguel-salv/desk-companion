// Next Time outside its own screen: two small lines beside Kirby on the clock
// page, and a banner for news and reminders.
#pragma once
#include "../core/brain.h"
#include <lvgl.h>

void next_glance_create(Brain &, lv_obj_t *clock_page);
void next_glance_update(Brain &);  // every loop
extern const struct FeatureScreen next_time_screen;
