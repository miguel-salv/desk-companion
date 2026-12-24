// Weather on its way, on the clock page. Kirby is now, and the right edge of
// the screen is six hours from now. Clouds drift towards him.
#pragma once
#include "../core/brain.h"
#include "more.h"

extern const FeatureScreen weather_way_screen;  // the hours ahead, one by one

void weather_way_create(Brain &b, lv_obj_t *page);  // the clouds: before Kirby and his own cloud
void weather_way_card(Brain &b, lv_obj_t *page);    // the words: last, so they are on top
bool weather_way_update(Brain &b);  // true if six dry hours are certain, so the page's own star can shine
int weather_way_rain_edge();        // falling rain stops here, because by then it will be over
