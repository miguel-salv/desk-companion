// The odd star on the ordinary pages, the card it opens into, holding the sky to
// hide one, and the shelf in More. See core/odd_star.h.
#pragma once
#include "../core/brain.h"
#include "more.h"

extern const FeatureScreen odd_star_screen;  // the shelf, and writing the words

void odd_star_create(Brain &, lv_obj_t *world);
// page is which one is in plain view (see core/odd_star.h), or -1. True: ignore this finger until it lifts.
bool odd_star_update(Brain &, int page, lv_obj_t *holder);
bool odd_star_touch(Brain &, bool down, int x, int y);  // true if letting go was a tap on the star
bool odd_star_card();     // one is open, so no swiping
std::string odd_star_check();  // for the simulator: what is in the way on this page
