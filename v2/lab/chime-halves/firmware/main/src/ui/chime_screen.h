// The chime on the screen: the page where its stars are moved, the page that
// picks its hours, and four small stars on the clock while it rings.
#pragma once
#include "more.h"

extern const FeatureScreen chime_screen;
void chime_on_clock(lv_obj_t *page);  // adds the small stars
void chime_update(Brain &);           // every loop. Rings it on the hour
