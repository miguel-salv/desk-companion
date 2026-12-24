// The setup screen, the settings page above Friend, and erasing.
#pragma once
#include "../core/brain.h"
#include "widgets.h"

void setup_screen_create(Brain &);
void setup_screen_update(Brain &);
bool setup_screen_open();  // covering everything, so no swiping
void settings_page_create(Brain &, lv_obj_t *page);
void settings_page_update(Brain &);
