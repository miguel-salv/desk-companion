// The lantern under the moon on the clock page, and the lights beside the time
// there and on the night clock. See core/goodnight_light.h.
#pragma once
#include "../core/brain.h"
#include "widgets.h"

struct FeatureScreen;
extern const FeatureScreen goodnight_screen;  // in the More room

void goodnight_on_clock(lv_obj_t *page);
void goodnight_on_night(lv_obj_t *night_clock);
void goodnight_update(Brain &);  // every loop, last
// Raw touches. on_clock: the clock page is in use, with nothing over it.
// True if the lantern has hold of the finger, so it is not a swipe.
bool goodnight_pointer(Brain &, bool on_clock, bool down, int x, int y);
