// Writing and reading notes and doodles. These cover the whole screen.
#pragma once
#include <lvgl.h>
#include "../core/brain.h"

void letters_create(Brain &);
void letters_update(Brain &);
void letters_write_note();
void letters_draw();
bool letters_open();                          // one is on screen, so no swiping
void letters_pointer(bool down, int x, int y);  // raw touches, for drawing
lv_color_t ink(int colour);                    // the pens for doodles
