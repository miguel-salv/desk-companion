// Where It Came Back shows up on screens that were there before: the paper star
// on the clock page, and the Keep button when reading.
#pragma once
#include "../core/brain.h"
#include "widgets.h"

void back_star_create(Brain &, lv_obj_t *page);
void back_star_update(Brain &);
void back_keep_create(Brain &, lv_obj_t *reader);  // after everything else on it
void back_keep_update(Brain &);

// Opening its screen in More at the right place
void back_open_star(Brain &);      // the one that came back
void back_open_for_room(Brain &);  // the box is full, and a message is waiting to be kept
