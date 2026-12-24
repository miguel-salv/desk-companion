// The Say It Later screen is opened from More, and by itself when something's
// time has come. These two put a small bubble or parcel on the clock page.
#pragma once
#include "../core/brain.h"
#include "more.h"

extern const FeatureScreen say_later_screen;
void say_later_shelf_create(Brain &, lv_obj_t *clock_page);
void say_later_shelf_update(Brain &);  // every loop, whatever is showing
