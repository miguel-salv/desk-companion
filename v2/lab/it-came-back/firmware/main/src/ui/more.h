// The More room: a tile for each feature, which opens over everything else.
// A feature's screen only exists while it is open, so it costs no memory otherwise.
#pragma once
#include "../core/brain.h"
#include "widgets.h"

struct FeatureScreen {
    const char *tag;     // the same as its Feature
    const char *title;   // on the tile, 12 letters at most
    // page is 480 x 320 with the sky behind it. A Back button is added at the
    // top right (396, 6, 76 x 36), so leave that corner clear.
    void (*create)(Brain &, lv_obj_t *page);
    void (*update)(Brain &);              // every loop while open
    void (*close)(Brain &);               // before the page is deleted. Destroy any Kirby here
    void (*pointer)(Brain &, bool down, int x, int y) = nullptr;  // raw touches, if it wants them
    bool stays = false;  // stay open when left alone in the daytime, rather than going home
};

void more_add(const FeatureScreen *s);  // before ui_create()
bool more_open();                       // a feature is on screen, so no swiping
const char *more_open_tag();            // "" if none
bool more_show(const std::string &tag); // false: no such feature, or features are off
void more_close();
bool more_pointer(bool down, int x, int y);  // true if the feature takes raw touches
bool more_stays();

void corner_title(lv_obj_t *page, const char *text);  // the feature's name, top left
void install_screens();  // written in all_screens.cpp. Calls more_add for each

void more_create(Brain &, lv_obj_t *page);
void more_update(Brain &);
