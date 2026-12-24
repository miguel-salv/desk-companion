// The real sky behind the clock page, and the Two Skies page in More.
#pragma once
#include "../core/brain.h"
#include "widgets.h"

struct FeatureScreen;
extern const FeatureScreen two_skies_screen;  // in the More room

void two_skies_on_clock(lv_obj_t *page);  // first, so it is behind everything
void two_skies_update(Brain &);           // every loop
bool two_skies_split();                   // the right-hand half is theirs
const std::string &two_skies_their_time();  // "" unless split
const std::string &two_skies_line();        // a few words for the bottom corner, or ""
